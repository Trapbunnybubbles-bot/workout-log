# Zexa circuit, run by gen_sch.py. Nets are written as pin: net.
g = 2.54
# ---------------- 1 USB ----------------
block('USB plug and ESD', 12, 14, 118, 82, 'USB1061 is OBSOLETE: pick a current mid-mount plug before ordering.')
part('Connector', 'USB_A', 'J1', 'USB-A plug', 30.48, 45.72, {'1': 'VBUS', '2': 'USB_CON_N', '3': 'USB_CON_P', '4': 'GND', 'SH': '-'}, fp='Zexa:USB_A_Plug_GCT_USB1061_MidMount', extra={'MPN': 'USB1061-GF-L-A'}, rp=(25.4, 34.5, 'left'), vp=(25.4, 36.8, 'left'))
wire((27.94, 55.88), (27.94, 58.42), (30.48, 58.42)); junction(30.48, 58.42)
part('Power_Protection', 'USBLC6-2SC6', 'U1', 'USBLC6-2SC6', 78.74, 43.18, {'1': 'USB_CON_N', '3': 'USB_CON_P', '6': 'USB_ESD_N', '4': 'USB_ESD_P', '5': 'VBUS', '2': 'GND'}, fp='Package_TO_SOT_SMD:SOT-23-6', rp=(83.8, 50.8, 'left'), vp=(83.8, 53.2, 'left'))
R('R1', '22', 60.96, 66.04, 'USB_ESD_P', 'USB_DP', 90); R('R2', '22', 93.98, 66.04, 'USB_ESD_N', 'USB_DM', 90)
# ---------------- 2 charger and power path ----------------
block('Battery charger and power path', 122, 14, 268, 82, 'Charge 1000/10k = 100 mA. Q1 connects the battery when USB is absent; D3 carries the load while Q1 turns on. Use a protected cell.')
C('C1', '4.7u', 130.81, 40.64, 'VBUS', big=True)
part('Battery_Management', 'MCP73831-2-OT', 'U2', 'MCP73831T-2ACI/OT', 160.02, 40.64, {'4': 'VBUS', '2': 'GND', '3': 'VBAT', '1': 'CHG_STAT', '5': '-'}, fp='Package_TO_SOT_SMD:SOT-23-5', extra={'MPN': 'MCP73831T-2ACI/OT'}, rp=(139, 30, 'left'), vp=(139, 32.2, 'left'))
R('R3', '10k', 143.51, 60.96, '-', 'GND'); wire((149.86, 43.18), (143.51, 43.18), (143.51, 57.15))
C('C2', '4.7u', 185.42, 40.64, 'VBAT', big=True)
j2 = sym('Connector_Generic', 'Conn_01x02', 'J2', 'LiPo 1S', 203.2, 38.1, 0, 'Zexa:WirePads_1x02', rp=(201, 44.5, 'left'), vp=(201, 46.7, 'left'))
wire(j2['1'][:2], (194.31, 38.1)); rail('VBAT', 194.31, 38.1); wire(j2['2'][:2], (194.31, 40.64), (194.31, 43.18)); rail('GND', 194.31, 43.18)
part('Device', 'LED', 'D1', 'RED', 175.26, 66.04, {'1': 'CHG_STAT', '2': '-'}, fp='LED_SMD:LED_0603_1608Metric', rp=(175.26, 62.2, ''), vp=(175.26, 69.4, ''))
R('R4', '1k', 190.5, 66.04, '-', 'VBUS', 90); wire((179.07, 66.04), (186.69, 66.04))
part('Device', 'D_Schottky', 'D2', 'B5819W', 226.06, 33.02, {'2': 'VBUS', '1': 'VSYS'}, rot=180, fp='Diode_SMD:D_SOD-123', rp=(226.06, 29.2, ''), vp=(226.06, 36.4, ''))
part('Transistor_FET', 'AO3401A', 'Q1', 'AO3401A', 226.06, 54.61, {'1': 'VBUS', '2': 'VSYS', '3': '-'}, rot=180, fp='Package_TO_SOT_SMD:SOT-23', rp=(212, 53, 'left'), vp=(212, 55.3, 'left'))
wire((223.52, 59.69), (223.52, 62.23), (217.17, 62.23)); rail('VBAT', 217.17, 62.23)
R('R5', '10k', 248.92, 60.96, 'VBUS', 'GND')
part('Device', 'D_Schottky', 'D3', 'B5819W', 226.06, 73.66, {'2': 'VBAT', '1': 'VSYS'}, rot=180, fp='Diode_SMD:D_SOD-123', rp=(215.5, 73.66, ''), vp=(239, 73.66, ''))
C('C3', '4.7u', 251.46, 35.56, 'VSYS', big=True)
# ---------------- 3 regulators ----------------
block('Regulators', 272, 14, 408, 82, '+3V3A: filtered supply for the audio output stage.')
def ldo(ref, v, x, y, vin, vout):
    P = sym('Regulator_Linear', v, ref, v, x, y, 0, 'Package_TO_SOT_SMD:SOT-23-5', {'MPN': v + 'TRG1'}, rp=(x + 2, y + 7.4, 'left'), vp=(x + 2, y + 9.6, 'left'))
    a, e = P['1'], P['3']; bx = a[0] - 2.54
    wire(a[:2], (bx, a[1])); wire(e[:2], (bx, e[1]), (bx, a[1])); wire((bx, a[1]), (bx, a[1] - 2.54)); junction(bx, a[1]); rail(vin, bx, a[1] - 2.54)
    hook(P['2'], 'GND'); hook(P['5'], vout); nc(P['4'])
ldo('U3', 'AP2112K-3.3', 292.1, 38.1, 'VSYS', '+3V3'); C('C4', '10u', 312.42, 40.64, '+3V3', big=True)
ldo('U4', 'AP2112K-1.8', 342.9, 38.1, '+3V3', '+1V8'); C('C5', '1u', 363.22, 40.64, '+1V8')
C('C6', '1u', 325.12, 40.64, '+3V3')
part('Device', 'FerriteBead', 'FB1', '600R@100MHz', 381, 35.56, {'1': '+3V3', '2': '+3V3A'}, rot=90, fp='Inductor_SMD:L_0603_1608Metric', rp=(381, 31.8, ''), vp=(381, 39, ''))
C('C7', '10u', 397.51, 40.64, '+3V3A', big=True)
for i, (n, x) in enumerate((('VBUS', 284.48), ('VSYS', 302.26), ('+3V3A', 320.04), ('GND', 337.82))):
    if n == 'GND': wire((x, 68.58), (x, 71.12)); flag(x, 68.58); rail(n, x, 71.12)
    else: wire((x, 66.04), (x + 7.62, 66.04)); rail(n, x, 66.04); flag(x + 7.62, 66.04)
# ---------------- 4 MCU ----------------
block('ESP32-S3 controller (radio off)', 12, 86, 158, 196, 'Flash over USB. To recover a bad image: hold PLAY and briefly short TP3 (EN) to TP4. IO3, IO45, IO46 straps stay at their defaults.')
mx, my = 76.2, 139.7
N = {'3': '+3V3', '45': 'ESP_EN', '4': 'BTN_PLAY', '5': 'VBAT_SENSE', '6': 'USB_DET', '15': 'I2S_BCLK', '16': 'I2S_WCLK', '17': 'I2S_DIN', '9': 'BTN_VOLDN', '10': 'BTN_PREV', '11': 'BTN_NEXT', '12': 'I2C_SDA', '13': 'I2C_SCL', '14': 'DAC_nRST',
     '23': 'USB_DM', '24': 'USB_DP', '28': 'SD_DET', '29': 'SD_D2', '31': 'SD_D3', '32': 'SD_CMD', '33': 'SD_CLK_R', '34': 'SD_D0', '35': 'SD_D1', '38': 'BTN_VOLUP', '39': 'UART_TX', '40': 'UART_RX'}
for k in ('7', '8', '36', '37', '18', '19', '20', '21', '22', '25', '26', '27', '30', '41', '44'): N[k] = None
N['1'] = 'GND'
part('RF_Module', 'ESP32-S3-MINI-1', 'U5', 'ESP32-S3-MINI-1-N8', mx, my, N, fp='Zexa:ESP32-S3-MINI-1_RadioOff', extra={'MPN': 'ESP32-S3-MINI-1-N8'}, rp=(mx + 4, my - 32.5, 'left'), vp=(mx + 4, my - 30.2, 'left'))
C('C8', '22u', 22.86, 104.14, '+3V3', big=True); C('C9', '100n', 36.83, 104.14, '+3V3')
R('R6', '10k', 22.86, 132.08, '+3V3', 'ESP_EN'); C('C10', '1u', 36.83, 134.62, 'ESP_EN'); R('R7', '10k', 22.86, 165.1, '+3V3', 'BTN_PLAY')
def divider(x, y, rt, vt, rb, vb, top, mid):
    R(rt, vt, x, y, top, '-'); R(rb, vb, x, y + 12.7, '-', 'GND')
    wire((x, y + 3.81), (x, y + 6.35)); wire((x, y + 6.35), (x, y + 8.89)); wire((x, y + 6.35), (x + 5.08, y + 6.35)); junction(x, y + 6.35); label(mid, x + 5.08, y + 6.35, 0)
divider(116.84, 104.14, 'R8', '470k', 'R9', '470k', 'VBAT', 'VBAT_SENSE'); C('C11', '100n', 146.05, 116.84, 'VBAT_SENSE')
divider(116.84, 146.05, 'R10', '100k', 'R11', '150k', 'VBUS', 'USB_DET')
R('R12', '4.7k', 133.35, 177.8, '+3V3', 'I2C_SDA'); R('R13', '4.7k', 147.32, 177.8, '+3V3', 'I2C_SCL')
# ---------------- 5 DAC ----------------
block('Audio DAC and headphone output', 162, 86, 318, 196, 'The DAC clocks its PLL from BCLK, so MCLK is unused. The speaker amplifier is powered but not connected.')
dx, dy = 205.74, 127
part('Zexa', 'TLV320DAC3100IRHB', 'U6', 'TLV320DAC3100IRHBR', dx, dy, {'2': '+3V3', '3': '-', '5': 'I2S_DIN', '6': 'I2S_WCLK', '7': 'I2S_BCLK', '8': '-', '9': 'I2C_SDA', '10': 'I2C_SCL', '31': 'DAC_nRST', '32': None, '11': None, '12': None, '13': None, '14': None,
      '17': '-', '28': '-', '21': '-', '24': '-', '27': 'HPL', '30': 'HPR', '22': None, '26': None, '19': None, '23': None, **{str(k): '-' for k in (4, 15, 1, 16, 18, 20, 25, 29, 33)}},
     fp='Package_DFN_QFN:Texas_RHB0032E_VQFN-32-1EP_5x5mm_P0.5mm_EP3.45x3.45mm_ThermalVias', extra={'MPN': 'TLV320DAC3100IRHBR'}, rp=(dx - 15.24, dy - 26.4, 'left'), vp=(dx - 15.24, dy - 24.2, 'left'))
LX, RX = dx - 20.32, dx + 20.32; Y = lambda i: round(dy - 20.32 + g * i, 3)
wire((LX, Y(1)), (LX - 10.16, Y(1)), (LX - 10.16, Y(0))); rail('+1V8', LX - 10.16, Y(0))
wire((LX, Y(6)), (LX - 15.24, Y(6)), (LX - 15.24, Y(7))); rail('GND', LX - 15.24, Y(7))
wire((RX, Y(0)), (RX + 2.54, Y(0))); wire((RX, Y(1)), (RX + 2.54, Y(1)), (RX + 2.54, Y(0))); wire((RX + 2.54, Y(0)), (RX + 2.54, Y(-1))); junction(RX + 2.54, Y(0)); rail('+3V3A', RX + 2.54, Y(-1))
wire((RX, Y(2)), (RX + 12.7, Y(2))); wire((RX, Y(3)), (RX + 12.7, Y(3)), (RX + 12.7, Y(2))); wire((RX + 12.7, Y(2)), (RX + 12.7, Y(1))); junction(RX + 12.7, Y(2)); rail('VSYS', RX + 12.7, Y(1))
by = dy + 35.56
xs = [round(dx - 7.62 + g * i, 3) for i in range(7)]
for a in xs: wire((a, by), (a, by + 2.54))
for a, b in zip(xs, xs[1:]): wire((a, by + 2.54), (b, by + 2.54))
for a in xs[1:-1]: junction(a, by + 2.54)
wire((xs[3], by + 2.54), (xs[3], by + 5.08)); rail('GND', xs[3], by + 5.08)
for i, (r, v, n, b) in enumerate((('C12', '100n', '+3V3', 0), ('C13', '100n', '+1V8', 0), ('C14', '100n', '+3V3A', 0), ('C15', '100n', '+3V3A', 0), ('C16', '10u', '+3V3A', 1), ('C17', '100n', 'VSYS', 0))): C(r, v, 236.22 + 13.97 * i, 180.34, n, big=b)
for i, (r, v, n, b) in enumerate((('C22', '100n', 'VSYS', 0), ('C23', '10u', '+3V3', 1), ('C24', '10u', '+1V8', 1))): C(r, v, (182.88, 196.85, 222.25)[i], 180.34, n, big=b)
R('R14', '100k', 172.72, 162.56, 'DAC_nRST', 'GND')
for r, rr, net, out, y in (('C18', 'R15', 'HPL', 'HP_L', 121.92), ('C19', 'R16', 'HPR', 'HP_R', 147.32)):
    part('Device', 'C_Polarized', r, '220u 6.3V', 265.43, y, {'1': net, '2': out}, rot=90, fp='Capacitor_Tantalum_SMD:CP_EIA-3528-21_Kemet-B', rp=(265.43, y - 4, ''), vp=(265.43, y + 4.2, ''))
    R(rr, '10k', 283.21, y + 5.08, out, 'GND')
part('Connector_Audio', 'AudioJack3', 'J3', 'SJ-3523-SMT', 306.07, 111.76, {}, rot=180, fp='Connector_Audio:Jack_3.5mm_CUI_SJ-3523-SMT_Horizontal', extra={'MPN': 'SJ-3523-SMT'}, rp=(302, 102, 'left'), vp=(298, 104.3, 'left'))
jp = {'S': 'GND', 'R': 'HP_R', 'T': 'HP_L'}
for k, (yy) in {'T': 109.22, 'R': 111.76, 'S': 114.3}.items():
    wire((300.99, yy), (295.91, yy)); (rail if k == 'S' else lambda n, x, y: label(n, x, y, 180))(jp[k], 295.91, yy)
# ---------------- 6 microSD ----------------
block('microSD card', 322, 86, 408, 196, '4-bit SD bus for fast USB copying.')
sx, sy = 373.38, 116.84
part('Connector', 'Micro_SD_Card_Det_Hirose_DM3AT', 'J4', 'DM3AT-SF-PEJM5', sx, sy, {'1': 'SD_D2', '2': 'SD_D3', '3': 'SD_CMD', '4': '-', '5': 'SD_CLK', '6': '-', '7': 'SD_D0', '8': 'SD_D1', '10': 'SD_DET', '9': '-', 'SH': 'GND'}, fp='Connector_Card:microSD_HC_Hirose_DM3AT-SF-PEJM5', extra={'MPN': 'DM3AT-SF-PEJM5'}, rp=(sx - 18, sy - 21.6, 'left'), vp=(sx - 18, sy - 19.4, 'left'))
px = sx - 22.86
wire((px, sy - 2.54), (px - 20.32, sy - 2.54)); rail('+3V3', px - 20.32, sy - 2.54)
wire((px, sy + 2.54), (px - 20.32, sy + 2.54)); rail('GND', px - 20.32, sy + 2.54)
wire((px, sy + 12.7), (px - 20.32, sy + 12.7)); rail('GND', px - 20.32, sy + 12.7)
for i, (r, n) in enumerate((('R17', 'SD_D2'), ('R18', 'SD_D3'), ('R19', 'SD_CMD'), ('R20', 'SD_D0'), ('R21', 'SD_D1'))): R(r, '10k', 332.74 + 11.43 * i, 152.4, '+3V3', n)
R('R22', '33', 340.36, 180.34, 'SD_CLK_R', 'SD_CLK', 90); C('C20', '10u', 372.11, 177.8, '+3V3', big=True); C('C21', '100n', 388.62, 177.8, '+3V3')
# ---------------- 7 buttons ----------------
block('Control ring', 12, 200, 190, 284, 'Inputs use the ESP32 internal pull-ups; PLAY has R7 because IO0 is a boot strap.')
for i, (r, v, n) in enumerate((('SW1', 'PLAY / PAUSE', 'BTN_PLAY'), ('SW2', 'VOL +', 'BTN_VOLUP'), ('SW3', 'VOL -', 'BTN_VOLDN'), ('SW4', 'PREV', 'BTN_PREV'), ('SW5', 'NEXT', 'BTN_NEXT'))):
    x, y = 43.18 + 58.42 * (i % 3), 223.52 + 27.94 * (i // 3)
    part('Switch', 'SW_Push', r, v, x, y, {'1': n, '2': 'GND'}, fp='Button_Switch_SMD:SW_SPST_B3U-1000P', extra={'MPN': 'B3U-1000P'}, rp=(x, y - 5, ''), vp=(x, y + 3, ''))
# ---------------- 8 OLED + test points ----------------
block('Display and test points', 194, 200, 268, 284, '0.91 in I2C OLED module, wired to four pads.')
P = sym('Connector_Generic', 'Conn_01x04', 'J5', 'OLED 128x32 I2C', 233.68, 223.52, 0, 'Zexa:WirePads_1x04', rp=(236.5, 223, 'left'), vp=(236.5, 225.3, 'left'))
wire(P['1'][:2], (213.36, 220.98)); wire((213.36, 220.98), (213.36, 222.25)); rail('GND', 213.36, 222.25)
wire(P['2'][:2], (222.25, 223.52), (222.25, 218.44)); rail('+3V3', 222.25, 218.44)
hook(P['3'], 'I2C_SCL'); hook(P['4'], 'I2C_SDA')
for i, (r, n) in enumerate((('TP1', 'UART_TX'), ('TP2', 'UART_RX'), ('TP3', 'ESP_EN'), ('TP4', 'GND'))):
    part('Connector', 'TestPoint', r, n, 207.01 + 15.24 * i, 251.46, {'1': n}, fp='TestPoint:TestPoint_Pad_D1.0mm', rp=(207.01 + 15.24 * i, 245.2, ''), vp=(207.01 + 15.24 * i, 243, ''))
