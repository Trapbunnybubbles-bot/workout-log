# Zexa board, rev B: headphone jack and Bluetooth

Open `zexa.kicad_pro` in KiCad 10. 4 layers, 1.2 mm, 87.6 x 19.8 mm: signals / 3.3 V / ground / signals (chips).
Minimum track 0.15 mm, clearance 0.13 mm, via 0.45 / 0.2 mm. Rev A (wired only) is in `rev-a/`.

Checks (KiCad 10.0.9): ERC 0 violations; DRC 0 errors, 0 unrouted, 0 schematic mismatches.
6 warnings: connector silkscreen outlines cross the board edge, harmless.

## How it works
- U5 ESP32-MINI-1-N4 has Bluetooth Classic, needed for ordinary Bluetooth headphones (the rev A chip has LE only).
- U5 has no USB, so U8 (USB2244) makes the microSD card appear as a USB drive.
- +3V3SD (U7) feeds the card and U8, and is off in sleep.

## Firmware must (done in `../../firmware`, untested on hardware)
- Hold RD_nRST low while playing. On USB_DET: float the card pins, power-cycle +3V3SD, then release RD_nRST. Reverse on unplug.
- Use the card in 1-bit SDMMC slot 1 (IO14, IO15, IO2). Leave IO13 unconnected: the driver drives it high.
- Ignore SD_DET while +3V3SD is off.
- First load: 3.3 V serial adapter on TP1, TP2, TP4; hold PLAY and touch TP3 to TP4. Later updates: a file on the card.

## Before ordering
- J1 is Same Sky UP2-AH-1-TH (UP2-AH-4-TH has thicker gold, same footprint). Listed in the maker's catalogue; distributor stock not checked. Its drawing has no pin numbers: 1 to 4 follow the USB-A standard.
- J5 assumes an I2C OLED wired GND, VCC, SCL, SDA. Many modules swap the first two.
- The LiPo cell needs a protection circuit. Charge current is 100 mA (R3).
- Crystal Y1: about 12 pF load, to suit C31 and C32 (18 pF).
- USB (480 Mbit/s) is short, about 7 and 11 mm for the two lines, with no layer changes, but was not routed as a 90 ohm controlled pair.
- On USB the board can draw more than the 100 mA allowed before the computer accepts it. Fine for a prototype, not for sale.
- Antenna: copper stays 2.5 mm or more away at the sides, but no maker clearance figure was found and range is untested. Use a plastic shell and no metallic paint.
- Q1, D2, D3, U1 and Y1 were checked for topology only. Autorouted: have audio, USB and power routing reviewed.
- Nothing has been built or measured. A Bluetooth product needs radio certification before it is sold.

## How it was made
`circuit.py` -> `gen_sch.py` -> netlist -> `placement.py` + `gen_pcb.py` -> `router_input.py` -> Freerouting 1.9
-> `finish_pcb.py` with `/SD_PWR:R26.1:U7.3 /I2S_DIN:U5.15:U6.5 /SD_CMD:J4.3:U5.19 /SD_CLK:J4.5:R22.2 /SD_CMD:J4.3:U8.11 VSYS:C22.1:C17.1`.
Re-running the generators overwrites hand edits, so stop using them once you edit in KiCad.
