idf_component_register(SRCS "board.c" INCLUDE_DIRS "include"
    REQUIRES esp_driver_gpio esp_driver_i2c esp_adc
    PRIV_REQUIRES logic esp_timer esp_hw_support esp_system)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
