# Zexa board, rev B (Bluetooth), WORK IN PROGRESS

**The board here is placed but not routed yet.** The notes below still describe rev A, which is complete and kept in `rev-a/`.

Open `zexa.kicad_pro` in KiCad 10. 4 layers, 1.2 mm, 75.6 x 19.8 mm: signals / ground / 3.3 V / signals.
Minimum track 0.15 mm, clearance 0.13 mm, via 0.45 / 0.2 mm.

Checks (KiCad 10.0.9): ERC 0 violations; DRC 0 errors, 0 unrouted, 0 schematic mismatches.
6 warnings: connector silkscreen outlines cross the board edge, harmless.

## Before ordering
- J1 (GCT USB1061) is obsolete. Choose a current mid-mount USB-A plug and redraw its footprint.
- J5 assumes an I2C OLED module wired GND, VCC, SCL, SDA. Check yours: many swap the first two.
- The LiPo cell must have a protection circuit. Charge current is 100 mA (R3); match it to the cell.
- Q1, D2, D3 and U1 were checked for topology only; no datasheet was reviewed.
- Autorouted. Have someone review the audio, USB and power routing. USB impedance is not controlled (full speed, short run).
- ESP32 antenna keep-out removed on purpose: this board must not use the radio.
- Nothing has been built or measured.

## How it was made
`circuit.py` (nets) -> `gen_sch.py` -> netlist -> `placement.py` + `gen_pcb.py` -> `router_input.py` -> Freerouting 1.9
-> `finish_pcb.py` with `/VBAT_SENSE:C11.1:R9.1 /VBAT_SENSE:R9.1:R8.2 /VBAT_SENSE:R8.2:U5.5 VSYS:U3.3:Q1.2`.
Re-running the generators overwrites hand edits, so stop using them once you edit in KiCad.
