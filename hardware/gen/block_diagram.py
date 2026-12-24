"""Draw docs/control-board-block-diagram.svg (hand-laid block diagram of the control board). Run: python block_diagram.py"""
import io, sys
from xml.sax.saxutils import escape

W, H = 1800, 1090
out = []
def add(s): out.append(s)

FILL = {"pwr": "#fdecea", "i2c": "#e8f1fb", "mcu": "#e6f5ec", "out": "#fff4dc", "sen": "#f1f1f1", "ext": "#ffffff"}
EDGE = {"pwr": "#c0392b", "i2c": "#2c6fbb", "mcu": "#1e8449", "out": "#b9770e", "sen": "#707070", "ext": "#7d3c98"}
C24, CLOW, CI2C, CSIG, CMAINS = "#c0392b", "#e67e22", "#2c6fbb", "#555555", "#7d3c98"

def box(x, y, w, h, kind, title, lines, dashed=False):
    dash = ' stroke-dasharray="7 5"' if dashed else ""
    add(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="8" fill="{FILL[kind]}" stroke="{EDGE[kind]}" stroke-width="1.8"{dash}/>')
    add(f'<text x="{x+12}" y="{y+22}" class="t" fill="{EDGE[kind]}">{escape(title)}</text>')
    for i, l in enumerate(lines):
        add(f'<text x="{x+12}" y="{y+42+i*18}" class="b">{escape(l)}</text>')

def line(pts, col, w=2, arrow=False, dash=None, halo=False):
    d = "M" + " L".join(f"{x},{y}" for x, y in pts)
    if halo:
        add(f'<path d="{d}" fill="none" stroke="#fff" stroke-width="{w+6}"/>')
    a = f' marker-end="url(#a{col[1:]})"' if arrow else ""
    ds = f' stroke-dasharray="{dash}"' if dash else ""
    add(f'<path d="{d}" fill="none" stroke="{col}" stroke-width="{w}"{a}{ds} stroke-linejoin="round"/>')

def dot(x, y, col):
    add(f'<circle cx="{x}" cy="{y}" r="4" fill="{col}"/>')

def label(x, y, s, col, anchor="start", size=12):
    add(f'<text x="{x}" y="{y}" font-size="{size}" fill="{col}" text-anchor="{anchor}" font-weight="600">{escape(s)}</text>')

add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="Segoe UI, Helvetica, Arial, sans-serif">')
add("<defs>")
for c in {C24, CLOW, CI2C, CSIG, CMAINS}:
    add(f'<marker id="a{c[1:]}" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="{c}"/></marker>')
add("<style>.t{font-size:15px;font-weight:700}.b{font-size:13px;fill:#222}</style>")
add("</defs>")
add(f'<rect width="{W}" height="{H}" fill="#ffffff"/>')
add('<text x="30" y="40" font-size="24" font-weight="700" fill="#222">PickleReef V2: control board block diagram</text>')
add('<text x="30" y="62" font-size="13" fill="#666">picklereef-control, 210 x 106 mm, 4 layers. Pin detail in docs/io-table.md, reasoning in docs/io-budget.md.</text>')

# ---------------- lines first (boxes draw over their ends) ----------------
RAIL = 372
# +24 V rail: protection -> rail -> bucks, and along the bottom to the three drives
line([(350, 215), (RAIL, 215), (RAIL, 1050), (1450, 1050)], C24, 3.5)
dot(RAIL, 215, C24)
label(RAIL + 8, 1042, "+24 V", C24)
for y in (330, 440):
    line([(RAIL, y), (352, y)], C24, 3, arrow=True)
    dot(RAIL, y, C24)
for cx in (610, 1030, 1450):
    line([(cx, 1050), (cx, 1002)], C24, 3, arrow=True)
    if cx != 1450:
        dot(cx, 1050, C24)
line([(190, 140), (190, 158)], C24, 3, arrow=True)          # J1 -> protection
line([(190, 480), (190, 518)], CLOW, 2.5, arrow=True)       # 5 V -> LDO
label(198, 504, "+5 V", CLOW)
line([(30, 690), (14, 690), (14, 440), (28, 440)], CLOW, 2, arrow=True, dash="6 4")   # USB VBUS -> 5 V rail
label(22, 625, "VBUS to 5 V", CLOW)
line([(350, 550), (700, 550)], CLOW, 2.5, arrow=True, halo=True)  # 3.3 V to the ESP32
label(560, 543, "+3.3 V", CLOW)
line([(350, 680), (675, 680), (675, 648), (698, 648)], CSIG, 2, arrow=True, halo=True)    # USB data
label(420, 673, "USB D+/D- (GPIO19/20)", CSIG)

# sensors -> ESP32
line([(640, 455), (700, 455)], CSIG, 2, arrow=True)
line([(640, 590), (700, 590)], CSIG, 2, arrow=True)
# inputs -> expander
line([(640, 125), (700, 125)], CSIG, 2, arrow=True)
line([(640, 222), (700, 210)], CSIG, 2, arrow=True)
# expander INT -> ESP32
line([(740, 232), (740, 378)], CSIG, 2, arrow=True, dash="6 4")
label(748, 330, "INT -> GPIO7", CSIG)
# main I2C bus: ESP32 up, then between the expander and the switch
line([(900, 380), (900, 280), (1020, 280), (1020, 160)], CI2C, 2.5)
line([(962, 160), (1078, 160)], CI2C, 2.5)
dot(1020, 160, CI2C)
label(908, 300, "I2C  GPIO13 / 14", CI2C)
# switch channel 3 -> J24 -> OLED display
line([(1340, 125), (1398, 125)], CI2C, 2.5, arrow=True)
label(1369, 117, "ch3", CI2C, anchor="middle")
line([(1580, 125), (1618, 125)], CI2C, 2.5, arrow=True)
# switch channels 0-2 -> the three drives
line([(1320, 232), (1320, 255), (1475, 255), (1475, 770), (650, 770)], CI2C, 2.5)
for cx in (650, 1070):
    line([(cx, 770), (cx, 798)], CI2C, 2.5, arrow=True)
    dot(cx, 770, CI2C)
line([(1475, 770), (1490, 770), (1490, 798)], CI2C, 2.5, arrow=True)
dot(1475, 770, CI2C)
label(1483, 300, "ch0 / ch1 / ch2", CI2C)
# ESP32 -> drives: SPEED PWM and FG tach
line([(800, 662), (800, 740)], CSIG, 2)
line([(570, 740), (1410, 740)], CSIG, 2)
dot(800, 740, CSIG)
for cx in (570, 990, 1410):
    line([(cx, 740), (cx, 798)], CSIG, 2, arrow=True)
label(808, 732, "SPEED (PWM) out, FG (tach) in", CSIG)
# ESP32 -> outputs
line([(1000, 400), (1078, 400)], CSIG, 2, arrow=True)
line([(1000, 515), (1078, 515)], CSIG, 2, arrow=True)
line([(1000, 640), (1078, 640)], CMAINS, 2.5, arrow=True)
# mains link -> mains board (over the I2C riser)
line([(1440, 640), (1518, 640)], CMAINS, 3, arrow=True, halo=True)

# 12 V into the outputs


# ---------------- boxes ----------------
# power column
box(30, 80, 320, 60, "pwr", "J1  24 V IN", ["from the UPS, 5.08 mm screw terminal"])
box(30, 160, 320, 110, "pwr", "INPUT PROTECTION", ["F1 10 A mini blade fuse", "Q1 P-FET reverse polarity (heatsink)", "D1 P6KE36A TVS (30.8 V stand-off)"])
box(30, 290, 320, 90, "pwr", "12 V BUCK", ["F3 2 A -> U2 LM2596S-12", "-> roller, ATO, mains board (J17)"])
box(30, 400, 320, 80, "pwr", "5 V BUCK", ["F4 2 A -> U3 LM2596S-5.0", "-> flow, encoder, 3.3 V LDO"])
box(30, 520, 320, 80, "pwr", "3.3 V LDO", ["U11 AMS1117-3.3", "-> ESP32, expander, switch, probes"])
box(30, 640, 320, 80, "pwr", "USB", ["J20 USB-C  /  J23 front-panel USB", "VBUS -> D12 SS14 -> 5 V (bench power)"])

# sensors
box(400, 390, 240, 130, "sen", "TEMPERATURE", ["J8 heater probe 1 -> GPIO43", "J9 heater probe 2 -> GPIO1", "J10 room probe -> GPIO6", "DS18B20, one 1-Wire bus each"])
box(400, 545, 240, 95, "sen", "FLOW", ["J14 hall sensor (5 V)", "-> divider -> GPIO21", "(pulse counter)"])

# inputs and I2C
box(400, 80, 240, 110, "sen", "FLOATS (JST XH)", ["J16 ATO max (overfill)", "J15 ATO min", "J11 roller trigger", "J22 skimmer overflow"])
box(400, 200, 240, 60, "sen", "MENU KNOB  J12", ["encoder: S1 S2 to GPIO, push to IO exp."])
box(700, 80, 260, 150, "i2c", "U9  TCA9555 EXPANDER", ["I2C 0x20, 16 inputs", "floats and buttons", "drive faults (P00-P02)", "any change pulls INT low", "GPIO7"][:4])
box(1080, 80, 260, 150, "i2c", "U103  TCA9546A SWITCH", ["I2C 0x70, reset on GPIO3", "ch0 Gyre A,  ch1 Gyre B", "ch2 return pump", "ch3 spare header J21"])
box(1400, 80, 180, 130, "i2c", "J21  SPARE", ["3V3, 5V, GND", "SDA_X / SCL_X (ch3)", "GPIO45 46 48", "(spare pins)"])
box(1620, 80, 160, 130, "i2c", "2.42\" OLED", ["front panel, J24", "SSD1309 128x64", "0x3C, on ch3"])

# MCU
box(700, 380, 300, 280, "mcu", "U1  ESP32-S3-WROOM-1U", ["N16R8: 16 MB flash, 8 MB PSRAM", "U.FL antenna -> Wi-Fi (ReefNet)", "native USB (flash + serial)", "SW1 reset,  SW2 boot", "LED1 WS2812 status (GPIO17)", "spare GPIO -> J21", "", "", ""][:7])

# outputs
box(1080, 340, 360, 120, "out", "FILTER ROLLER", ["U7 DRV8871 H-bridge -> J4 motor", "GPIO15 PWM,  GPIO16 direction", "J13 encoder 600 p/r -> GPIO4 / 5", "(quadrature pulse counter)"])
box(1080, 470, 360, 110, "out", "ATO PUMP", ["U8 DRV8871 -> J5 12 V pump (forward)", "GPIO18 on / off", "Q6 cuts it in hardware on ATO max"])
box(1080, 590, 360, 120, "out", "MAINS LINK", ["J17 Micro-Fit 3.0 8-way lead:", "GPIO2 outlet,  GPIO39 skimmer", "GPIO40 heater master, GPIO42 / 41 SSRs", "+12 V and 2 GND for coils and SSRs"])
box(1520, 560, 260, 160, "ext", "MAINS BOARD (separate)", ["ULN2803 low-side drivers:", "general-purpose outlet relay", "skimmer SSR", "heater master relay", "heater 1 SSR,  heater 2 SSR"], dashed=True)

# drives
for x, name, f, rs, u, ina, ch, pwm, fg, p, led, j in (
        (420, "GYRE A DRIVE", "F102", "RS101", "U101", "U111", "ch0", "GPIO9", "GPIO44", "P00", "LED101", "J103"),
        (840, "GYRE B DRIVE", "F103", "RS102", "U102", "U112", "ch1", "GPIO11", "GPIO8", "P01", "LED102", "J104"),
        (1260, "RETURN PUMP DRIVE", "F104", "RS103", "U104", "U113", "ch2", "GPIO10", "GPIO12", "P02", "LED103", "J105")):
    box(x, 800, 380, 200, "out", name, [
        f"{f} 4 A fuse -> {rs} 5 mOhm shunt -> VM",
        f"{u} MCF8316D sensorless FOC (8 A pk, 80 W)",
        f"{ina} INA226 current + supply V ({ch})",
        f"SPEED <- {pwm},  FG -> {fg}",
        f"nFAULT -> U9 {p} + red {led}",
        f"-> {j} motor U / V / W  (24 V, 5-52 W)",
        "MCF8316D tuning in its EEPROM (I2C)"])

# legend
lx, ly = 30, 780
add(f'<rect x="{lx}" y="{ly}" width="320" height="220" rx="8" fill="#fafafa" stroke="#ccc"/>')
add(f'<text x="{lx+12}" y="{ly+24}" class="t" fill="#333">KEY</text>')
items = [(C24, 3.5, None, "+24 V power"), (CLOW, 2.5, None, "12 V / 5 V / 3.3 V"), (CI2C, 2.5, None, "I2C"),
         (CSIG, 2, None, "GPIO signals"), (CSIG, 2, "6 4", "interrupt"), (CMAINS, 2.5, None, "to the mains board")]
for i, (c, w, ds, t) in enumerate(items):
    y = ly + 50 + i * 26
    line([(lx + 14, y), (lx + 74, y)], c, w, dash=ds)
    add(f'<text x="{lx+86}" y="{y+5}" class="b">{escape(t)}</text>')

add("</svg>")
from pathlib import Path
dst = sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / "docs" / "control-board-block-diagram.svg"
io.open(dst, "w", encoding="utf-8", newline="\n").write("\n".join(out))
print("ok")
