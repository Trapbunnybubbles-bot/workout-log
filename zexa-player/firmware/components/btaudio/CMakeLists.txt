idf_component_register(SRCS "btaudio.c" INCLUDE_DIRS "include" PRIV_REQUIRES board bt esp_timer)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
