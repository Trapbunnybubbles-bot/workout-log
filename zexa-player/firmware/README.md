# Zexa firmware, rev B

ESP-IDF v5.5.7, C, for the ESP32-MINI-1-N4. **Never run on a real board.** The logic is tested on a
computer, and an altered build (fake DAC, battery, buttons and USB_DET) ran in Espressif's emulator.
Sound, Bluetooth, the display, USB and sleep current have never been tried.

## Buttons
| Button | Press | Does |
|---|---|---|
| PLAY | under 0.8 s | play / pause; tries the card again if there is none |
| PLAY | let go between 0.8 and 3 s | Bluetooth: look for headphones in pairing mode for up to 60 s. Again: back to the jack |
| PLAY | hold 3 s | off (deep sleep). PLAY, or plugging in USB, turns it on |
| NEXT | press | next track |
| PREV | press | start of this track if more than 3 s in, otherwise the previous one |
| VOL + / - | press or hold | 30 steps of 1.5 dB, separate for jack and Bluetooth |

Switches off by itself after 5 minutes paused. The display dims after 15 s and goes dark after 60 s.
At start it reconnects to the last headphones, unless you went back to the jack by hand.

## Build and test
    ./test/host/run.sh          # needs only gcc
    idf.py build                # the target is set in sdkconfig.defaults
    idf.py size

## First flash, over the test pads
Use a **3.3 V** USB serial adapter: TP1 is the board's TX (to adapter RX), TP2 its RX (to adapter TX), TP4 ground.
1. Power the board from the battery or USB.
2. Hold PLAY, touch TP3 to TP4 for a moment, let go of PLAY. The ROM loader prints nothing: that is normal here.
3. `idf.py -p PORT -b 460800 --before no_reset --after no_reset flash`
4. Touch TP3 to TP4 again to start. Log: `idf.py -p PORT monitor --no-reset`.

## Update from the card
Copy `build/zexa-player.bin` to the top folder of the card as `zexa.bin` and unplug USB. The battery must be above
about 3.7 V. The player renames the file to `zexa.old` first, installs it into the spare slot, checks it and restarts.
The new version must then find the DAC and read the card, or the old one comes back. A refused file becomes `zexa.bad`.
If power fails during an update the old version keeps running: rename `zexa.old` to `zexa.bin` to try again.
Raise `PROJECT_VER` in `CMakeLists.txt` for each release.

## Layout
| Folder | Contents |
|---|---|
| `components/logic` | plain C, host-tested: press timing, playlist, DAC PLL, resampler, battery, USB handover, screens |
| `components/minimp3` | vendored decoder (CC0) and the stream reader around it, host-tested |
| `components/board` | `board_pins.h` is the only place with GPIO numbers; safe states, ADC, sleep |
| `components/dac`, `oled`, `btaudio`, `storage` | one driver each |
| `components/player` | the player task: files, decoding, output |
| `main` | buttons, screen, power, card ownership |

## Known limits
- Cards must be FAT32. Cards over 32 GB usually come as exFAT and need reformatting.
- About 1000 tracks, 200 folders and 32 KB of names; the rest is left out and the display says so.
- Titles are file names, not ID3 tags. No kana or kanji in the font: they show as boxes.
- A wall charger looks the same as a computer, so there is no playing while charging.
- Headphones must use Bluetooth Classic (A2DP). Memory is tight with Bluetooth on: read the two heap lines in the log.
- The battery curve is for a generic LiPo cell and the display is assumed to be an SSD1306: neither part is chosen yet.
  If the picture is upside down, set `OLED_ROTATE_180`.
- Do not hold PLAY while connecting the battery: that starts the serial loader, and the board looks dead until reset.
- Modules made before 2022 may hold a single-core chip, which this dual-core build does not start on.

## First checks on a board
1. Nothing plugged in, player asleep: +3V3SD at 0 V. Measure the battery current.
2. Playing: RD_nRST low, +3V3SD 3.3 V, BCLK 2.822 MHz at 44.1 kHz.
3. Jack with a 32 ohm load, not headphones: no thump at power-up, and at most about 0.22 Vrms at full volume.
4. Plug in USB: +3V3SD drops for 0.2 s **before** RD_nRST rises. Repeat on unplugging and when starting on USB.
5. Battery reading against a meter. Then Bluetooth: pairing, 30 minutes of a 320 kbit/s file, and the heap log.
