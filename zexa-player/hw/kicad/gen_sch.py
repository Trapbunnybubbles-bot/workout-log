"""Generate the Zexa schematic (KiCad 10). Usage: python3 gen_sch.py KICAD_SYMBOL_DIR
Overwrites zexa.kicad_sch, zexa.kicad_sym and the library tables beside this file:
after you edit the schematic in KiCad, stop using this script."""
import re, sys, math, uuid, copy, os
K = sys.argv[1].rstrip('/') + '/'; HERE = os.path.dirname(os.path.abspath(__file__)) + '/'
Q = lambda s: '"' + str(s).replace('\\', '\\\\').replace('"', '\\"') + '"'
uid = lambda k: str(uuid.uuid5(uuid.NAMESPACE_URL, 'zexa/' + k))
ROOT = uid('root')

def parse(s):
    st = [[]]
    for x in re.findall(r'"(?:\\.|[^"\\])*"|[()]|[^\s()]+', s):
        if x == '(': st.append([])
        elif x == ')': a = st.pop(); st[-1].append(a)
        else: st[-1].append(x)
    return st[0][0]
def ser(t, d=0):
    if not isinstance(t, list): return t
    flat = '(' + ' '.join(ser(e) for e in t) + ')'
    if len(flat) < 110 or d > 12: return flat
    h = [e for e in t if not isinstance(e, list)]; b = [e for e in t if isinstance(e, list)]
    return '(' + ' '.join(h) + ''.join('\n' + '\t' * (d + 1) + ser(e, d + 1) for e in b) + '\n' + '\t' * d + ')'
libs = {}
def raw(lib, n):
    if lib not in libs:
        libs[lib] = {e[1][1:-1]: e for e in parse(open(K + lib + '.kicad_sym').read()) if isinstance(e, list) and e[0] == 'symbol'}
    s = copy.deepcopy(libs[lib][n]); ex = [e for e in s if e[0] == 'extends']
    if ex:
        b = raw(lib, ex[0][1][1:-1]); old = b[1][1:-1]
        mine = {e[1]: e for e in s if e[0] == 'property'}
        b = [mine.get(e[1], e) if isinstance(e, list) and e[0] == 'property' else e for e in b]
        rename(b, old, n); return b
    return s
def rename(s, old, new):
    s[1] = Q(new)
    for e in s:
        if isinstance(e, list) and e[0] == 'symbol': e[1] = Q(new + e[1][1:-1][len(old):])

# ---- project library: three power rails and the DAC ----
own = {}
for n in ('VSYS', 'VBAT', '+3V3A', '+3V3SD'):
    s = raw('power', '+3V3')
    rename(s, '+3V3', n)
    for e in s:
        if e[0] == 'property' and e[1] == '"Value"': e[2] = Q(n)
        if e[0] == 'property' and e[1] == '"Description"': e[2] = Q('Power rail ' + n)
    own[n] = s
def dac():
    L = [('IOVDD', 2, 'power_in'), ('DVDD', 3, 'power_in'), None, ('DIN', 5, 'input'), ('WCLK', 6, 'bidirectional'), ('BCLK', 7, 'bidirectional'), ('MCLK', 8, 'input'), None,
         ('SDA', 9, 'bidirectional'), ('SCL', 10, 'input'), ('~{RESET}', 31, 'input'), ('GPIO1', 32, 'bidirectional'), None, ('VOL/MICDET', 11, 'input'), ('MICBIAS', 12, 'power_out'), ('AIN1', 13, 'input'), ('AIN2', 14, 'input')]
    R = [('AVDD', 17, 'power_in'), ('HPVDD', 28, 'power_in'), ('SPKVDD', 21, 'power_in'), ('SPKVDD', 24, 'power_in'), None, ('HPL', 27, 'output'), ('HPR', 30, 'output'), None, ('SPKP', 22, 'output'), ('SPKP', 26, 'passive'), ('SPKM', 19, 'output'), ('SPKM', 23, 'passive'), None, ('NC', 4, 'no_connect'), ('NC', 15, 'no_connect')]
    B = [('IOVSS', 1), ('AVSS', 16), ('DVSS', 18), ('SPKVSS', 20), ('SPKVSS', 25), ('HPVSS', 29), ('EP', 33)]
    pin = lambda n, k, t, x, y, a: f'(pin {t} line (at {x:g} {y:g} {a}) (length 5.08) (name "{n}" (effects (font (size 1.27 1.27)))) (number "{k}" (effects (font (size 1.27 1.27)))))'
    o = []
    for lst, x, a in ((L, -20.32, 0), (R, 20.32, 180)):
        for i, p in enumerate(lst):
            if p: o.append(pin(p[0], p[1], p[2], x, 20.32 - 2.54 * i, a))
    for i, (n, k) in enumerate(B): o.append(pin(n, k, 'power_in' if n != 'EP' else 'passive', -7.62 + 2.54 * i, -35.56, 90))
    pr = lambda k, v, y, h='': f'(property "{k}" "{v}" (at 0 {y} 0) {h} (effects (font (size 1.27 1.27))))'
    return parse(f'''(symbol "TLV320DAC3100IRHB" (exclude_from_sim no) (in_bom yes) (on_board yes) {pr("Reference","U",27.94)} {pr("Value","TLV320DAC3100IRHB",25.4)}
      {pr("Footprint","Package_DFN_QFN:Texas_RHB0032E_VQFN-32-1EP_5x5mm_P0.5mm_EP3.45x3.45mm_ThermalVias",0,"(hide yes)")} {pr("Datasheet","https://www.ti.com/lit/ds/symlink/tlv320dac3100.pdf",0,"(hide yes)")} {pr("Description","Stereo audio DAC with headphone amplifier, VQFN-32",0,"(hide yes)")}
      (symbol "TLV320DAC3100IRHB_0_1" (rectangle (start -15.24 22.86) (end 15.24 -30.48) (stroke (width 0.254) (type default)) (fill (type background))))
      (symbol "TLV320DAC3100IRHB_1_1" {' '.join(o)}))''')
own['TLV320DAC3100IRHB'] = dac()
def chip(name, fp, ds, desc, W, L, R, T, B):
    """Rectangular symbol. L/R: (pin name, number, type) top to bottom, None = gap. T/B: power pins, left to right."""
    h = max(len(L), len(R)) * 2.54; top = math.ceil(h / 2 / 2.54) * 2.54
    pin = lambda n, k, t, x, y, a: f'(pin {t} line (at {x:g} {y:g} {a}) (length 5.08) (name "{n}" (effects (font (size 1.27 1.27)))) (number "{k}" (effects (font (size 1.27 1.27)))))'
    o = [pin(*q, x, top - 2.54 * (i + 1), a) for lst, x, a in ((L, -W - 5.08, 0), (R, W + 5.08, 180)) for i, q in enumerate(lst) if q]
    yb = top - 2.54 * (max(len(L), len(R)) + 1) - 5.08
    for lst, y, a in ((T, top + 2.54 + 5.08, 270), (B, yb - 5.08, 90)):
        x0 = -round((len(lst) - 1) / 2) * 2.54; o += [pin(*q, x0 + 2.54 * i, y, a) for i, q in enumerate(lst)]
    pr = lambda k, v, hid=1: f'(property "{k}" "{v}" (at 0 0 0) {"(hide yes)" if hid else ""} (effects (font (size 1.27 1.27))))'
    return parse(f'''(symbol "{name}" (exclude_from_sim no) (in_bom yes) (on_board yes) {pr("Reference","U",0)} {pr("Value",name,0)} {pr("Footprint",fp)} {pr("Datasheet",ds)} {pr("Description",desc)}
      (symbol "{name}_0_1" (rectangle (start {-W:g} {top + 2.54:g}) (end {W:g} {yb:g}) (stroke (width 0.254) (type default)) (fill (type background))))
      (symbol "{name}_1_1" {' '.join(o)}))''')
bi, inp, pas, pwr = 'bidirectional', 'input', 'passive', 'power_in'
own['ESP32-MINI-1'] = chip('ESP32-MINI-1', 'Zexa:ESP32-MINI-1', 'https://www.espressif.com/sites/default/files/documentation/esp32-mini-1_datasheet_en.pdf', 'Wi-Fi, Bluetooth Classic and LE module, 4 MB flash', 12.7,
    [('EN', 8, inp), None, ('IO0', 21, bi), ('IO32', 11, bi), ('IO13', 18, bi), ('IO4', 22, bi), ('IO18', 30, bi), None, ('I34', 9, inp), ('I35', 10, inp), ('I39', 7, inp), None, ('IO21', 34, bi), ('IO22', 33, bi), None, ('I36', 4, inp), ('I37', 5, inp), ('I38', 6, inp)],
    [('TXD0', 36, bi), ('RXD0', 35, bi), None, ('IO14', 16, bi), ('IO15', 19, bi), ('IO2', 20, bi), None, ('IO19', 32, bi), ('IO23', 31, bi), None, ('IO26', 14, bi), ('IO25', 13, bi), ('IO27', 15, bi), ('IO33', 12, bi), None, ('IO12', 17, bi), ('IO5', 29, bi), ('IO9', 25, bi), ('IO10', 26, bi)],
    [('3V3', 3, pwr)], [('GND', 1, pwr)] + [('NC', k, 'no_connect') for k in (23, 24, 28, 37)])
# the other ground pads share the GND pin position, like the KiCad library modules
for u in own['ESP32-MINI-1']:
    if u[0] == 'symbol' and u[1].endswith('_1_1"'):
        g = [q for q in u if q[0] == 'pin' and ['number', '"1"'] == [e for e in q if e[0] == 'number'][0][:2]][0]
        for k in [2, 27, *range(38, 56)]:
            c = copy.deepcopy(g); c[1] = 'passive'; c.append(['hide', 'yes'])
            for e in c:
                if e[0] == 'number': e[1] = Q(k)
            u.append(c)
own['USB2244'] = chip('USB2244', 'Package_DFN_QFN:QFN-36-1EP_6x6mm_P0.5mm_EP4.1x4.1mm_ThermalVias', 'https://ww1.microchip.com/downloads/en/DeviceDoc/00001979A.pdf', 'USB 2.0 high-speed SD card reader', 12.7,
    [('USB+', 2, bi), ('USB-', 3, bi), None, ('~{RESET}', 18, inp), None, ('XTAL1', 33, inp), ('XTAL2', 32, 'output'), None, ('RBIAS', 35, pas), ('TEST', 28, inp), None, ('VDD18', 13, 'power_out'), ('VDD18PLL', 34, 'power_out'), None, ('LED', 1, bi), ('RXD', 27, inp), ('TXD', 31, 'output')],
    [('SD_CLK', 9, 'output'), ('SD_CMD', 11, bi), ('SD_D0', 5, bi), ('SD_D1', 4, bi), ('SD_D2', 25, bi), ('SD_D3', 23, bi), ('SD_D4', 20, bi), ('SD_D5', 10, bi), ('SD_D6', 8, bi), ('SD_D7', 7, bi), ('SD_nCD', 26, inp), ('SD_WP', 30, inp), ('CRD_PWR', 21, pas)],
    [('VDD33', 6, pwr), ('VDD33', 14, pwr), ('VDD33', 22, pwr), ('VDDA33', 36, pwr)], [('VSS', 37, pwr)] + [('NC', k, 'no_connect') for k in (12, 15, 16, 17, 19, 24, 29)])

# ---- drawing helpers ----
used, body, seg, pts, refs, pw = {}, [], [], {}, {}, [0]
def get(lib, n):
    k = lib + ':' + n
    if k not in used:
        s = copy.deepcopy(own[n]) if lib == 'Zexa' else raw(lib, n); s[1] = Q(k); used[k] = s
    return used[k]
def pins(s):
    for u in s:
        if isinstance(u, list) and u[0] == 'symbol':
            for p in u:
                if p[0] == 'pin':
                    g = lambda k: [e for e in p if isinstance(e, list) and e[0] == k][0]
                    a = g('at'); yield g('number')[1][1:-1], float(a[1]), float(a[2]), int(float(a[3]))
def tr(px, py, r):
    c, s = [(1, 0), (0, 1), (-1, 0), (0, -1)][r // 90]; return px * c - py * s, -(px * s + py * c)
def prop(k, v, x, y, just='', hide=False, size=1.27, rot=0):
    return f'(property {Q(k)} {Q(v)} (at {x:g} {y:g} {rot}) {"(hide yes)" if hide else ""} (effects (font (size {size} {size})) {f"(justify {just})" if just else ""}))'
def sym(lib, n, ref, val, x, y, rot=0, fp='', extra=None, rp=None, vp=None, power=False):
    s = get(lib, n); u = uid(ref)
    horiz = rot in (90, 270)
    rp = rp or ((x, y - 2.8, '') if horiz else (x + 2.2, y - 1.27, 'left')); vp = vp or ((x, y + 2.8, '') if horiz else (x + 2.2, y + 1.27, 'left'))
    pr = {}
    for e in s:
        if isinstance(e, list) and e[0] == 'property': pr[e[1][1:-1]] = e[2][1:-1]
    txt = lambda p: (p[0], p[1], p[2])
    fl = 90 if horiz else 0
    o = f'(symbol (lib_id {Q(lib + ":" + n)}) (at {x:g} {y:g} {rot}) (unit 1) (exclude_from_sim no) (in_bom {"no" if power or ref.startswith("TP") else "yes"}) (on_board yes) (dnp no) (uuid {Q(u)})\n'
    o += prop('Reference', ref, *rp, hide=power, rot=fl) + prop('Value', val, *vp, rot=fl if not power else 0) if not power else prop('Reference', ref, x, y, hide=True) + prop('Value', val, *vp)
    o += prop('Footprint', fp, x, y, hide=True) + prop('Datasheet', pr.get('Datasheet', ''), x, y, hide=True) + prop('Description', pr.get('Description', ''), x, y, hide=True)
    for k, v in (extra or {}).items(): o += prop(k, v, x, y, hide=True)
    for num, *_ in pins(s): o += f'(pin {Q(num)} (uuid {Q(uid(ref + "." + num))}))'
    o += f'(instances (project "zexa" (path "/{ROOT}" (reference {Q(ref)}) (unit 1)))))'
    body.append(o)
    return {num: (*[round(a + b, 3) for a, b in zip((x, y), tr(px, py, rot))], (a + rot) % 360) for num, px, py, a in pins(s)}
def wire(*p):
    for (a, b), (c, d) in zip(p, p[1:]):
        if (a, b) != (c, d): body.append(f'(wire (pts (xy {a:g} {b:g}) (xy {c:g} {d:g})) (stroke (width 0) (type default)) (uuid {Q(uid(f"w{a}{b}{c}{d}"))}))')
def junction(x, y): body.append(f'(junction (at {x:g} {y:g}) (diameter 0) (color 0 0 0 0) (uuid {Q(uid(f"j{x}{y}"))}))')
def nc(p): body.append(f'(no_connect (at {p[0]:g} {p[1]:g}) (uuid {Q(uid(f"n{p[0]}{p[1]}"))}))')
RAIL = {'GND': ('power', 'GND'), '+3V3': ('power', '+3V3'), '+1V8': ('power', '+1V8'), 'VBUS': ('power', 'VBUS'), 'VSYS': ('Zexa', 'VSYS'), 'VBAT': ('Zexa', 'VBAT'), '+3V3A': ('Zexa', '+3V3A'), '+3V3SD': ('Zexa', '+3V3SD')}
def rail(net, x, y):
    pw[0] += 1; lib, n = RAIL[net]
    sym(lib, n, f'#PWR{pw[0]:03d}', net, x, y, vp=(x, y + 4.4 if net == 'GND' else y - 4.2, ''), power=True)
def flag(x, y):
    pw[0] += 1; sym('power', 'PWR_FLAG', f'#FLG{pw[0]:03d}', 'PWR_FLAG', x, y, vp=(x, y - 4.6, ''), power=True)
def label(net, x, y, a):   # a: 0 text runs right, 180 left, 90 up, 270 down
    body.append(f'(label {Q(net)} (at {x:g} {y:g} {a}) (effects (font (size 1.27 1.27)) (justify {"right" if a in (180, 270) else "left"} bottom)) (uuid {Q(uid(f"l{net}{x}{y}"))}))')
def hook(p, net, ln=2.54):
    x, y, a = p; dx, dy = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}[a]
    if net is None: return nc(p)
    e = (round(x + dx * ln, 3), round(y + dy * ln, 3)); wire((x, y), e)
    if net in RAIL: rail(net, *e)
    else: label(net, *e, {0: 180, 180: 0, 90: 270, 270: 90}[a])
def part(lib, n, ref, val, x, y, nets, rot=0, fp='', ln=2.54, **k):
    P = sym(lib, n, ref, val, x, y, rot, fp, **k)
    for num, net in nets.items():
        if net != '-': hook(P[num], net, ln)
    return P
R4, C4, C6 = 'Resistor_SMD:R_0402_1005Metric', 'Capacitor_SMD:C_0402_1005Metric', 'Capacitor_SMD:C_0603_1608Metric'
def R(ref, v, x, y, a, b, rot=0, **k): return part('Device', 'R', ref, v, x, y, {'1': a, '2': b}, rot, R4, **k)
def C(ref, v, x, y, a, b='GND', big=False): return part('Device', 'C', ref, v, x, y, {'1': a, '2': b}, 0, C6 if big else C4, rp=(x + 2.8, y - 1.5, 'left'), vp=(x + 2.8, y + 1.5, 'left'))
def block(t, x0, y0, x1, y1, note=''):
    body.append(f'(rectangle (start {x0} {y0}) (end {x1} {y1}) (stroke (width 0.2) (type dash) (color 120 130 150 1)) (fill (type none)) (uuid {Q(uid("b" + t))}))')
    body.append(f'(text {Q(t)} (exclude_from_sim no) (at {x0 + 2} {y0 + 4.2} 0) (effects (font (size 2.2 2.2) (bold yes)) (justify left)) (uuid {Q(uid("t" + t))}))')
    if note: body.append(f'(text {Q(note)} (exclude_from_sim no) (at {x0 + 2} {y1 - 2} 0) (effects (font (size 1.27 1.27) (italic yes)) (justify left bottom)) (uuid {Q(uid("n" + t))}))')
IC = lambda x, y, dx, top, bot=None: dict(rp=(x - dx, y - top, 'left'), vp=(x - dx, y - top + 2.2, 'left'))

exec(open(HERE + 'circuit.py').read())

ls = '(lib_symbols ' + '\n'.join(ser(s, 2) for s in used.values()) + ')'
open(HERE + 'zexa.kicad_sch', 'w').write(f'''(kicad_sch (version 20250114) (generator "gen_sch") (generator_version "9.0") (uuid "{ROOT}") (paper "A3")
(title_block (title "Zexa USB-stick MP3 player") (date "2027-01-02") (rev "B") (comment 1 "Headphone jack and Bluetooth audio") (comment 2 "Concept, not yet reviewed for production"))
{ls}
''' + '\n'.join(body) + '\n(sheet_instances (path "/" (page "1"))) (embedded_fonts no))\n')
open(HERE + 'zexa.kicad_sym', 'w').write('(kicad_symbol_lib (version 20241209) (generator "gen_sch") (generator_version "9.0")\n' + '\n'.join(ser(s, 1) for s in own.values()) + ')\n')
open(HERE + 'sym-lib-table', 'w').write('(sym_lib_table (version 7) (lib (name "Zexa")(type "KiCad")(uri "${KIPRJMOD}/zexa.kicad_sym")(options "")(descr "")))\n')
open(HERE + 'fp-lib-table', 'w').write('(fp_lib_table (version 7) (lib (name "Zexa")(type "KiCad")(uri "${KIPRJMOD}/zexa.pretty")(options "")(descr "")))\n')
