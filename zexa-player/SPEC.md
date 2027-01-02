# ゼクサ (Zexa) USB-stick MP3 player: spec, rev B concept

Shared brief for every agent. Lengths in mm.

**Product.** A slim USB stick that plays MP3s from microSD through a 3.5 mm headphone jack or
Bluetooth headphones.
It plugs straight into a USB-A port to charge and to load music.

| Block | Part |
|---|---|
| MCU | Espressif ESP32-MINI-1-N4 (Bluetooth Classic audio, software MP3 decode) |
| USB card reader | Microchip USB2244-AEZG-06 (card appears as a USB drive) |
| Card supply | Diodes AP2112K-3.3TRG1, switched off in sleep |
| Audio DAC + headphone amp | TI TLV320DAC3100IRHBR |
| LiPo charger | Microchip MCP73831T-2ACI/OT |
| 3.3 V LDO | Diodes AP2112K-3.3TRG1 |
| 1.8 V LDO (DAC core, DVDD 1.65-1.95 V) | Diodes AP2112K-1.8TRG1 (same family and package as the 3.3 V part) |
| microSD socket | Hirose DM3AT-SF-PEJM5 |
| 3.5 mm jack | Same Sky SJ-3523-SMT |
| USB plug | USB Type-A 2.0 male. GCT USB1061-GF-L-A is the cited geometry reference only: it is OBSOLETE, pick a current part before ordering |
| Display | 0.91 in 128x32 OLED, generic (ASSUMED) |
| Battery | 1S LiPo pouch, as large as fits (ASSUMED) |

**Axes.** X = length, Y = width, Z = thickness. Body's left end is X=0, USB plug points to -X,
jack exits at +X. Front face is +Z. "Bottom right" of the front is +X, -Y.

**As built (rev B).** 92 x 25 x 12.4, or 109 x 25 x 12.4 with the cap on; the left end is flat so that the cap
continues the body as one pill.

**Body target.** About 80 x 25 x 11.5 (each may grow if parts do not fit; say why). Rounded
pill-like ends, soft edges, two-piece shell split at mid thickness, removable USB cap.

**Front, left to right.** Flush black OLED window, then a round 5-way control ring (play/pause
in the centre; volume up/down; previous/next).

**Edges.** microSD slot on one long side; tiny charge LED hole; jack at the +X end.

**Logo.** ゼクサ in bold gothic katakana at the front's bottom right, recessed 0.3, clear of the
ring and body edge. Separate inlay solid so that it can take its own colour.

**Process.** Concept for resin or FDM print; wall 1.5 nominal, 1.2 minimum.
