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
# GCT USB1061 drawing, sheet 1, "Recommended PCB Layout". Origin: board edge, centre line; board is at -y, plug points to +y.
f = new('USB_A_Plug_GCT_USB1061_MidMount', 'GCT USB1061 USB-A plug, mid-mount, 1.2 mm board, board edge at y=0. From drawing dated 2014-12-02. OBSOLETE part')
for n, x in (('4', -3.5), ('3', -1), ('2', 1), ('1', 3.5)): pad(f, n, x, -5.5, 1.2, 2.3)
for s in (-1, 1): pad(f, 'SH', 5.85 * s, -2.75, 1.2, 3.0, 'slot', (.7, 2.5)); pad(f, '', 2.25 * s, -2.75, 1.1, 1.1, 'np', (1.1, 1.1))
rect(f, -6, -3.75, 6, 15.05, p.F_Fab); poly(f, [(-4.4, -6.9), (4.4, -6.9), (4.4, -4.5), (6.7, -4.5), (6.7, 15.3), (-6.7, 15.3), (-6.7, -4.5), (-4.4, -4.5)], p.F_CrtYd); done(f, -7.6, 5)
for n in (2, 4):
    f = new(f'WirePads_1x0{n}', f'{n} solder pads for wires, 1.0 x 1.8 mm, 1.6 mm pitch')
    for i in range(n): pad(f, str(i + 1), 0, 1.6 * (i - (n - 1) / 2), 1.8, 1.0)
    h = .8 * n; rect(f, -1.1, -h - .1, 1.1, h + .1, p.F_CrtYd, .05); rect(f, -.9, -h + .3, .9, h - .3, p.F_Fab); done(f, -h - .8, h + .8)
# Same land pattern as the library ESP32-S2/S3-MINI-1; antenna keep-out and its courtyard removed because the radio is unused.
f = p.FootprintLoad(sys.argv[1] + '/RF_Module.pretty', 'ESP32-S2-MINI-1'); f.SetFPID(p.LIB_ID('Zexa', 'ESP32-S3-MINI-1_RadioOff'))
f.SetLibDescription('ESP32-S3-MINI-1 land pattern WITHOUT the antenna keep-out. Only for boards that never use the radio')
for z in list(f.Zones()): f.Remove(z)
for g in list(f.GraphicalItems()):
    if g.GetLayer() == p.F_CrtYd or g.GetLayer() in (p.Cmts_User, p.Dwgs_User): f.Remove(g)
rect(f, -7.95, -10.0, 7.95, 10.5, p.F_CrtYd, .05); IO.FootprintSave(H, f)
