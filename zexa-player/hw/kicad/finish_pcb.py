"""Import the routed session, add surface ground pours and stitching, fill. Usage (KiCad Python): finish_pcb.py PLACED.kicad_pcb ROUTES.ses OUT.kicad_pcb"""
import pcbnew as p, sys
b = p.LoadBoard(sys.argv[1]); mm = p.FromMM
# The session only holds signal nets: keep our own plane stubs and vias across the import.
keep = [(t.GetClass(), p.VECTOR2I(t.GetStart()), p.VECTOR2I(t.GetEnd()), t.GetWidth() if t.GetClass() != 'PCB_VIA' else 0, t.GetLayer(), t.GetNetname()) for t in b.GetTracks()]   # planes plus the hand-placed +3V3A via
assert p.ImportSpecctraSES(b, sys.argv[2])
for t in list(b.GetTracks()):
    if t.GetNetname() in ('', 'GND', '+3V3', '+3V3SD'): b.Delete(t)
for c, s, e, w, l, n in keep:
    t = p.PCB_VIA(b) if c == 'PCB_VIA' else p.PCB_TRACK(b)
    if c == 'PCB_VIA': t.SetPosition(s); t.SetWidth(mm(.45)); t.SetDrill(mm(.2))
    else: t.SetStart(s); t.SetEnd(e); t.SetWidth(w); t.SetLayer(l)
    t.SetNet(b.FindNet(n)); b.Add(t)
# ---- close what the autorouter left: grid A* on the two outer layers, obeying the same clearances ----
import math, heapq
def close(net, A, B, w=.2, cl=.14, g=.05, vd=.45):
    """A, B: (x, y, layer) in mm, board coordinates."""
    x0, y0 = min(A[0], B[0]) - 6, max(min(A[1], B[1]) - 6, 90.1); nx, ny = int((max(A[0], B[0]) + 6 - x0) / g), int((min(max(A[1], B[1]) + 6, 109.9) - y0) / g)
    L = (p.F_Cu, p.B_Cu); need = w/2 + cl; vneed = vd/2 + cl
    items = [(t.GetEffectiveShape(l), k, False) for t in b.GetTracks() if t.GetNetname() != net for k, l in enumerate(L) if t.IsOnLayer(l)]
    for q in b.GetPads():
        hole = q.GetAttribute() == p.PAD_ATTRIB_NPTH
        if q.GetNetname() != net or hole: items += [(q.GetEffectiveShape(l), k, hole) for k, l in enumerate(L) if hole or q.IsOnLayer(l)]
    same = [(v.GetPosition().x/1e6, v.GetPosition().y/1e6) for v in b.GetTracks() if v.GetClass() == 'PCB_VIA']
    bad, vbad = [set(), set()], set()
    for sh, k, hole in items:
        bb = sh.BBox(); m = vneed + .1
        for i in range(max(0, int((bb.GetLeft()/1e6 - m - x0)/g)), min(nx, int((bb.GetRight()/1e6 + m - x0)/g) + 1)):
            for j in range(max(0, int((bb.GetTop()/1e6 - m - y0)/g)), min(ny, int((bb.GetBottom()/1e6 + m - y0)/g) + 1)):
                c = p.VECTOR2I(mm(x0 + i*g), mm(y0 + j*g)); e = .09 if hole else 0
                if sh.Collide(c, mm(need + e)): bad[k].add((i, j))
                if sh.Collide(c, mm(vneed + e)): vbad.add((i, j))
    ban = [(z.Outline(), z.GetDoNotAllowTracks(), z.GetDoNotAllowVias(), z) for z in [z for f in b.GetFootprints() for z in f.Zones()] + [z for z in b.Zones() if z.GetIsRuleArea()]]
    for o, nt, nv, z in ban:
        for i in range(nx):
            for j in range(ny):
                if o.Collide(p.VECTOR2I(mm(x0 + i*g), mm(y0 + j*g)), mm(vd/2)):
                    if nv: vbad.add((i, j))
                    if nt: [bad[k].add((i, j)) for k, l in enumerate(L) if z.IsOnLayer(l)]
    def via_ok(i, j): return (i, j) not in vbad and y0 + j*g > 90.1 + .5 and y0 + j*g < 109.9 - .5 and all(math.hypot(x0+i*g-a, y0+j*g-c) > .46 for a, c in same)
    cell = lambda P: (round((P[0]-x0)/g), round((P[1]-y0)/g), L.index(P[2])); S, T = cell(A), cell(B); pq, D, prev = [(0, 0, S)], {S: 0}, {}
    while pq:
        _, d, n = heapq.heappop(pq)
        if n == T: break
        if d > D[n]: continue
        i, j, k = n; nb = [((i+a, j+c, k), math.hypot(a, c)) for a in (-1, 0, 1) for c in (-1, 0, 1) if a or c]
        if via_ok(i, j): nb.append(((i, j, 1-k), 15))
        for m, c in nb:
            if not (0 <= m[0] < nx and 0 <= m[1] < ny) or (m[:2] in bad[m[2]] and m != T) or (.35 > abs(y0 + m[1]*g - 90.1) or .35 > abs(y0 + m[1]*g - 109.9)): continue
            if d + c < D.get(m, 1e9): D[m] = d + c; prev[m] = n; heapq.heappush(pq, (d + c + math.hypot(m[0]-T[0], m[1]-T[1]), d + c, m))
    if T not in prev: print('NO PATH', net); return
    path = [T]
    while path[-1] != S: path.append(prev[path[-1]])
    pt = lambda n: p.VECTOR2I(mm(x0 + n[0]*g), mm(y0 + n[1]*g)); N = b.FindNet(net); i = 0
    while i < len(path) - 1:
        a = path[i]; c = path[i+1]
        if a[2] != c[2]: v = p.PCB_VIA(b); v.SetPosition(pt(a)); v.SetWidth(mm(vd)); v.SetDrill(mm(.2)); v.SetNet(N); b.Add(v); i += 1; continue
        d = (c[0]-a[0], c[1]-a[1]); j = i + 1
        while j < len(path) - 1 and path[j+1][2] == a[2] and (path[j+1][0]-path[j][0], path[j+1][1]-path[j][1]) == d: j += 1
        t = p.PCB_TRACK(b); t.SetStart(pt(a)); t.SetEnd(pt(path[j])); t.SetWidth(mm(w)); t.SetLayer(L[a[2]]); t.SetNet(N); b.Add(t); i = j
    for P, n in ((A, S), (B, T)):
        t = p.PCB_TRACK(b); t.SetStart(p.VECTOR2I(mm(P[0]), mm(P[1]))); t.SetEnd(pt(n)); t.SetWidth(mm(w)); t.SetLayer(P[2]); t.SetNet(N)
        if t.GetLength(): b.Add(t)
    print('closed', net, len(path) * g, 'mm')
def pad(r, n): q = [q for q in b.FindFootprintByReference(r).Pads() if q.GetNumber() == n][0]; c = q.GetPosition(); return (c.x/1e6, c.y/1e6, p.B_Cu if q.IsOnLayer(p.B_Cu) else p.F_Cu)
for a in sys.argv[4:]:   # e.g. +1V8:U6.3:C13.1
    net, A, B = a.split(':'); close(net, pad(*A.split('.')), pad(*B.split('.')), .25 if net in ('VSYS', 'VBAT', 'VBUS') else .15, .135)
for l in (p.F_Cu, p.B_Cu):
    z = p.ZONE(b); z.SetLayer(l); z.SetNet(b.FindNet('GND')); o = z.Outline(); o.NewOutline()
    for x, y in ((101.8, 90.1), (189.4, 90.1), (189.4, 109.9), (101.8, 109.9)): o.Append(p.VECTOR2I(mm(x), mm(y)))
    z.SetLocalClearance(mm(.15)); z.SetMinThickness(mm(.15)); z.SetThermalReliefGap(mm(.18)); z.SetThermalReliefSpokeWidth(mm(.18)); z.SetIslandRemovalMode(p.ISLAND_REMOVAL_MODE_ALWAYS); b.Add(z)
p.ZONE_FILLER(b).Fill(b.Zones()); p.SaveBoard(sys.argv[3], b)
t = b.GetTracks(); print('tracks', sum(x.GetClass() != 'PCB_VIA' for x in t), 'vias', sum(x.GetClass() == 'PCB_VIA' for x in t))
