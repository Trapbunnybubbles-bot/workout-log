"""Simplified 3D models for the three parts without a KiCad library model. Footprint coordinates, Z=0 is the board surface."""
import cadquery as cq, os
H = os.path.dirname(os.path.abspath(__file__)) + '/zexa.3dshapes'; os.makedirs(H, exist_ok=True); C = cq.Color
def box(x0, x1, y0, y1, z0, z1): return cq.Workplane('XY').box(x1-x0, y1-y0, z1-z0, centered=False).translate((x0, y0, z0))
def save(n, *p):
    a = cq.Assembly(name=n)
    for i, (s, c) in enumerate(p): a.add(s, name=f'p{i}', color=C(*c))
    a.export(f'{H}/{n}.step')
save('ESP32-MINI-1', (box(-6.6, 6.6, -6.8, 12.2, 0, .8), (.03, .03, .035)), (box(-5.98, 5.98, -6.2, 6.05, .8, 2.4).edges('|Z').fillet(.5).faces('>Z').edges().fillet(.15), (.78, .78, .8)),
     *[(box(x, x + .5, 7.2, 11.5, .8, .83), (.8, .6, .2)) for x in (-5.5, -3.5, -1.5, .5, 2.5, 4.5)])
yb = lambda d, y0, y1: cq.Workplane('XZ').center(0, 2.5).circle(d/2).extrude(-(y1-y0)).translate((0, y0, 0))
save('SJ-3523-SMT', (box(-3, 3, -8.55, 6, 0, 5).edges('|Y').fillet(.3).union(yb(5, 5.9, 8.55)).cut(yb(3.6, -6, 9)), (.05, .05, .055)))
sh = box(-6, 6, -15.05, 3.75, -1.30, 3.20).edges('|Y').fillet(.5).cut(box(-5.7, 5.7, -16, 2.75, -1.0, 2.9)).cut(box(-7, 7, -2.5, 5, -2, 0))
for s in (-1, 1): sh = sh.cut(box(s*2.9-1.1, s*2.9+1.1, -9.85, -7.35, -3, 5))
sh = sh.cut(box(-7, 7, 0, 0.01, 50, 51))
tails = None
for x in (-3.5, -1, 1, 3.5):
    t = box(x - .35, x + .35, 4.35, 4.7, -2.7, .6).union(box(x - .35, x + .35, 3.6, 4.7, .4, .65)); tails = t if tails is None else tails.union(t)
save('UP2-AH-TH', (tails, (.8, .8, .8)), (sh, (.8, .8, .82)), (box(-5.6, 5.6, -14.6, 2.7, -.97, .88).cut(box(-7, 7, -2.5, 5, -2, .01)), (.92, .92, .9)), *[(box(x-.5, x+.5, -13.5, -6, .88, .98), (.85, .65, .2)) for x in (-3.5, -1, 1, 3.5)])
save('USB2244', (box(-3, 3, -3, 3, .02, .85).cut(cq.Workplane('XY').center(-2.2, 2.2).circle(.25).extrude(.05).translate((0, 0, .82))), (.06, .06, .065)))
