idf_component_register(SRCS "oled.c" INCLUDE_DIRS "include" REQUIRES logic PRIV_REQUIRES board)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
