idf_component_register(SRCS "player.c" INCLUDE_DIRS "include"
    PRIV_REQUIRES board logic minimp3 dac btaudio storage esp_timer)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
