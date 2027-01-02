"""Write the Freerouting input: signal nets only, plane pads and vias as obstacles. Usage (KiCad Python): router_input.py PLACED.kicad_pcb OUT.dsn [3]
With 3, signals may also use the power layer."""
import pcbnew as p, sys
b = p.LoadBoard(sys.argv[1]); mm = p.FromMM
for z in [z for z in b.Zones() if not z.GetIsRuleArea()]: b.Delete(z)
if sys.argv[3:] == ['3']: b.SetLayerType(p.In1_Cu, p.LT_SIGNAL)
# the router drops tracks and vias that have no net, so stand them in with net-less round pads
import math
for i, t in enumerate(list(b.GetTracks())):
    if t.GetNetname() not in ('GND', '+3V3', '+3V3SD'): t.SetLocked(True); continue
    f = p.FOOTPRINT(b); f.SetFPID(p.LIB_ID('', f'OBST{i}')); f.SetReference(f'OB{i}'); via = t.GetClass() == 'PCB_VIA'; a, c = t.GetStart(), t.GetEnd(); f.SetPosition(a)
    n = 1 if via else max(2, int(math.hypot(c.x - a.x, c.y - a.y) / mm(.12)) + 1); w = mm(.45) if via else t.GetWidth()
    for k in range(n):
        q = p.PAD(f); u = k / max(1, n - 1); q.SetNumber(str(k + 1)); q.SetShape(p.PAD_SHAPE_CIRCLE); q.SetSize(p.VECTOR2I(w, w))
        if via: q.SetAttribute(p.PAD_ATTRIB_PTH); q.SetDrillSize(p.VECTOR2I(mm(.2), mm(.2))); q.SetLayerSet(p.PAD.PTHMask())
        else: q.SetAttribute(p.PAD_ATTRIB_SMD); l = p.LSET(); l.AddLayer(t.GetLayer()); q.SetLayerSet(l)
        f.Add(q); q.SetPosition(p.VECTOR2I(int(a.x + (c.x - a.x) * u), int(a.y + (c.y - a.y) * u)))
    b.Delete(t); b.Add(f)
for q in b.GetPads():
    if q.GetNetname() in ('GND', '+3V3', '+3V3SD'): q.SetNetCode(0)
# outline 0.13 mm smaller, so the router's 0.13 clearance becomes the 0.25 edge rule
f = lambda q: p.VECTOR2I(int(mm(145.6) + (q.x - mm(145.6)) * (1 - .13 / 43.8)), int(mm(100) + (q.y - mm(100)) * (1 - .13 / 9.9)))
for d in list(b.GetDrawings()):
    if d.GetLayer() == p.Edge_Cuts:
        if d.GetShape() == p.SHAPE_T_ARC: d.SetArcGeometry(f(d.GetStart()), f(d.GetArcMid()), f(d.GetEnd()))
        else: a, c = f(d.GetStart()), f(d.GetEnd()); d.SetStart(a); d.SetEnd(c)
assert p.ExportSpecctraDSN(b, sys.argv[2])
