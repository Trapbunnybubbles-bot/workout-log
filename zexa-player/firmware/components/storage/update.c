#include "update.h"
#include "card.h"
#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_task_wdt.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *TAG = "update";

#define FILE_NEW  CARD_ROOT "/zexa.bin"
#define FILE_DONE CARD_ROOT "/zexa.old"
#define FILE_BAD  CARD_ROOT "/zexa.bad"

static bool move(const char *from, const char *to)
{
    unlink(to);                                        // FAT cannot rename over a file
    if (rename(from, to) == 0) return true;
    ESP_LOGE(TAG, "cannot rename the file (card write-protected or full?)");
    return false;
}

static bool write_slot(int fd, size_t size, const esp_partition_t *slot, void (*progress)(int))
{
    static uint8_t buf[4096];
    esp_ota_handle_t h = 0;
    bool open = false, ok = false;
    size_t done = 0;

    while (done < size) {
        const ssize_t n = read(fd, buf, sizeof(buf));
        if (n <= 0) break;
        if (!open) {
            // The image names its chip and project. Check both before erasing anything.
            const esp_image_header_t *ih = (const esp_image_header_t *)buf;
            const esp_app_desc_t *d = (const esp_app_desc_t *)(buf + sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t));
            if ((size_t)n < sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t) ||
                ih->magic != ESP_IMAGE_HEADER_MAGIC || ih->chip_id != ESP_CHIP_ID_ESP32 ||
                d->magic_word != ESP_APP_DESC_MAGIC_WORD ||
                strncmp(d->project_name, esp_app_get_description()->project_name, sizeof(d->project_name)) != 0) {
                ESP_LOGE(TAG, "not a Zexa image");
                return false;
            }
            ESP_LOGI(TAG, "installing %.32s into %s", d->version, slot->label);
            // Sequential: erases as it goes instead of stalling for seconds at the start.
            if (esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &h) != ESP_OK) return false;
            open = true;
        }
        if (esp_ota_write(h, buf, (size_t)n) != ESP_OK) break;
        done += (size_t)n;
        esp_task_wdt_reset();
        if (progress) progress((int)(done * 100 / size));
    }
    if (open && done == size) ok = esp_ota_end(h) == ESP_OK;   // checks the image's SHA-256
    else if (open) esp_ota_abort(h);
    return ok;
}

update_result_t update_from_card(void (*progress)(int))
{
    struct stat st;
    if (stat(FILE_NEW, &st) != 0 || !S_ISREG(st.st_mode)) return UPDATE_NONE;
    // Rename before doing anything else: whatever happens next, including a power cut or a
    // crash, the same file can never be installed again and again.
    if (!move(FILE_NEW, FILE_DONE)) return UPDATE_REJECTED;

    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    bool ok = false;
    if (slot && st.st_size > 0 && (size_t)st.st_size <= slot->size) {
        const int fd = open(FILE_DONE, O_RDONLY);
        if (fd >= 0) {
            ok = write_slot(fd, (size_t)st.st_size, slot, progress);
            close(fd);
        }
    } else {
        ESP_LOGE(TAG, "wrong size: %ld bytes", (long)st.st_size);
    }
    if (ok && esp_ota_set_boot_partition(slot) == ESP_OK) return UPDATE_READY;
    move(FILE_DONE, FILE_BAD);
    return UPDATE_REJECTED;
}

bool update_pending_check(void)
{
    esp_ota_img_states_t st;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
}

void update_accept(void)
{
    const esp_err_t e = esp_ota_mark_app_valid_cancel_rollback();
    ESP_LOGI(TAG, "self-test passed, image accepted: %s", esp_err_to_name(e));
}

void update_reject(void)
{
    ESP_LOGE(TAG, "self-test failed, going back to the previous image");
    esp_ota_mark_app_invalid_rollback_and_reboot();
    esp_restart();                                     // only reached if there is nothing to go back to
}
