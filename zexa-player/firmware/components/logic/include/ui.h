// Draws the 128x32 screens into a page-ordered framebuffer. Pure logic, so the
// host test can dump every screen as a picture.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define UI_W 128
#define UI_H 32
#define UI_FB_SIZE (UI_W * UI_H / 8)

typedef enum { UI_SPLASH, UI_PLAYER, UI_USB, UI_MESSAGE } ui_screen_t;
typedef enum { UI_BT_OFF, UI_BT_BUSY, UI_BT_ON } ui_bt_t;

typedef struct {
    ui_screen_t screen;
    const char *title;       // UTF-8; scrolls when too long
    const char *sub;         // second line of UI_MESSAGE
    bool playing;
    uint32_t elapsed_ms, total_ms;
    int track, tracks;       // 1-based
    int volume;              // 0..VOL_MAX
    int battery;             // percent, or -1 if unknown
    bool battery_low;
    ui_bt_t bt;
    uint32_t anim_ms;        // time since the title was first shown: scrolling and blinking
} ui_model_t;

void ui_draw(uint8_t fb[UI_FB_SIZE], const ui_model_t *m);
int ui_glyphs(const char *utf8);      // number of characters

extern const uint8_t font8x8[][8];    // columns, bit 0 at the top: U+0020..7E, U+00A0..FF, box
extern const uint8_t splash_bits[UI_FB_SIZE];
