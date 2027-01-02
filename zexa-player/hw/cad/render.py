"""Photoreal renders of the exported STL parts. Needs: pip install bpy pillow
Usage: python3 render.py hero|exploded|front OUT.png [samples] [width]"""
import sys, math, os, bpy
from mathutils import Vector
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, "out")
view, png = sys.argv[1], os.path.abspath(sys.argv[2])
samples = int(sys.argv[3]) if len(sys.argv) > 3 else 64
width = int(sys.argv[4]) if len(sys.argv) > 4 else 960
S = 0.1  # 1 Blender unit = 10 mm

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"; sc.cycles.samples = samples; sc.cycles.use_denoising = True
sc.render.resolution_x = width; sc.render.resolution_y = int(width * (0.75 if view == "exploded" else 0.5625))
sc.view_settings.view_transform = "AgX"; sc.view_settings.look = "AgX - Medium High Contrast"
sc.render.filepath = png

def mat(name, col, metal=0.0, rough=0.4, coat=0.0, emit=None):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"].inputs
    b["Base Color"].default_value = (*col, 1); b["Metallic"].default_value = metal
    b["Roughness"].default_value = rough; b["Coat Weight"].default_value = coat
    if emit: b["Emission Color"].default_value = (*emit, 1); b["Emission Strength"].default_value = 1
    return m
RED = (0.9, 0.06, 0.025)
M = {"shell_top": mat("shell", (0.030, 0.034, 0.042), .55, .36, .15),
     "shell_bottom": mat("shell2", (0.022, 0.025, 0.031), .55, .40, .1),
     "usb_cap": mat("cap", (0.030, 0.034, 0.042), .55, .36, .15),
     "window": mat("glass", (0.003, 0.003, 0.004), 0, .04, 1),
     "ring": mat("ring", (0.11, 0.12, 0.14), .9, .27), "center_button": mat("btn", RED, .1, .32, .4),
     "logo": mat("logo", RED, 0, .4, .3, (0.25, 0.015, 0.005)),
     "pcb": mat("pcb", (0.008, 0.045, 0.028), 0, .35, .5), "usb_plug": mat("plug", (0.72, 0.73, 0.75), 1, .2),
     "jack": mat("jack", (0.02, 0.02, 0.02), 0, .4), "sd_card": mat("sd", (0.02, 0.02, 0.025), 0, .45),
     "usb_tongue": mat("tongue", (0.9, 0.9, 0.88), 0, .4), "usb_contacts": mat("gold", (0.9, 0.6, 0.2), 1, .25),
     "oled": mat("oledpcb", (0.01, 0.02, 0.06), 0, .3), "sd_socket": mat("sock", (0.6, 0.61, 0.62), 1, .3),
     "switches": mat("sw", (0.55, 0.55, 0.56), .9, .35), "screws": mat("screw", (0.5, 0.5, 0.52), 1, .25),
     "battery": mat("batt", (0.55, 0.57, 0.6), .8, .35), "esp32": mat("esp", (0.62, 0.63, 0.64), 1, .3)}
EXPLODE = {"logo": 46, "window": 42, "ring": 42, "center_button": 50, "shell_top": 30, "jack": 0, "esp32": -9,
           "usb_plug": 0, "pcb": 0, "sd_card": -5, "battery": 9, "shell_bottom": -30, "screws": -42,
           "oled": 19, "switches": 9, "sd_socket": -5}
objs = {}
for n, m in M.items():
    p = os.path.join(OUT, n + ".stl")
    if not os.path.exists(p): print("MISSING", n); continue
    bpy.ops.wm.stl_import(filepath=p, global_scale=S); o = bpy.context.object
    o.data.materials.clear(); o.data.materials.append(m); objs[n] = o
    bpy.ops.object.shade_auto_smooth(angle=math.radians(28))
    if view == "exploded": o.location.z = EXPLODE.get(n, 0) * S
    if n == "usb_cap": o.location.x = -(26 if view != "exploded" else 24) * S
def box(o):
    v = [o.matrix_world @ Vector(c) for c in o.bound_box]
    return [min(a[i] for a in v) for i in range(3)], [max(a[i] for a in v) for i in range(3)]
bpy.context.view_layer.update()

# OLED picture
W, H = 1280, 320
im = Image.new("RGB", (W, H)); d = ImageDraw.Draw(im); F = os.path.join(HERE, "MPLUSRounded1c-Black.ttf")
c = (205, 235, 255)
d.polygon([(40, 60), (40, 190), (145, 125)], fill=c)
d.text((190, 30), "TRACK 07", font=ImageFont.truetype(F, 118), fill=c)
d.text((935, 58), "2:41", font=ImageFont.truetype(F, 92), fill=c)
d.rounded_rectangle((40, 245, 1240, 275), 15, outline=c, width=5); d.rounded_rectangle((40, 245, 760, 275), 15, fill=c)
tex = os.path.join(bpy.app.tempdir, "oled.png"); im.save(tex)
(a, b) = box(objs["window"]); cx, cy = (a[0]+b[0])/2, (a[1]+b[1])/2
w = min((b[0]-a[0])*.84, (b[1]-a[1])*.74*4); 
bpy.ops.mesh.primitive_plane_add(size=1, location=(cx, cy, b[2]+.002)); o = bpy.context.object; o.scale = (w, w/4, 1)
m = bpy.data.materials.new("oled"); m.use_nodes = True; t = m.node_tree; t.nodes.clear()
i = t.nodes.new("ShaderNodeTexImage"); i.image = bpy.data.images.load(tex)
e = t.nodes.new("ShaderNodeEmission"); e.inputs[1].default_value = 2.2
tr = t.nodes.new("ShaderNodeBsdfTransparent"); mx = t.nodes.new("ShaderNodeMixShader"); u = t.nodes.new("ShaderNodeOutputMaterial")
t.links.new(i.outputs[0], e.inputs[0]); t.links.new(i.outputs[0], mx.inputs[0]); t.links.new(tr.outputs[0], mx.inputs[1])
t.links.new(e.outputs[0], mx.inputs[2]); t.links.new(mx.outputs[0], u.inputs[0]); o.data.materials.append(m)

bb = [box(o) for o in objs.values()]
lo = Vector([min(x[0][k] for x in bb) for k in range(3)]); hi = Vector([max(x[1][k] for x in bb) for k in range(3)]); mid = (lo+hi)/2
bpy.ops.mesh.primitive_plane_add(size=400, location=(mid.x, mid.y, lo.z - (1.2 if view == "exploded" else .002)))
bpy.context.object.data.materials.append(mat("floor", (0.60, 0.61, 0.63), 0, .38))
wd = bpy.data.worlds.new("w"); sc.world = wd; wd.use_nodes = True
wd.node_tree.nodes["Background"].inputs[0].default_value = (.75, .8, .9, 1); wd.node_tree.nodes["Background"].inputs[1].default_value = .35
def area(off, size, sy, power):
    l = bpy.data.lights.new("a", "AREA"); l.shape = "RECTANGLE"; l.size = size; l.size_y = sy; l.energy = power
    o = bpy.data.objects.new("a", l); sc.collection.objects.link(o); o.location = mid + Vector(off)
    o.rotation_euler = (-Vector(off)).to_track_quat("-Z", "Y").to_euler()
area((-3, 11, 2.6), 16, 2, 700); area((3, -1, 11), 7, 4, 650); area((10, -5, 6), 4, 4, 300); area((-10, -6, 5), 2, 8, 260)
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
cam.lens = 70
dirn, fill = {"hero": ((.28, -1, .95), .88), "front": ((0, -.02, 1), .88), "exploded": ((.55, -1, .42), .86)}[view]
co.rotation_euler = (-Vector(dirn)).to_track_quat("-Z", "Y").to_euler(); co.location = mid + Vector(dirn)
bpy.context.view_layer.update()
pts = [q for (p, r) in bb for x in (p[0], r[0]) for y in (p[1], r[1]) for z in (p[2], r[2]) for q in (x, y, z)]
loc, _ = co.camera_fit_coords(bpy.context.evaluated_depsgraph_get(), pts); co.location = loc
co.location = mid + (Vector(loc) - mid) / fill
bpy.ops.render.render(write_still=True)
