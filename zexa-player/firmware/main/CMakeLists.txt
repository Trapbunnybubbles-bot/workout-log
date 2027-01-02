idf_component_register(SRCS "main.c"
    PRIV_REQUIRES board logic oled dac btaudio storage player esp_timer esp_system esp_app_format)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
