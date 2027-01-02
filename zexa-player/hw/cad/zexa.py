#!/usr/bin/env python3
"""Zexa USB-stick MP3 player enclosure, rev B concept (Bluetooth). Millimetres.
Run: python3 hw/cad/zexa.py   -> STEP + STL in hw/cad/out, shared assembly coordinates.
X = length (plug to -X, body left end at 0), Y = width, Z = thickness (front = +Z).
Sources/status of interface dimensions: interfaces.csv. "ASSUMED" = confirm before making.
"""
from pathlib import Path
import cadquery as cq

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"
OUT.mkdir(exist_ok=True)

# ---- Envelope (design) ----
L, W, T = 92.0, 25.0, 12.4
CAP_L = 17.0              # cap length beyond x=0
R_PLAN, R_EDGE = 9.0, 3.0 # plan corner radius, edge fillet
WALL, SPLIT = 1.5, T / 2
SEAM_R, CAP_GAP = 0.4, 0.15
# ---- Cited parts ----
ESP = (13.2, 19.0, 2.4); ESP_PCB, ESP_ANT = 0.8, 5.4   # ESP32-MINI-1 across the board, antenna at +Y
JACK = (14.5, 6.0, 5.0); JACK_BARREL, JACK_OD, JACK_ID, JACK_AXIS = 2.5, 5.0, 3.6, 2.5
JACK_TERM_W, JACK_TERM_REAR = 9.0, 2.0
USB = (18.8, 12.0, 4.5); USB_PROJ, USB_TOP, PCB_T = 15.05, 3.20, 1.2
# ---- ASSUMED placeholders ----
SDS = (14.0, 15.2, 1.83)          # microSD socket
CARD = (11.0, 15.0, 0.7)          # microSD card, contact-end thickness
OLED = (30.0, 11.5, 1.5); ACTIVE = (22.4, 5.6)
BATT = (29.5, 19.0, 3.2)          # LiPo pouch
SW = (3.0, 2.5, 1.6)              # Omron B3U-1000P, plan size from the KiCad footprint, height ASSUMED
POST_GAP = 0.1
# ---- Z stack, bottom to top ----
ESP_GAP, JACK_GAP = 0.3, 0.5      # jack housing height tolerance is +/-0.5
Z_PB = WALL + ESP_GAP + ESP[2]    # PCB bottom 4.2
Z_PT = Z_PB + PCB_T               # PCB top    5.4
Z_IN = T - WALL                   # front wall inner face 10.9
assert Z_PT + JACK[2] + JACK_GAP <= Z_IN + 1e-6
Z_USB = Z_PT + USB_TOP - USB[2] / 2
Z_JACK = Z_PT + JACK_AXIS
Z_OLED = Z_IN - 0.1 - OLED[2]     # 9.3
Z_BATT = Z_PT + 0.2               # adhesive
assert Z_OLED - (Z_BATT + BATT[2]) >= 0.45   # pouch swelling room
# ---- Plan positions ----
PCB_X0, PCB_X1, PCB_HW = 1.8, L - 2.6, 9.9
OLED_X, WIN = 28.0, (28.0, 9.6, 1.4); WIN_R, WIN_CLR = 3.0, 0.1
RING_X, RING_OD, RING_ID, CLR_BTN, PROUD = 63.5, 15.0, 7.2, 0.2, 0.4
ESP_X0, BATT_X0, SD_X = 45.3, 11.8, 34.0
ESP_Y0 = -9.1
assert ESP_X0 - (BATT_X0 + BATT[0]) >= 3.9   # battery stays clear of the antenna end
CARD_OUT = -1.48              # inserted card sits this far inside the outer face; push-push socket
SCREWS = [(x, s * 8.0) for x in (9.6, L - 9.6) for s in (1, -1)]
BOSS_D, PILOT, SHANK, HEAD_D, CBORE, CB_DEP, SCR_L = 3.8, 1.3, 1.9, 2.8, 3.2, 1.3, 8.0
LIP_T, LIP_CLR, LIP_UP = 0.8, 0.1, 1.5
LOGO_H, LOGO_D, LOGO_CLR = 4.4, 0.3, 0.04
LOGO_RIGHT, LOGO_BOTTOM = L - 5.6, -7.3


def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def cyl(x, y, d, z0, z1):
    return cq.Workplane("XY").center(x, y).circle(d / 2).extrude(z1 - z0).translate((0, 0, z0))


def xcyl(y, z, d, x0, x1):
    return cq.Workplane("YZ").center(y, z).circle(d / 2).extrude(x1 - x0).translate((x0, 0, 0))


def pill(i, edge=True):
    """Whole-device envelope (body + cap) inset by i."""
    b = box(-CAP_L + i, L - i, -W / 2 + i, W / 2 - i, i if edge else 0, T - i if edge else T)
    b = b.edges("|Z").fillet(R_PLAN - i)
    return b.faces("|Z").edges().fillet(R_EDGE - i) if edge else b


P = {}
env = pill(0)
body = env.intersect(box(0, 200, -50, 50, -1, 50)).faces("<X").edges().fillet(SEAM_R)
cap = env.intersect(box(-200, -CAP_GAP, -50, 50, -1, 50)).faces(">X").edges().fillet(SEAM_R)
cavity = pill(WALL).intersect(box(WALL, 200, -50, 50, -1, 50))
hull = body.cut(cavity)

# ---- openings through both halves ----
UX0 = PCB_X0 - USB_PROJ
hull = hull.cut(box(-1, WALL + .1, -USB[1] / 2 - .2, USB[1] / 2 + .2, Z_USB - USB[2] / 2 - .2, Z_USB + USB[2] / 2 + .2))
hull = hull.cut(xcyl(0, Z_JACK, JACK_OD + 0.5, L - 2.5, L + 1))

# ---- bottom shell: floor bosses, alignment lip, slot, LED ----
bot = hull.intersect(box(-1, 200, -50, 50, -1, SPLIT))
lip_out = pill(WALL + LIP_CLR, False).cut(pill(WALL + LIP_CLR + LIP_T, False))
root = pill(WALL - .05, False).cut(pill(WALL + LIP_CLR + LIP_T, False))
lip = lip_out.intersect(box(WALL + .1, 200, -50, 50, SPLIT - .1, SPLIT + LIP_UP)).union(
    root.intersect(box(WALL + .1, 200, -50, 50, SPLIT - 1.2, SPLIT)))
lip = lip.cut(box(L - 8, L, -3.4, 3.4, 0, T))
bot = bot.union(lip)
for x, y in SCREWS:
    bot = bot.union(cyl(x, y, BOSS_D, WALL - .2, Z_PB))
for x, y in SCREWS:
    bot = bot.cut(cyl(x, y, SHANK, -1, T)).cut(cyl(x, y, CBORE, -1, CB_DEP))
Z_CARD = Z_PB - SDS[2] / 2 - CARD[2] / 2
slot = box(SD_X - 6, SD_X + 6, -W / 2 - 1, -W / 2 + WALL + .3, Z_CARD - .3, Z_CARD + CARD[2] + .3).edges("|Y").fillet(.5)
LED = (22.3, 3.7)
led = cq.Workplane("XZ").center(*LED).circle(.5).extrude(-5).translate((0, W / 2 - 3.5, 0))
scoop = cyl(SD_X, -W / 2 - 5.2, 15, 0, SPLIT - .6).intersect(box(0, L, -20, 20, 1.2, SPLIT))
P["shell_bottom"] = bot.cut(scoop).cut(slot).cut(led)

# ---- top shell ----
top = hull.intersect(box(-1, 200, -50, 50, SPLIT, 50))
for x, y in SCREWS:
    top = top.union(cyl(x, y, BOSS_D, Z_PT + .1, Z_IN + .2)).cut(cyl(x, y, PILOT, 0, CB_DEP + SCR_L + .4))


def window(c, z0, z1):
    return box(OLED_X - WIN[0] / 2 - c, OLED_X + WIN[0] / 2 + c, -WIN[1] / 2 - c, WIN[1] / 2 + c, z0, z1).edges("|Z").fillet(WIN_R + c)


top = top.cut(window(WIN_CLR, Z_IN - 1, T + 1)).cut(cyl(RING_X, 0, RING_OD + 2 * CLR_BTN, Z_IN - 1, T + 1))

# ---- logo ----
def text(size):
    return cq.Workplane("XY").text("ゼクサ", size, LOGO_D, fontPath=str(HERE / "MPLUSRounded1c-Black.ttf"), combine=False)
size = 5 * LOGO_H / cq.Compound.makeCompound(text(5).vals()).BoundingBox().ylen
g = cq.Compound.makeCompound(text(size).vals())
bb = g.BoundingBox()
g = g.translate(cq.Vector(LOGO_RIGHT - bb.xmax, LOGO_BOTTOM - bb.ymin, T - LOGO_D - bb.zmin))
P["logo"] = cq.Workplane(obj=g)
for s in g.Solids():
    # offset wire is resampled to a fine polygon: raw offset curves do not survive STEP export
    f = s.faces("<Z")
    assert not f.innerWires(), "glyph has a counter; add it to the recess"
    w = f.outerWire().offset2D(LOGO_CLR)[0]
    pts = w.positions([i / 400 for i in range(400)])
    top = top.cut(cq.Workplane(obj=cq.Solid.extrudeLinear(cq.Wire.makePolygon(pts, close=True), [], cq.Vector(0, 0, 1))))
P["shell_top"] = top

# ---- cap ----
cap = cap.cut(box(UX0 - 1.0, 1, -USB[1] / 2 - .12, USB[1] / 2 + .12, Z_USB - USB[2] / 2 - .12, Z_USB + USB[2] / 2 + .12))
P["usb_cap"] = cap

# ---- front parts ----
P["window"] = window(0, T - WIN[2], T)
ring = cyl(RING_X, 0, RING_OD, Z_IN - .9, T + PROUD).faces(">Z").edges().fillet(.6)
ring = ring.union(cyl(RING_X, 0, RING_OD + 1.8, Z_IN - .9, Z_IN - .25)).cut(cyl(RING_X, 0, RING_ID, 0, 30))
for dx, dy in ((6.5, 0), (-6.5, 0), (0, 6.5), (0, -6.5)):   # posts that press the switches
    ring = ring.union(cyl(RING_X + dx, dy, 1.4, Z_PT + SW[2] + POST_GAP, Z_IN - .5))
P["ring"] = ring.faces(">Z").edges("%CIRCLE").edges(cq.selectors.RadiusNthSelector(0)).fillet(.3)
btn = cyl(RING_X, 0, RING_ID - 2 * CLR_BTN, Z_IN - 1.8, T + PROUD).faces(">Z").edges().fillet(.35)
btn = btn.union(cyl(RING_X, 0, RING_ID + 1.4, Z_IN - 1.8, Z_IN - 1.2)).union(cyl(RING_X, 0, 1.4, Z_PT + SW[2] + POST_GAP, Z_IN - 1.5))
Rs = 14.0                                                   # dish 0.3 deep
P["center_button"] = btn.cut(cq.Workplane("XY").sphere(Rs).rotate((0, 0, 0), (1, 0, 0), 90).translate((RING_X, 0, T + PROUD - .3 + Rs)))

# ---- internals ----
pcb = box(PCB_X0, PCB_X1, -PCB_HW, PCB_HW, Z_PB, Z_PT).edges("|Z and >X").fillet(6.4)
# the plug's rear 3 mm sits on top of the board (Same Sky drawing): straight edge, no notch
for x, y in SCREWS:
    pcb = pcb.cut(cyl(x, y, SHANK, 0, T))
P["pcb"] = pcb
z0, z1, h, e = Z_USB - USB[2] / 2, Z_USB + USB[2] / 2, USB[1] / 2, UX0 + USB[0]
plug = box(UX0, e, -h, h, z0, z1).edges("|X").fillet(.5).cut(box(UX0 - 1, e - 1, -h + .3, h - .3, z0 + .3, z1 - .3))
for s in (1, -1):
    plug = plug.cut(box(UX0 + 5.2, UX0 + 7.7, s * 2.9 - 1.1, s * 2.9 + 1.1, z0 - 1, z1 + 1))
over_pcb = box(PCB_X0 - .25, e + 1, -20, 20, 0, Z_PT)
P["usb_plug"] = plug.cut(over_pcb)
P["usb_tongue"] = box(UX0 + .4, e - 1, -h + .35, h - .35, z0 + .35, z0 + 2.2).cut(over_pcb)   # insulator, look only
c = None
for y in (-3.5, -1, 1, 3.5):
    b = box(UX0 + (1.2 if abs(y) > 2 else 2.2), UX0 + 9, y - .5, y + .5, z0 + 2.2, z0 + 2.3)
    c = b if c is None else c.add(b)
P["usb_contacts"] = c
jx = L - .2 - JACK_BARREL                                   # housing front face
jack = box(jx - JACK[0], jx, -3, 3, Z_PT, Z_PT + JACK[2]).union(xcyl(0, Z_JACK, JACK_OD, jx - .1, jx + JACK_BARREL))
for x in (jx - 12, jx - 7, jx - 3):
    jack = jack.union(box(x - 1, x + 1, -JACK_TERM_W / 2, JACK_TERM_W / 2, Z_PT, Z_PT + .3))
jack = jack.union(box(jx - JACK[0] - JACK_TERM_REAR, jx - JACK[0] + .1, -1, 1, Z_PT, Z_PT + .3))
P["jack"] = jack.cut(xcyl(0, Z_JACK, JACK_ID, jx - 13, L + 1))
ycard = -W / 2 - CARD_OUT
P["sd_card"] = box(SD_X - 5.5, SD_X + 5.5, ycard, ycard + CARD[1], Z_CARD, Z_CARD + CARD[2]).edges("|Z").fillet(.8)
P["sd_socket"] = box(SD_X - SDS[0] / 2, SD_X + SDS[0] / 2, -9.35, -9.35 + SDS[1], Z_PB - SDS[2], Z_PB).cut(
    box(SD_X - 5.6, SD_X + 5.6, -20, ycard + CARD[1] + .8, Z_CARD - .1, Z_CARD + CARD[2] + .1))
P["battery"] = box(BATT_X0, BATT_X0 + BATT[0], -BATT[1] / 2, BATT[1] / 2, Z_BATT, Z_BATT + BATT[2]).edges("|X").fillet(1.0)
P["oled"] = box(OLED_X - OLED[0] / 2, OLED_X + OLED[0] / 2, -OLED[1] / 2, OLED[1] / 2, Z_OLED, Z_OLED + OLED[2])
P["esp32"] = box(ESP_X0, ESP_X0 + ESP[0], ESP_Y0, ESP_Y0 + ESP[1], Z_PB - ESP_PCB, Z_PB).union(
    box(ESP_X0 + .62, ESP_X0 + ESP[0] - .62, ESP_Y0 + .62, ESP_Y0 + ESP[1] - ESP_ANT - .6, Z_PB - ESP[2], Z_PB - ESP_PCB))
sw = None
for dx, dy in ((0, 0), (6.5, 0), (-6.5, 0), (0, 6.5), (0, -6.5)):
    a, b_ = (SW[1], SW[0]) if dx else (SW[0], SW[1])
    s = box(RING_X + dx - a / 2, RING_X + dx + a / 2, dy - b_ / 2, dy + b_ / 2, Z_PT, Z_PT + SW[2])
    sw = s if sw is None else sw.add(s)
P["switches"] = sw
scr = None
for x, y in SCREWS:
    s = cyl(x, y, HEAD_D, .2, CB_DEP).union(cyl(x, y, PILOT, CB_DEP - .1, CB_DEP + SCR_L))  # shaft at pilot size
    s = s.cut(cyl(x, y, 1.3, 0, .7))
    scr = s if scr is None else scr.add(s)
P["screws"] = scr

if __name__ == "__main__":
    for n, w in P.items():
        v = w.vals()
        s = v[0] if len(v) == 1 else cq.Compound.makeCompound([q for a in v for q in a.Solids()])
        cq.exporters.export(cq.Workplane(obj=s), str(OUT / f"{n}.step"))
        cq.exporters.export(cq.Workplane(obj=s), str(OUT / f"{n}.stl"), tolerance=0.02, angularTolerance=0.1)
        b = s.BoundingBox()
        print(f"{n:14s} solids {len(s.Solids())} valid {s.isValid()} {b.xlen:.2f} x {b.ylen:.2f} x {b.zlen:.2f}")
