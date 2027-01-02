"""Build the placed, unrouted board from zexa.net. Run with KiCad's Python:
python3 gen_pcb.py FOOTPRINT_DIR OUT.kicad_pcb
Positions are enclosure coordinates from ../cad/zexa.py (X along the stick, Y up)."""
import pcbnew as p, re, sys, os
FD, OUTF = sys.argv[1], sys.argv[2]; H = os.path.dirname(os.path.abspath(__file__))
mm = p.FromMM; V = lambda X, Y: p.VECTOR2I(mm(100 + X), mm(100 - Y))
X0, X1, HW, RAD = 1.8, 89.4, 9.9, 6.4
ANT = (42.5, 61.0, 4.5)   # antenna clear zone: X from, X to, and everything above this Y, on every copper layer
b = p.NewBoard(OUTF); b.SetCopperLayerCount(4)
ds = b.GetDesignSettings(); ds.SetBoardThickness(mm(1.2)); ds.SetCopperLayerCount(4)
for l, n in ((p.In1_Cu, 'PWR.Cu'), (p.In2_Cu, 'GND.Cu')): b.SetLayerName(l, n); b.SetLayerType(l, p.LT_POWER)
def line(a, c):
    s = p.PCB_SHAPE(b, p.SHAPE_T_SEGMENT); s.SetStart(V(*a)); s.SetEnd(V(*c)); s.SetLayer(p.Edge_Cuts); s.SetWidth(mm(.1)); b.Add(s)
def arc(a, m, c):
    s = p.PCB_SHAPE(b, p.SHAPE_T_ARC); s.SetArcGeometry(V(*a), V(*m), V(*c)); s.SetLayer(p.Edge_Cuts); s.SetWidth(mm(.1)); b.Add(s)
k = RAD * (1 - 2 ** -.5)
line((X0, -HW), (X0, HW)); line((X0, HW), (X1 - RAD, HW)); arc((X1 - RAD, HW), (X1 - k, HW - k), (X1, HW - RAD))
line((X1, HW - RAD), (X1, -HW + RAD)); arc((X1, -HW + RAD), (X1 - k, -HW + k), (X1 - RAD, -HW)); line((X1 - RAD, -HW), (X0, -HW))

P = {}  # ref: X, Y, angle, side
def at(side, **kw):
    for r, v in kw.items(): P[r] = (*v, side)
exec(open(H + '/placement.py').read())

t = open(H + '/zexa.net').read(); nets = {}
for m in re.finditer(r'\(net\s+\(code "\d+"\)\s+\(name "([^"]*)"\)(.*?)(?=\(net\s+\(code|\Z)', t, re.S):
    n = p.NETINFO_ITEM(b, m[1]); b.Add(n)
    for r, q in re.findall(r'\(ref "([^"]+)"\)\s+\(pin "([^"]+)"\)', m[2]): nets[r, q] = n
def put(f, X, Y, a, s):
    f.SetPosition(V(X, Y))
    if s == 'B': f.Flip(V(X, Y), p.FLIP_DIRECTION_LEFT_RIGHT)
    f.SetOrientationDegrees(a)
    for x in (f.Reference(), f.Value()): x.SetLayer(p.B_Fab if s == 'B' else p.F_Fab); x.SetTextSize(p.VECTOR2I(mm(.6), mm(.6))); x.SetTextThickness(mm(.09)); x.SetPosition(f.GetPosition())
    f.Value().SetVisible(False)
for m in re.finditer(r'\(comp\s+\(ref "([^"]+)"\)\s+\(value "([^"]*)"\)\s+\(footprint "([^":]+):([^"]+)"\)(.*?)\(tstamps "([^"]+)"\)', t, re.S):
    ref, val, lib, name, mid, ts = m.groups()
    f = p.FootprintLoad(f'{H}/zexa.pretty' if lib == 'Zexa' else f'{FD}/{lib}.pretty', name)
    f.SetFPID(p.LIB_ID(lib, name)); f.SetReference(ref); f.SetValue(val); f.SetPath(p.KIID_PATH('/' + ts)); b.Add(f)
    for q in f.Pads():
        if (ref, q.GetNumber()) in nets: q.SetNet(nets[ref, q.GetNumber()])
    for fn, fv in re.findall(r'\(field \(name "(Description|Datasheet|MPN)"\) "([^"]*)"\)', re.sub(r'\s+', ' ', mid).replace('( ', '(')): f.SetField(fn, fv); f.GetField(fn).SetVisible(False)
    if ref not in P: print('UNPLACED', ref); P[ref] = (len(P) * 2, 25, 0, 'F')
    put(f, *P[ref])
    own = {'U5': 'ESP32-MINI-1', 'J3': 'SJ-3523-SMT', 'J1': 'UP2-AH-TH', 'U8': 'USB2244'}.get(ref)
    if own:
        f.Models().clear(); m3 = p.FP_3DMODEL(); m3.m_Filename = '${KIPRJMOD}/zexa.3dshapes/' + own + '.step'; f.Models().push_back(m3)
for i, (x, y) in enumerate([(x, s * 8.0) for x in (9.6, X1 - 7) for s in (1, -1)]):
    f = p.FOOTPRINT(b); f.SetFPID(p.LIB_ID('', 'Hole_1.9mm')); f.SetReference(f'H{i+1}'); f.SetAttributes(p.FP_BOARD_ONLY | p.FP_EXCLUDE_FROM_BOM | p.FP_EXCLUDE_FROM_POS_FILES)
    a = p.PAD(f); a.SetAttribute(p.PAD_ATTRIB_NPTH); a.SetShape(p.PAD_SHAPE_CIRCLE); a.SetSize(p.VECTOR2I(mm(1.9), mm(1.9))); a.SetDrillSize(p.VECTOR2I(mm(1.9), mm(1.9))); a.SetLayerSet(p.PAD.UnplatedHoleMask()); f.Add(a)
    for l in (p.F_CrtYd, p.B_CrtYd):
        s = p.PCB_SHAPE(f, p.SHAPE_T_CIRCLE); s.SetCenter(p.VECTOR2I(0, 0)); s.SetEnd(p.VECTOR2I(mm(2.0), 0)); s.SetLayer(l); s.SetWidth(mm(.05)); f.Add(s)
    b.Add(f); put(f, x, y, 0, 'F'); f.Reference().SetVisible(False)
def zone(net, layer, pri=0, pts=None):
    z = p.ZONE(b); z.SetLayer(layer); z.SetNet(b.FindNet(net)); o = z.Outline(); o.NewOutline()
    for x, y in pts or ((X0, -HW), (X0, HW), (X1, HW), (X1, -HW)): o.Append(V(x, y))
    z.SetLocalClearance(mm(.15)); z.SetMinThickness(mm(.15)); z.SetThermalReliefGap(mm(.2)); z.SetThermalReliefSpokeWidth(mm(.2)); z.SetAssignedPriority(pri)
    z.SetIslandRemovalMode(p.ISLAND_REMOVAL_MODE_ALWAYS); b.Add(z)
zone('+3V3', p.In1_Cu); zone('GND', p.In2_Cu)
SD = ((X0, -HW), (X0, HW), (42.3, HW), (42.3, -8.4), (66.5, -8.4), (66.5, -HW))   # power-layer area of the switched card supply
zone('+3V3SD', p.In1_Cu, 1, SD)
inSD = lambda x, y: x - 100 < 42.3 or (x - 100 < 66.5 and 100 - y < -8.4)
PLANES = ('GND', '+3V3', '+3V3SD')   # ground sits next to the chip side   # surface ground pours are added after routing, by finish_pcb.py
# ---- plane vias: every GND and +3V3 surface pad gets its own short stub and via before signals are routed ----
import math
VD, CL, TW = .45, .14, .25
rect = []   # x0, y0, x1, y1, net, side(s), hole radius for unplated holes
for f in b.GetFootprints():
    for q in f.Pads():
        c = q.GetBoundingBox(); lay = ('F' if q.IsOnLayer(p.F_Cu) else '') + ('B' if q.IsOnLayer(p.B_Cu) else '')
        rect.append((c.GetLeft()/1e6, c.GetTop()/1e6, c.GetRight()/1e6, c.GetBottom()/1e6, q.GetNetname() if q.GetAttribute() != p.PAD_ATTRIB_NPTH else '#hole', lay or 'FB', q.GetAttribute() == p.PAD_ATTRIB_NPTH))
def dist(x, y, r): return math.hypot(max(r[0] - x, 0, x - r[2]), max(r[1] - y, 0, y - r[3]))
vias, segs = [], []
def segd(x, y, s):
    (a, c), (d, e) = s[:2]; L = (d-a)**2 + (e-c)**2; t = max(0, min(1, ((x-a)*(d-a) + (y-c)*(e-c)) / L)); return math.hypot(x-a-t*(d-a), y-c-t*(e-c))
k = p.ZONE(b); k.SetIsRuleArea(True); k.SetZoneName('ANTENNA'); k.SetLayerSet(p.LSET.AllCuMask()); o = k.Outline(); o.NewOutline()
for x, y in ((ANT[0], ANT[2]), (ANT[0], HW), (ANT[1], HW), (ANT[1], ANT[2])): o.Append(V(x, y))
k.SetDoNotAllowTracks(True); k.SetDoNotAllowVias(True); k.SetDoNotAllowPads(True); k.SetDoNotAllowZoneFills(True); k.SetDoNotAllowFootprints(False); b.Add(k)
ban = [z.Outline() for z in b.Zones() if z.GetIsRuleArea()] + [z.Outline() for f in b.GetFootprints() for z in f.Zones() if z.GetDoNotAllowVias()]
def ok_via(x, y, net):
    m = .5   # power vias must land well inside their own part of the power layer
    if net == '+3V3' and any(inSD(x + a, y + c) for a in (-m, m) for c in (-m, m)): return False
    if net == '+3V3SD' and not all(inSD(x + a, y + c) for a in (-m, m) for c in (0, m)): return False
    if any(o.Collide(p.VECTOR2I(mm(x), mm(y)), mm(VD/2 + .05)) for o in ban): return False
    if not (101.8 + .5 < x < 100 + X1 - .5 and 90.1 + .5 < y < 109.9 - .5): return False
    if math.hypot(max(x - 100 - X1 + RAD, 0), max(abs(y - 100) - 3.5, 0)) > 5.9: return False
    for r in rect:
        if dist(x, y, r) < VD/2 + (.22 if r[6] else CL if r[4] != net else .05): return False
    if any(math.hypot(x-v[0], y-v[1]) < (.47 if v[2] == net else VD + CL) for v in vias): return False
    return not any(s[2] != net and segd(x, y, s) < VD/2 + TW/2 + CL for s in segs)
def ok_seg(a, c, net, side, w):
    for i in range(13):
        x, y = a[0] + (c[0]-a[0])*i/12, a[1] + (c[1]-a[1])*i/12
        if any((r[4] != net) and side in r[5] and dist(x, y, r) < w/2 + CL for r in rect): return False
        if any(v[2] != net and math.hypot(x-v[0], y-v[1]) < VD/2 + w/2 + CL for v in vias): return False
        if any(s[2] != net and s[3] == side and segd(x, y, s) < w/2 + TW/2 + CL for s in segs): return False
    return True
def add(x, y, px, py, net, side, w):
    n = b.FindNet(net); v = p.PCB_VIA(b); v.SetPosition(p.VECTOR2I(mm(x), mm(y))); v.SetWidth(mm(VD)); v.SetDrill(mm(.2)); v.SetNet(n); b.Add(v)
    k = p.PCB_TRACK(b); k.SetStart(p.VECTOR2I(mm(px), mm(py))); k.SetEnd(p.VECTOR2I(mm(x), mm(y))); k.SetWidth(mm(w)); k.SetLayer(p.B_Cu if side == 'B' else p.F_Cu); k.SetNet(n); b.Add(k)
    vias.append((x, y, net)); segs.append(((px, py), (x, y), net, side))
q = [q for q in b.FindFootprintByReference('U6').Pads() if q.GetNumber() == '28'][0].GetPosition(); add(q.x/1e6 + .8, q.y/1e6, q.x/1e6, q.y/1e6, '+3V3A', 'B', .2)   # headphone supply pin: drop to the top layer
def at_pad(r, n): return [q for q in b.FindFootprintByReference(r).Pads() if q.GetNumber() == n][0].GetPosition()
for A, Z, n_ in ((at_pad('U6', '3'), at_pad('C13', '1'), '+1V8'), (at_pad('U8', '13'), at_pad('C25', '1'), '/RD_V18')):   # core supplies: shortest possible link to their capacitors
    k = p.PCB_TRACK(b); k.SetStart(A); k.SetEnd(Z); k.SetWidth(mm(.2)); k.SetLayer(p.B_Cu); k.SetNet(b.FindNet(n_)); b.Add(k); segs.append(((A.x/1e6, A.y/1e6), (Z.x/1e6, Z.y/1e6), n_, 'B'))
for f in sorted(b.GetFootprints(), key=lambda f: (f.GetReference() not in ('U6', 'U5'), f.GetReference())):
    for q in f.Pads():
        net = q.GetNetname()
        if net not in PLANES or q.GetAttribute() != p.PAD_ATTRIB_SMD or ((f.GetReference(), q.GetNumber()) in (('U6', '33'), ('U8', '37'))): continue
        if f.GetReference() == 'U5' and 41 <= int(q.GetNumber()) <= 54 and int(q.GetNumber()) not in (42, 47, 53): continue   # chained below
        px, py = q.GetPosition().x/1e6, q.GetPosition().y/1e6; side = 'B' if q.IsOnLayer(p.B_Cu) else 'F'
        best = None; w = min(TW, min(q.GetBoundingBox().GetWidth(), q.GetBoundingBox().GetHeight())/1e6)
        for i in range(2, 30):
            for j in range(24):
                x, y = round(px + .1*i*math.cos(j*math.pi/12), 3), round(py + .1*i*math.sin(j*math.pi/12), 3)
                if ok_via(x, y, net) and ok_seg((px, py), (x, y), net, side, w): best = (x, y); break
            if best: break
        if best: add(*best, px, py, net, side, w)
        else: print('no plane via for', f.GetReference(), q.GetNumber(), net)
u = {int(q.GetNumber()): q.GetPosition() for q in b.FindFootprintByReference('U5').Pads() if q.GetNumber().isdigit()}
for i in range(41, 54):   # link the module's row of ground pads instead of a wall of vias
    k = p.PCB_TRACK(b); k.SetStart(u[i]); k.SetEnd(u[i + 1]); k.SetWidth(mm(.3)); k.SetLayer(p.B_Cu); k.SetNet(b.FindNet('GND')); b.Add(k)
def txt(s, X, Y, h, l, w):
    x = p.PCB_TEXT(b); x.SetText(s); x.SetPosition(V(X, Y)); x.SetLayer(l); x.SetTextSize(p.VECTOR2I(mm(h), mm(h))); x.SetTextThickness(mm(w))
    if l == p.B_SilkS: x.SetMirrored(True)
    b.Add(x)
txt('ゼクサ', 24, 2.5, 3.2, p.F_SilkS, .5); txt('ZEXA MP3  rev B', 24, -2, 1.2, p.F_SilkS, .18); txt('BAT + -', 40.6, -7.9, .8, p.F_SilkS, .12); txt('ANTENNA: KEEP CLEAR', 52, 7.2, .8, p.F_SilkS, .12)
b.BuildConnectivity(); p.SaveBoard(OUTF, b)
if '-v' in sys.argv:
    for r in ('U5', 'J4', 'U6', 'J1', 'J3', 'U1', 'U2'):
        f = b.FindFootprintByReference(r); print(r, ' '.join(f'{q.GetNumber()}:{q.GetPosition().x/1e6-100:.1f},{100-q.GetPosition().y/1e6:.1f}' for q in f.Pads() if q.GetNumber() and not (r == 'U5' and int(q.GetNumber()) > 45) and not (r == 'U6' and q.GetNumber() == '33')))
