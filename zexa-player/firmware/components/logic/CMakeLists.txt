# Plain C, no hardware or ESP-IDF calls: everything here is tested on the host.
idf_component_register(
    SRCS "buttons.c" "playlist.c" "dac_pll.c" "resample.c" "battery.c"
         "handover.c" "mp3info.c" "volume.c" "ui.c" "font8x8.c" "splash.c"
    INCLUDE_DIRS "include")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror -O2)
