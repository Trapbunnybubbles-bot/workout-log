idf_component_register(SRCS "card.c" "settings.c" "update.c" INCLUDE_DIRS "include"
    REQUIRES logic
    PRIV_REQUIRES board fatfs sdmmc esp_driver_sdmmc nvs_flash app_update esp_timer bootloader_support)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
