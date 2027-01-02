#include "btaudio.h"
#include "board.h"
#include "esp_a2dp_api.h"
#include "esp_a2dp_legacy_api.h"
#include "esp_avrc_api.h"
#include "esp_bt.h"
#include "esp_bt_device.h"
#include "esp_bt_main.h"
#include "esp_check.h"
#include "esp_gap_bt_api.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "bt";

#define SCAN_UNITS     5          // x 1.28 s per scan
#define PAIR_WINDOW_MS 60000
#define CONNECT_MS     15000      // per try; paging alone takes 5 s
#define RETRY_MS       1500
#define TRIES          3
#define TL_CAPS 0                 // AVRCP transaction labels
#define TL_NOTIFY 1
#define TL_VOLUME 2

// Messages from the Bluedroid task to the main task.
typedef enum { M_SCAN_DONE, M_CONNECTED, M_DISCONNECTED, M_MEDIA_ACK, M_AUDIO_STOPPED, M_DEINIT, M_KEY, M_VOLUME, M_HAS_VOLUME } msg_type_t;
typedef struct { uint8_t type, a, b; uint8_t addr[6]; } msg_t;

static StaticQueue_t s_q_mem;
static uint8_t s_q_store[16 * sizeof(msg_t)];
static QueueHandle_t s_q;

// Audio between the player and Bluedroid: 93 ms. One byte more than a multiple of four,
// so that the usable space is whole frames.
#define PCM_BYTES 16384
static uint8_t s_pcm_store[PCM_BYTES + 1];
static StaticStreamBuffer_t s_pcm_mem;
static StreamBufferHandle_t s_pcm;

static bt_state_t s_state;
static volatile bool s_has_volume;
static uint8_t s_known[6], s_target[6];
static bool s_have_known, s_known_tried, s_pairing, s_retry_due;
static uint32_t s_since, s_pair_since, s_media_at;
static int s_tries, s_volume = 64;
static enum { MEDIA_IDLE, MEDIA_BUSY, MEDIA_RUNNING } s_media;

// Best headset of the running scan. Only the Bluedroid task touches it while scanning.
static struct { bool found; int rssi; uint8_t addr[6]; } s_best;

static void post(msg_type_t t, uint8_t a, uint8_t b, const uint8_t *addr)
{
    msg_t m = { .type = (uint8_t)t, .a = a, .b = b };
    if (addr) memcpy(m.addr, addr, 6);
    if (xQueueSend(s_q, &m, 0) != pdTRUE) ESP_LOGW(TAG, "message %d dropped", t);
}

// ------------------------------------------------ callbacks, in the Bluedroid task

static int32_t data_cb(uint8_t *buf, int32_t len)
{
    if (buf == NULL || len <= 0) return 0;
    const size_t n = xStreamBufferReceive(s_pcm, buf, (size_t)len & ~3u, 0);
    memset(buf + n, 0, (size_t)len - n);             // paused or late: silence keeps the link up
    return len;
}

static void scan_result(esp_bt_gap_cb_param_t *p)
{
    uint32_t cod = 0;
    int rssi = -128;
    for (int i = 0; i < p->disc_res.num_prop; i++) {
        const esp_bt_gap_dev_prop_t *v = &p->disc_res.prop[i];
        if (v->type == ESP_BT_GAP_DEV_PROP_COD) memcpy(&cod, v->val, sizeof(cod));
        else if (v->type == ESP_BT_GAP_DEV_PROP_RSSI) rssi = *(const int8_t *)v->val;
    }
    // A headset or speaker: an audio/video device that renders sound. Phones and computers are not.
    if (!esp_bt_gap_is_valid_cod(cod) || esp_bt_gap_get_cod_major_dev(cod) != ESP_BT_COD_MAJOR_DEV_AV ||
        !(esp_bt_gap_get_cod_srvc(cod) & ESP_BT_COD_SRVC_RENDERING)) return;
    ESP_LOGI(TAG, "headset found, %d dBm", rssi);
    if (!s_best.found || rssi > s_best.rssi) {
        s_best.found = true;
        s_best.rssi = rssi;
        memcpy(s_best.addr, p->disc_res.bda, 6);
    }
}

static void gap_cb(esp_bt_gap_cb_event_t e, esp_bt_gap_cb_param_t *p)
{
    switch (e) {
    case ESP_BT_GAP_DISC_RES_EVT:
        scan_result(p);
        break;
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
        if (p->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED) post(M_SCAN_DONE, s_best.found, 0, s_best.addr);
        break;
    case ESP_BT_GAP_AUTH_CMPL_EVT:
        if (p->auth_cmpl.stat != ESP_BT_STATUS_SUCCESS) ESP_LOGW(TAG, "pairing refused (%d)", p->auth_cmpl.stat);
        break;
    case ESP_BT_GAP_PIN_REQ_EVT: {                   // headsets older than Bluetooth 2.1
        esp_bt_pin_code_t pin = { '0', '0', '0', '0' };
        esp_bt_gap_pin_reply(p->pin_req.bda, !p->pin_req.min_16_digit, 4, pin);
        break;
    }
    case ESP_BT_GAP_CFM_REQ_EVT:
        // No way to compare a number on a headset. Only answer the one being connected to.
        esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, memcmp(p->cfm_req.bda, s_target, 6) == 0);
        break;
    default:
        break;
    }
}

static void a2d_cb(esp_a2d_cb_event_t e, esp_a2d_cb_param_t *p)
{
    switch (e) {
    case ESP_A2D_CONNECTION_STATE_EVT:
        if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED) post(M_CONNECTED, 0, 0, p->conn_stat.remote_bda);
        else if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) post(M_DISCONNECTED, 0, 0, p->conn_stat.remote_bda);
        break;
    case ESP_A2D_AUDIO_STATE_EVT:
        if (p->audio_stat.state != ESP_A2D_AUDIO_STATE_STARTED) post(M_AUDIO_STOPPED, 0, 0, NULL);
        break;
    case ESP_A2D_MEDIA_CTRL_ACK_EVT:
        post(M_MEDIA_ACK, p->media_ctrl_stat.cmd, p->media_ctrl_stat.status, NULL);
        break;
    case ESP_A2D_PROF_STATE_EVT:
        if (p->a2d_prof_stat.init_state == ESP_A2D_DEINIT_SUCCESS) post(M_DEINIT, 0, 0, NULL);
        break;
    default:
        break;
    }
}

static void ct_cb(esp_avrc_ct_cb_event_t e, esp_avrc_ct_cb_param_t *p)
{
    switch (e) {
    case ESP_AVRC_CT_CONNECTION_STATE_EVT:
        s_has_volume = false;
        if (p->conn_stat.connected) esp_avrc_ct_send_get_rn_capabilities_cmd(TL_CAPS);
        break;
    case ESP_AVRC_CT_GET_RN_CAPABILITIES_RSP_EVT: {
        esp_avrc_rn_evt_cap_mask_t caps = { .bits = p->get_rn_caps_rsp.evt_set.bits };
        if (esp_avrc_rn_evt_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_TEST, &caps, ESP_AVRC_RN_VOLUME_CHANGE)) {
            s_has_volume = true;
            post(M_HAS_VOLUME, 0, 0, NULL);
        }
        break;
    }
    case ESP_AVRC_CT_CHANGE_NOTIFY_EVT:
        if (p->change_ntf.event_id == ESP_AVRC_RN_VOLUME_CHANGE) {
            post(M_VOLUME, p->change_ntf.event_parameter.volume & 0x7f, 0, NULL);
            esp_avrc_ct_send_register_notification_cmd(TL_NOTIFY, ESP_AVRC_RN_VOLUME_CHANGE, 0);   // one notice per request
        }
        break;
    default:
        break;
    }
}

static void tg_cb(esp_avrc_tg_cb_event_t e, esp_avrc_tg_cb_param_t *p)
{
    if (e == ESP_AVRC_TG_PASSTHROUGH_CMD_EVT && p->psth_cmd.key_state == ESP_AVRC_PT_CMD_STATE_PRESSED)
        post(M_KEY, p->psth_cmd.key_code, 0, NULL);
}

// ------------------------------------------------ main task

static void set_state(bt_state_t s)
{
    s_state = s;
    s_since = board_ms();
    s_retry_due = false;
    s_media = MEDIA_IDLE;
}

static void scan(void)
{
    s_best.found = false;
    set_state(BT_STATE_SCANNING);
    if (esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, SCAN_UNITS, 0) != ESP_OK) ESP_LOGW(TAG, "scan did not start");
}

static void connect_to(const uint8_t *addr, int tries)
{
    memmove(s_target, addr, 6);
    s_tries = tries;
    set_state(BT_STATE_CONNECTING);
    if (esp_a2d_source_connect(s_target) != ESP_OK) ESP_LOGW(TAG, "connect did not start");
}

static esp_err_t stack_up(void)
{
    static bool ble_released;
    if (!ble_released) {
        ESP_RETURN_ON_ERROR(esp_bt_controller_mem_release(ESP_BT_MODE_BLE), TAG, "release BLE");
        ble_released = true;
    }
    esp_bt_controller_config_t cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_bt_controller_init(&cfg), TAG, "controller init");
    ESP_RETURN_ON_ERROR(esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT), TAG, "controller enable");
    esp_bluedroid_config_t bd = BT_BLUEDROID_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_bluedroid_init_with_cfg(&bd), TAG, "bluedroid init");
    ESP_RETURN_ON_ERROR(esp_bluedroid_enable(), TAG, "bluedroid enable");
    ESP_RETURN_ON_ERROR(esp_bt_gap_register_callback(gap_cb), TAG, "gap");
    ESP_RETURN_ON_ERROR(esp_bt_gap_set_device_name("Zexa"), TAG, "name");
    esp_bt_io_cap_t io = ESP_BT_IO_CAP_NONE;
    ESP_RETURN_ON_ERROR(esp_bt_gap_set_security_param(ESP_BT_SP_IOCAP_MODE, &io, sizeof(uint8_t)), TAG, "io cap");

    // AVRCP must be initialised before A2DP.
    ESP_RETURN_ON_ERROR(esp_avrc_ct_register_callback(ct_cb), TAG, "avrcp");
    ESP_RETURN_ON_ERROR(esp_avrc_ct_init(), TAG, "avrcp");
    ESP_RETURN_ON_ERROR(esp_avrc_tg_register_callback(tg_cb), TAG, "avrcp");
    ESP_RETURN_ON_ERROR(esp_avrc_tg_init(), TAG, "avrcp");
    esp_avrc_psth_bit_mask_t keys = { 0 };
    static const esp_avrc_pt_cmd_t want[] = { ESP_AVRC_PT_CMD_PLAY, ESP_AVRC_PT_CMD_PAUSE, ESP_AVRC_PT_CMD_STOP,
                                              ESP_AVRC_PT_CMD_FORWARD, ESP_AVRC_PT_CMD_BACKWARD };
    for (size_t i = 0; i < sizeof(want) / sizeof(want[0]); i++)
        esp_avrc_psth_bit_mask_operation(ESP_AVRC_BIT_MASK_OP_SET, &keys, want[i]);
    ESP_RETURN_ON_ERROR(esp_avrc_tg_set_psth_cmd_filter(ESP_AVRC_PSTH_FILTER_SUPPORTED_CMD, &keys), TAG, "avrcp keys");

    ESP_RETURN_ON_ERROR(esp_a2d_register_callback(a2d_cb), TAG, "a2dp");
    ESP_RETURN_ON_ERROR(esp_a2d_source_register_data_callback(data_cb), TAG, "a2dp");
    ESP_RETURN_ON_ERROR(esp_a2d_source_init(), TAG, "a2dp");
    // We call the headset, never the other way round, so nobody else can connect.
    return esp_bt_gap_set_scan_mode(ESP_BT_NON_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
}

static void stack_down(void)
{
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_ENABLED) esp_bluedroid_disable();
    if (esp_bluedroid_get_status() == ESP_BLUEDROID_STATUS_INITIALIZED) esp_bluedroid_deinit();
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_ENABLED) esp_bt_controller_disable();
    if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_INITED) esp_bt_controller_deinit();
}

esp_err_t bt_start(const uint8_t known[6], bool want_scan)
{
    if (s_state != BT_STATE_OFF) return ESP_ERR_INVALID_STATE;
    if (!known && !want_scan) return ESP_ERR_INVALID_ARG;
    if (!s_q) s_q = xQueueCreateStatic(16, sizeof(msg_t), s_q_store, &s_q_mem);
    if (!s_pcm) s_pcm = xStreamBufferCreateStatic(sizeof(s_pcm_store), 1, s_pcm_store, &s_pcm_mem);
    xQueueReset(s_q);
    s_has_volume = false;
    s_have_known = known != NULL;
    if (known) memcpy(s_known, known, 6);
    s_known_tried = false;

    const esp_err_t e = stack_up();
    if (e != ESP_OK) {
        stack_down();
        return e;
    }
    s_pairing = want_scan;
    s_pair_since = board_ms();
    if (want_scan) scan();
    else connect_to(s_known, TRIES);
    return ESP_OK;
}

static void wait_for(msg_type_t type, uint32_t ms)
{
    const uint32_t t0 = board_ms();
    msg_t m;
    while (board_ms() - t0 < ms)
        if (xQueueReceive(s_q, &m, pdMS_TO_TICKS(50)) == pdTRUE && m.type == type) return;
}

void bt_stop(void)
{
    if (s_state == BT_STATE_OFF) return;
    esp_task_wdt_reset();
    if (s_state == BT_STATE_SCANNING) {
        esp_bt_gap_cancel_discovery();
        wait_for(M_SCAN_DONE, 1000);
    } else if (esp_a2d_source_disconnect(s_target) == ESP_OK) {
        wait_for(M_DISCONNECTED, 1500);
    }
    // The stack must stay up until A2DP reports that it has shut down.
    if (esp_a2d_source_deinit() == ESP_OK) wait_for(M_DEINIT, 1000);
    esp_avrc_tg_deinit();
    esp_avrc_ct_deinit();
    vTaskDelay(pdMS_TO_TICKS(100));
    stack_down();
    s_has_volume = false;
    set_state(BT_STATE_OFF);
    esp_task_wdt_reset();
}

bt_state_t bt_state(void) { return s_state; }
bool bt_has_volume(void) { return s_has_volume; }

void bt_set_volume(int v)
{
    s_volume = v;
    if (s_state == BT_STATE_CONNECTED && s_has_volume) esp_avrc_ct_send_set_absolute_volume_cmd(TL_VOLUME, (uint8_t)v);
}

static void media_step(uint32_t now)
{
    if (s_media == MEDIA_RUNNING || (int32_t)(now - s_media_at) < 0) return;
    // Also the way out if an acknowledgement never comes.
    s_media = MEDIA_BUSY;
    s_media_at = now + 3000;
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
}

// One try is over. Decide what to do next; true if that is "give up".
static bool connect_failed(uint32_t now)
{
    if (--s_tries > 0) {
        s_retry_due = true;
        s_since = now;
        return false;
    }
    if (s_pairing && now - s_pair_since < PAIR_WINDOW_MS) {
        scan();
        return false;
    }
    return true;
}

static bool handle(const msg_t *m, uint32_t now, bt_event_t *ev)
{
    switch ((msg_type_t)m->type) {
    case M_SCAN_DONE:
        if (s_state != BT_STATE_SCANNING) break;
        if (m->a) {
            connect_to(m->addr, 2);
        } else if (s_have_known && !s_known_tried) {
            s_known_tried = true;
            connect_to(s_known, 1);
        } else if (now - s_pair_since < PAIR_WINDOW_MS) {
            scan();
        } else {
            ev->type = BT_EV_FAILED;
            return true;
        }
        break;
    case M_CONNECTED:
        set_state(BT_STATE_CONNECTED);
        s_media_at = now + 500;
        s_pairing = false;
        memcpy(s_target, m->addr, 6);
        memcpy(ev->addr, m->addr, 6);
        ev->type = BT_EV_CONNECTED;
        return true;
    case M_DISCONNECTED:
        if (s_state == BT_STATE_CONNECTED) {
            connect_to(s_target, TRIES);
            ev->type = BT_EV_LOST;
            return true;
        }
        if (s_state == BT_STATE_CONNECTING && !s_retry_due && connect_failed(now)) {
            ev->type = BT_EV_FAILED;
            return true;
        }
        break;
    case M_MEDIA_ACK:
        if (s_state != BT_STATE_CONNECTED) break;
        if (m->b != ESP_A2D_MEDIA_CTRL_ACK_SUCCESS) {
            s_media = MEDIA_IDLE;
            s_media_at = now + 1000;
        } else if (m->a == ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY) {
            esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
        } else if (m->a == ESP_A2D_MEDIA_CTRL_START) {
            s_media = MEDIA_RUNNING;
        }
        break;
    case M_AUDIO_STOPPED:                            // suspended by the headset: start again
        s_media = MEDIA_IDLE;
        s_media_at = now + 1000;
        break;
    case M_HAS_VOLUME:                               // ours first, then listen for changes
        esp_avrc_ct_send_set_absolute_volume_cmd(TL_VOLUME, (uint8_t)s_volume);
        esp_avrc_ct_send_register_notification_cmd(TL_NOTIFY, ESP_AVRC_RN_VOLUME_CHANGE, 0);
        break;
    case M_VOLUME:
        s_volume = ev->value = m->a;
        ev->type = BT_EV_VOLUME;
        return true;
    case M_KEY:
        switch (m->a) {
        case ESP_AVRC_PT_CMD_PLAY:     ev->type = BT_EV_PLAY;  return true;
        case ESP_AVRC_PT_CMD_PAUSE:
        case ESP_AVRC_PT_CMD_STOP:     ev->type = BT_EV_PAUSE; return true;
        case ESP_AVRC_PT_CMD_FORWARD:  ev->type = BT_EV_NEXT;  return true;
        case ESP_AVRC_PT_CMD_BACKWARD: ev->type = BT_EV_PREV;  return true;
        default: break;
        }
        break;
    case M_DEINIT:
        break;
    }
    return false;
}

bool bt_poll(uint32_t now, bt_event_t *ev)
{
    if (s_state == BT_STATE_OFF) return false;
    msg_t m;
    while (xQueueReceive(s_q, &m, 0) == pdTRUE)
        if (handle(&m, now, ev)) return true;

    const uint32_t t = board_ms() - s_since;
    if (s_state == BT_STATE_CONNECTED) {
        media_step(now);
    } else if (s_state == BT_STATE_CONNECTING) {
        if (s_retry_due && t >= RETRY_MS) {
            connect_to(s_target, s_tries);
        } else if (!s_retry_due && t >= CONNECT_MS && connect_failed(now)) {
            ev->type = BT_EV_FAILED;
            return true;
        }
    } else if (s_state == BT_STATE_SCANNING && t >= SCAN_UNITS * 1280 + 5000) {
        ESP_LOGW(TAG, "scan never finished");        // treat a lost message as an empty scan
        post(M_SCAN_DONE, 0, 0, NULL);
        s_since = board_ms();
    }
    return false;
}

size_t bt_pcm_write(const int16_t *pcm, size_t frames, uint32_t timeout_ms)
{
    if (!s_pcm) return 0;
    return xStreamBufferSend(s_pcm, pcm, frames * 4, pdMS_TO_TICKS(timeout_ms)) / 4;
}
