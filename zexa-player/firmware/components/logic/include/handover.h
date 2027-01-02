// Who owns the microSD card: the ESP32 or the USB reader. Pure state machine.
//
// Every change of owner goes DETACH -> OFF -> ON, so the card always starts from
// a power cycle and the two never drive it together.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    HO_BOOT,     // waiting for a steady USB_DET reading, everything off
    HO_DETACH,   // reader held in reset, waiting for the player to float the card pins
    HO_OFF,      // +3V3SD off
    HO_ON,       // +3V3SD on, nobody attached yet
    HO_PLAYER,
    HO_USB,
    HO_SLEEP,    // final: +3V3SD off
} ho_state_t;

#define HO_DEBOUNCE_MS 250
#define HO_RESET_MS    10     // reader reset before its supply goes (1 us is enough: DS00001979A p.26)
#define HO_OFF_MS      200    // AP2112K discharges the output through 60 ohm in shutdown
#define HO_ON_MS       50     // +3V3SD rise and card power-up
#define HO_STUCK_MS    8000

typedef struct {
    ho_state_t state;
    uint32_t since, raw_since;
    bool raw, usb, usb_known;
    bool want_sleep, want_cycle;
} handover_t;

typedef struct {
    bool sd_power;       // SD_PWR
    bool reader_run;     // RD_nRST high
    bool player_card;    // the player may use the card pins
} ho_out_t;

void ho_init(handover_t *h, uint32_t now_ms, bool usb_det);
// detached: the player confirms that it has unmounted and floated the card pins.
ho_out_t ho_step(handover_t *h, uint32_t now_ms, bool usb_det, bool detached);
void ho_sleep(handover_t *h);          // head for HO_SLEEP
void ho_power_cycle(handover_t *h);    // card swapped or not answering
bool ho_stuck(const handover_t *h, uint32_t now_ms);   // the player never let go: restart
ho_out_t ho_outputs(ho_state_t s);
