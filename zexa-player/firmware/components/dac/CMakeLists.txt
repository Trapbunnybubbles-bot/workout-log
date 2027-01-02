idf_component_register(SRCS "dac.c" INCLUDE_DIRS "include" PRIV_REQUIRES board logic esp_driver_i2s)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
