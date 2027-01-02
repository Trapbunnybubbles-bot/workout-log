idf_component_register(SRCS "minimp3.c" "mp3stream.c" INCLUDE_DIRS "include" REQUIRES logic)
# Speed matters more than size here. minimp3.h is third-party (CC0, see LICENSE).
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wall -Wextra -Werror)
