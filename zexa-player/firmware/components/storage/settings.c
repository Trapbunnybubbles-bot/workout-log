#include "settings.h"
#include "esp_check.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "volume.h"
#include <string.h>

static const char *TAG = "settings";
static nvs_handle_t s_nvs;

typedef struct { uint32_t offset, ms; } where_t;

esp_err_t settings_init(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS is unreadable (%s): starting empty", esp_err_to_name(e));
        ESP_RETURN_ON_ERROR(nvs_flash_erase(), TAG, "erase");
        e = nvs_flash_init();
    }
    ESP_RETURN_ON_ERROR(e, TAG, "init");
    return nvs_open("zexa", NVS_READWRITE, &s_nvs);
}

settings_t settings_load(void)
{
    settings_t s = { .vol_jack = VOL_DEFAULT, .vol_bt = VOL_DEFAULT };
    uint8_t on = 0;
    size_t n = sizeof(s.bt_addr);
    nvs_get_u8(s_nvs, "vol_jack", &s.vol_jack);        // a missing key leaves the default
    nvs_get_u8(s_nvs, "vol_bt", &s.vol_bt);
    nvs_get_u8(s_nvs, "bt_on", &on);
    s.bt_known = nvs_get_blob(s_nvs, "bt_addr", s.bt_addr, &n) == ESP_OK && n == sizeof(s.bt_addr);
    s.bt_on = on && s.bt_known;
    s.vol_jack = (uint8_t)vol_clamp(s.vol_jack);
    s.vol_bt = (uint8_t)vol_clamp(s.vol_bt);
    return s;
}

esp_err_t settings_save(const settings_t *s)
{
    // NVS skips the flash write when the stored value is already the same.
    ESP_RETURN_ON_ERROR(nvs_set_u8(s_nvs, "vol_jack", s->vol_jack), TAG, "save");
    ESP_RETURN_ON_ERROR(nvs_set_u8(s_nvs, "vol_bt", s->vol_bt), TAG, "save");
    ESP_RETURN_ON_ERROR(nvs_set_u8(s_nvs, "bt_on", s->bt_on), TAG, "save");
    if (s->bt_known) ESP_RETURN_ON_ERROR(nvs_set_blob(s_nvs, "bt_addr", s->bt_addr, sizeof(s->bt_addr)), TAG, "save");
    return nvs_commit(s_nvs);
}

bool settings_load_track(char *path, size_t size, uint32_t *offset, uint32_t *ms)
{
    where_t w = { 0 };
    size_t n = sizeof(w);
    if (nvs_get_str(s_nvs, "track", path, &size) != ESP_OK) return false;
    if (nvs_get_blob(s_nvs, "where", &w, &n) != ESP_OK || n != sizeof(w)) w = (where_t){ 0 };
    *offset = w.offset;
    *ms = w.ms;
    return true;
}

esp_err_t settings_save_track(const char *path, uint32_t offset, uint32_t ms)
{
    const where_t zero = { 0 }, w = { .offset = offset, .ms = ms };
    char old[SETTINGS_PATH_MAX];
    size_t n = sizeof(old);
    if (nvs_get_str(s_nvs, "track", old, &n) != ESP_OK || strcmp(old, path) != 0) {
        // Clear the place first: power lost in between must not pair a new name with an old offset.
        ESP_RETURN_ON_ERROR(nvs_set_blob(s_nvs, "where", &zero, sizeof(zero)), TAG, "save");
        ESP_RETURN_ON_ERROR(nvs_set_str(s_nvs, "track", path), TAG, "save");
    }
    ESP_RETURN_ON_ERROR(nvs_set_blob(s_nvs, "where", &w, sizeof(w)), TAG, "save");
    return nvs_commit(s_nvs);
}
