#include "card.h"
#include "board.h"
#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include <dirent.h>
#include <stdio.h>

static const char *TAG = "card";
static sdmmc_card_t *s_card;

esp_err_t card_mount(void)
{
    if (s_card) return ESP_OK;
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();          // 20 MHz, slot 1
    host.flags = SDMMC_HOST_FLAG_1BIT | SDMMC_HOST_FLAG_DEINIT_ARG;
    host.slot = SDMMC_HOST_SLOT_1;
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.width = 1;                                    // IO4 is the NEXT button, IO12 and IO13 stay free
    slot.flags = 0;                                    // pull-ups are on the board, fed from +3V3SD
    const esp_vfs_fat_mount_config_t m = {
        .format_if_mount_failed = false, .max_files = 2, .allocation_unit_size = 0,
    };
    const esp_err_t e = esp_vfs_fat_sdmmc_mount(CARD_ROOT, &host, &slot, &m, &s_card);
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "mount failed: %s", esp_err_to_name(e));
        s_card = NULL;
        board_float_card_pins();
        return e;
    }
    ESP_LOGI(TAG, "card mounted, %d kHz", s_card->real_freq_khz);
    return ESP_OK;
}

void card_unmount(void)
{
    if (s_card) {
        const esp_err_t e = esp_vfs_fat_sdcard_unmount(CARD_ROOT, s_card);
        if (e != ESP_OK) ESP_LOGW(TAG, "unmount: %s", esp_err_to_name(e));
        s_card = NULL;
    }
    board_float_card_pins();                           // the driver leaves CLK and CMD driven
}

bool card_mounted(void) { return s_card != NULL; }

// Folders are added to the list while it is being walked, so there is no
// recursion and only one folder is open at a time.
esp_err_t card_scan(playlist_t *pl)
{
    static char path[300];
    for (uint16_t d = 0; d < pl->dir_count; d++) {
        const int n = snprintf(path, sizeof(path), CARD_ROOT "%s", pl_dir(pl, d));
        if (n < 0 || (size_t)n >= sizeof(path)) continue;
        DIR *dir = opendir(path);
        if (!dir) {
            if (d == 0) return ESP_FAIL;
            continue;
        }
        const struct dirent *e;
        int k = 0;
        while ((e = readdir(dir)) != NULL) {
            if (++k % 64 == 0) esp_task_wdt_reset();
            if (e->d_type == DT_DIR) {
                if (!pl_skip_dir(e->d_name)) pl_add_dir(pl, d, e->d_name);
            } else if (pl_is_mp3(e->d_name)) {
                pl_add_track(pl, d, e->d_name);
            }
        }
        closedir(dir);
        esp_task_wdt_reset();
    }
    pl_sort(pl);
    ESP_LOGI(TAG, "%u tracks in %u folders, %lu bytes of names%s", pl->count, pl->dir_count,
             (unsigned long)pl->used, pl->truncated ? " (LIST FULL, some left out)" : "");
    return ESP_OK;
}
