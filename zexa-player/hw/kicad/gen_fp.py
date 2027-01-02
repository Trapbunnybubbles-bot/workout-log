"""Project footprints. Run with KiCad's Python: python3 gen_fp.py KICAD_FOOTPRINT_DIR"""
import pcbnew as p, sys, os
mm = p.FromMM; V = lambda x, y: p.VECTOR2I(mm(x), mm(y))
H = os.path.dirname(os.path.abspath(__file__)) + '/zexa.pretty'; os.makedirs(H, exist_ok=True)

IO = p.PCB_IO_KICAD_SEXPR()
def new(n, d):
    f = p.FOOTPRINT(p.BOARD()); f.SetFPID(p.LIB_ID('Zexa', n)); f.SetLibDescription(d); f.SetAttributes(p.FP_SMD); return f
def pad(f, n, x, y, w, h, kind='smd', dr=None):
    a = p.PAD(f); a.SetNumber(n); a.SetPosition(V(x, y)); a.SetSize(V(w, h))
    if kind == 'smd': a.SetAttribute(p.PAD_ATTRIB_SMD); a.SetShape(p.PAD_SHAPE_RECT); a.SetLayerSet(p.PAD.SMDMask())
    elif kind == 'slot': a.SetAttribute(p.PAD_ATTRIB_PTH); a.SetShape(p.PAD_SHAPE_OVAL); a.SetDrillShape(p.PAD_DRILL_SHAPE_OBLONG); a.SetDrillSize(V(*dr)); a.SetLayerSet(p.PAD.PTHMask())
    else: a.SetAttribute(p.PAD_ATTRIB_NPTH); a.SetShape(p.PAD_SHAPE_CIRCLE); a.SetDrillSize(V(*dr)); a.SetLayerSet(p.PAD.UnplatedHoleMask())
    f.Add(a)
def rect(f, x0, y0, x1, y1, l, w=.1):
    s = p.PCB_SHAPE(f, p.SHAPE_T_RECT); s.SetStart(V(x0, y0)); s.SetEnd(V(x1, y1)); s.SetLayer(l); s.SetWidth(mm(w)); f.Add(s)
def poly(f, q, l):
    for a, c in zip(q, q[1:] + q[:1]):
        s = p.PCB_SHAPE(f, p.SHAPE_T_SEGMENT); s.SetStart(V(*a)); s.SetEnd(V(*c)); s.SetLayer(l); s.SetWidth(mm(.05)); f.Add(s)
def done(f, ry, vy):
    f.Reference().SetPosition(V(0, ry)); f.Value().SetPosition(V(0, vy)); f.Value().SetLayer(p.F_Fab)
    for t in (f.Reference(), f.Value()): t.SetTextSize(V(.8, .8)); t.SetTextThickness(mm(.12))
    IO.FootprintSave(H, f)
# Same Sky UP2-AH-TH datasheet rev 1.07, page 2, "Recommended PCB Layout". Origin: board edge, centre line; board is at -y, plug points to +y.
# Front face to locating pegs is 17.58; the board edge sits 15.05 behind the front face, under the plug's raised rear step (starts at 14.75).
f = new('USB_A_Plug_SameSky_UP2-AH-TH', 'Same Sky UP2-AH-1-TH / UP2-AH-4-TH USB 2.0 A plug, over the board edge, through hole. Board edge at y=0')
f.SetAttributes(p.FP_THROUGH_HOLE)
PEG = 17.58 - 15.05
for n, x in (('4', -3.5), ('3', -1), ('2', 1), ('1', 3.5)): pad(f, n, x, -PEG - 2.0, 1.6, 1.6, 'slot', (1.0, 1.0))
for s in (-1, 1): pad(f, 'SH', 5.85 * s, -PEG - .2, 1.7, 2.9, 'slot', (1.0, 2.2)); pad(f, '', 2.25 * s, -PEG, 1.0, 1.0, 'np', (1.0, 1.0))
rect(f, -6, -3.75, 6, 15.05, p.F_Fab); poly(f, [(-4.6, -5.6), (4.6, -5.6), (4.6, -4.5), (6.95, -4.5), (6.95, 15.3), (-6.95, 15.3), (-6.95, -4.5), (-4.6, -4.5)], p.F_CrtYd); done(f, -7.6, 5)
for n in (2, 4):
    f = new(f'WirePads_1x0{n}', f'{n} solder pads for wires, 1.0 x 1.8 mm, 1.6 mm pitch')
    for i in range(n): pad(f, str(i + 1), 0, 1.6 * (i - (n - 1) / 2), 1.8, 1.0)
    h = .8 * n; rect(f, -1.1, -h - .1, 1.1, h + .1, p.F_CrtYd, .05); rect(f, -.9, -h + .3, .9, h - .3, p.F_Fab); done(f, -h - .8, h + .8)
# ESP32-MINI-1 datasheet v1.8, figure 14. Origin: centre of the 13.6 mm pad area, antenna at -y.
f = new('ESP32-MINI-1', 'Espressif ESP32-MINI-1, 13.2 x 19.0 mm. Datasheet v1.8 figure 14. Keep all copper and metal away from the antenna area (y < -6.8)')
for i in range(13): pad(f, str(1 + i), -5.9, -4.8 + .8 * i, .8, .4); pad(f, str(28 + i), 5.9, 4.8 - .8 * i, .8, .4)
for i in range(14): pad(f, str(14 + i), -5.2 + .8 * i, 6.05, .4, .8); pad(f, str(41 + i), 5.2 - .8 * i, -6.05, .4, .8)
for x in (-1.5, 0, 1.5):
    for y in (-1.5, 0, 1.5): pad(f, '55', x, y, 1, 1)
rect(f, -6.6, -12.2, 6.6, 6.8, p.F_Fab); rect(f, -6.6, -12.2, 6.6, -6.8, p.F_Fab); rect(f, -6.75, -12.35, 6.75, 6.95, p.F_CrtYd, .05); rect(f, -6.6, -6.8, 6.6, 6.8, p.F_SilkS, .12); done(f, 0, 3)
