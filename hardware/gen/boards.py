"""PickleReef V2: the netlist and placement data for both boards.

This file is the single source of truth. Run build.py with KiCad's Python to regenerate:
    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/build.py

Pin maps come from docs/io-budget.md. Change that file and this one together.
"""

# ---------------------------------------------------------------- footprints
R1206 = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal"  # 1/4 W through-hole
C1206 = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"  # ceramic disc
LED1206 = "LED_THT:LED_D3.0mm"
R1W = "Resistor_THT:R_Axial_DIN0414_L11.9mm_D4.5mm_P15.24mm_Horizontal"
SHUNT = "Resistor_THT:R_Axial_DIN0617_L17.0mm_D6.0mm_P20.32mm_Horizontal"
CP10 = "Capacitor_THT:CP_Radial_D10.0mm_P5.00mm"
CP8 = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
DO35 = "Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal"
DO201 = "Diode_THT:D_DO-201AD_P15.24mm_Horizontal"
SMB = "Diode_THT:D_DO-15_P10.16mm_Horizontal"  # P6KE33A TVS
TO220 = "Package_TO_SOT_THT:TO-220-3_Vertical"
TO92 = "Package_TO_SOT_THT:TO-92_Inline_Wide"  # 2.54 mm pitch: legs bent out, CNC friendly
FUSE_LV = "Fuse:Fuseholder_Clip-5x20mm_Littelfuse_111_Inline_P20.00x5.00mm_D1.05mm_Horizontal"
FUSE_MAINS = "Fuse:Fuseholder_Cylinder-5x20mm_Schurter_0031_8201_Horizontal_Open"  # OGN + snap-on cover
TB = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-{n}-5.08_1x0{n}_P5.08mm_Horizontal"
TB35_3 = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_PT-1,5-3-3.5-H_1x03_P3.50mm_Horizontal"
TB_MAINS = "TerminalBlock_MetzConnect:TerminalBlock_MetzConnect_Type175_RT02703HBLC_1x03_P7.50mm_Horizontal"
TB_MAINS2 = "TerminalBlock_MetzConnect:TerminalBlock_MetzConnect_Type175_RT02702HBLC_1x02_P7.50mm_Horizontal"
XH = "Connector_JST:JST_XH_B{n}B-XH-A_1x0{n}_P2.50mm_Vertical"
HDR = "Connector_PinHeader_2.54mm:PinHeader_1x{n:02d}_P2.54mm_Vertical"
HDR2 = "Connector_PinHeader_2.54mm:PinHeader_2x{n:02d}_P2.54mm_Vertical"
SOCK = "Connector_PinSocket_2.54mm:PinSocket_1x{n:02d}_P2.54mm_Vertical"
IDC10 = "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical"
DIP = "Package_DIP:DIP-{n}_W7.62mm_Socket"
TRIM = "Potentiometer_THT:Potentiometer_Bourns_3296W_Vertical"
BUZZER = "Buzzer_Beeper:Buzzer_12x9.5RM7.6"
MOV = "Varistor:RV_Disc_D12mm_W4.2mm_P7.5mm"
X2CAP = "Capacitor_THT:C_Rect_L13.0mm_W5.0mm_P10.00mm_FKS3_FKP3_MKS4"
RELAY = "Relay_THT:Relay_SPDT_Finder_40.31"
MOUNT = "MountingHole:MountingHole_3.2mm_M3"
DEVKIT = "picklereef:ESP32-S3-DevKitC-1"
BUCK = "picklereef:Module_Buck_Mini560"
HBRIDGE = "picklereef:Module_HBridge_DRV8871"
SSR = "picklereef:SSR_Omron_G3MB-202P"


class Part:
    def __init__(self, ref, value, symbol, footprint, pins, group, rot=0, at=None, side="top"):
        self.ref, self.value, self.symbol, self.footprint = ref, value, symbol, footprint
        self.pins = pins  # list of (number, name, net or None)
        self.group, self.rot, self.at, self.side = group, rot, at, side


def two(ref, value, symbol, fp, n1, n2, group, names=("~", "~"), **kw):
    side = "bottom" if "_SMD:" in fp else "top"
    return Part(ref, value, symbol, fp, [("1", names[0], n1), ("2", names[1], n2)], group, side=kw.pop("side", side), **kw)


def R(ref, value, n1, n2, group, fp=R1206, **kw):
    kw.setdefault("rot", 90 if fp == R1206 else 0)  # stand axial resistors upright in rows
    return two(ref, value, "R", fp, n1, n2, group, **kw)


def C(ref, value, n1, n2, group, fp=C1206, **kw):
    return two(ref, value, "C", fp, n1, n2, group, **kw)


def CP(ref, value, plus, minus, group, fp=CP10, **kw):
    return two(ref, value, "CP", fp, plus, minus, group, names=("+", "-"), **kw)


def D(ref, value, k, a, group, fp=DO35, **kw):
    return two(ref, value, "D", fp, k, a, group, names=("K", "A"), **kw)


def LED(ref, value, k, a, group, **kw):
    return two(ref, value, "LED", LED1206, k, a, group, names=("K", "A"), **kw)


def F(ref, value, n1, n2, group, fp=FUSE_LV, **kw):
    return two(ref, value, "Fuse", fp, n1, n2, group, **kw)


def conn(ref, value, fp, nets, group, **kw):
    pins = [(str(i + 1), str(i + 1), n) for i, n in enumerate(nets)]
    return Part(ref, value, f"Conn_{len(nets)}", fp, pins, group, **kw)


def ic(ref, value, symbol, fp, pinmap, group, **kw):
    """pinmap: list of (number, name, net)."""
    return Part(ref, value, symbol, fp, [(str(n), nm, net) for n, nm, net in pinmap], group, **kw)


# Main board J17 <-> mains board J1, straight 10-way ribbon. Logic level (3.3 V) into the mains board's ULN2803.
# Left column (odd pins) is GND / unused except pin 9; the right column escapes towards the ULN inputs.
MAINS_RIBBON = ["GND", None, "GND", "HEAT_SSR2", None, "HEAT_SSR1", None, "HEAT_MASTER", "GP_CMD", "SKIMMER_CMD"]


def placed(P, order, xmin):
    """Sort parts so edge connectors keep their order, and attach each one's minimum x."""
    return [setattr(q, "xmin", xmin.get(q.ref)) or q for q in sorted(P, key=lambda q: order.get(q.ref, 0))]


# ======================================================================= MAIN BOARD (JLC)
# Controller + drive board merged into one 2-layer board made by JLCPCB: vias are fine, passives and small ICs are
# SMD (0805, SOT-23, SOIC-14, SOD-123, SMA/SMB), power parts, connectors and modules stay through-hole.
R0805 = "Resistor_SMD:R_0805_2012Metric"
C0805 = "Capacitor_SMD:C_0805_2012Metric"
SOT23 = "Package_TO_SOT_SMD:SOT-23"
SOIC14 = "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm"
SOD123 = "Diode_SMD:D_SOD-123"
SMB_D = "Diode_SMD:D_SMB"
SMA_D = "Diode_SMD:D_SMA"
IDC10 = "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical"
C1210 = "Capacitor_SMD:C_1210_3225Metric"
HTSSOP24 = "Package_SO:HTSSOP-24-1EP_4.4x7.8mm_P0.65mm_EP3.4x7.8mm_Mask2.4x4.68mm_ThermalVias"
L_SMALL = "Inductor_SMD:L_Bourns_SRN6045TA"
CP_SMD = "Capacitor_SMD:CP_Elec_8x10"
SMC_D = "Diode_SMD:D_SMC"
R2512 = "Resistor_SMD:R_2512_6332Metric"
TO263_5 = "Package_TO_SOT_SMD:TO-263-5_TabPin3"
HSOP8 = "Package_SO:Texas_HSOP-8-1EP_3.9x4.9mm_P1.27mm"
MSOP10 = "Package_SO:MSOP-10_3x3mm_P0.5mm"
SOT223 = "Package_TO_SOT_SMD:SOT-223-3_TabPin2"
SOT23_6 = "Package_TO_SOT_SMD:SOT-23-6"
L_PWR = "Inductor_SMD:L_12x12mm_H8mm"
ESP_MOD = "RF_Module:ESP32-S3-WROOM-1U"  # external antenna on the U.FL connector
USBC = "Connector_USB:USB_C_Receptacle_HRO_TYPE-C-31-M-12"
TACT = "Button_Switch_SMD:SW_Push_1P1T_XKB_TS-1187A"  # JLC basic C318884
WS2812 = "LED_THT:LED_D5.0mm-4_RGB_Wide_Pins"  # WS2812D-F5 5 mm through-hole addressable LED


def Rs(ref, value, n1, n2, group, **kw):
    return R(ref, value, n1, n2, group, fp=R0805, **kw)


def Cs(ref, value, n1, n2, group, **kw):
    kw.setdefault("fp", C0805)
    return C(ref, value, n1, n2, group, **kw)


def main_board():
    """Everything except the 240 V switching: the DevKit and its inputs, 24 V input, 12 V and 5 V bucks, pump
    interface + current sense, the two H-bridges (roller motor, ATO pump)."""
    P = []
    # ESP32-S3-WROOM-1U-N16R8 module (U.FL socket for an external antenna; pin numbers from the Espressif datasheet, Table 3-1). The R8 octal
    # PSRAM uses IO35-37 internally, so those pins are left unconnected. IO45 (VDD_SPI strap) and IO46 (strap) are left unconnected, IO0
    # carries the BOOT button + the external filter button, and the native USB (IO19/IO20) is the programming port.
    # The DevKit's USB-UART bridge is gone, so IO43/IO44 are ordinary pins (OW1 and the pump alarm).
    esp = [(1, "GND", "GND"), (2, "3V3", "+3V3"), (3, "EN", "EN"), (4, "IO4", "ENC_A"), (5, "IO5", "ENC_B"),
           (6, "IO6", "OW3"), (7, "IO7", "ATO_MAX"), (8, "IO15", "ROLLER_PWM"), (9, "IO16", "ROLLER_DIR"),
           (10, "IO17", "STATUS_LED"), (11, "IO18", "ATO_ON"), (12, "IO8", "SP_IO8"), (13, "IO19", "USB_DM"),
           (14, "IO20", "USB_DP"), (15, "IO3", "SP_IO3"), (16, "IO46", "SP_IO46"), (17, "IO9", "SP_IO9"),
           (18, "IO10", "PUMP_PWM"), (19, "IO11", "SP_IO11"), (20, "IO12", "PUMP_TACH"), (21, "IO13", "I2C_SDA"),
           (22, "IO14", "I2C_SCL"), (23, "IO21", "PUMP_FLOW"), (24, "IO47", "ATO_MIN"), (25, "IO48", "FLOAT_ROLLER"),
           (26, "IO45", "SP_IO45"), (27, "IO0", "BTN_FILTER"), (28, "IO35", None), (29, "IO36", None), (30, "IO37", None),
           (31, "IO38", "BTN_TOPUP"), (32, "IO39", "SKIMMER_CMD"), (33, "IO40", "HEAT_MASTER"),
           (34, "IO41", "HEAT_SSR2"), (35, "IO42", "HEAT_SSR1"), (36, "RXD0", "SP_IO44"), (37, "TXD0", "OW1"),
           (38, "IO2", "GP_CMD"), (39, "IO1", "OW2"), (40, "GND", "GND"), (41, "EPAD", "GND")]
    P += [ic("U1", "ESP32-S3-WROOM-1U-N16R8", "ESP32S3", ESP_MOD, esp, "mcu_fixed", at=(60, 14), rot=0)]
    # ---- 3.3 V, reset/boot buttons, USB-C programming port
    P += [
        # AMS1117-3.3 (JLC basic). It wants some ESR on its output for stability, so C41 (electrolytic) sits beside the
        # ceramics; about 1.1 V dropout, fine from the 5 V buck (and from USB through D12 at bench-setup loads).
        ic("U11", "AMS1117-3.3", "LDO", SOT223, [(1, "GND", "GND"), (2, "VOUT", "+3V3"), (3, "VIN", "+5V")], "esp_sup"),
        CP("C41", "100u 10V", "+3V3", "GND", "esp_sup", fp=CP8),
        Cs("C28", "10u", "+5V", "GND", "esp_sup"), Cs("C29", "10u", "+3V3", "GND", "esp_sup"),
        Cs("C30", "10u", "+3V3", "GND", "esp_sup"), Cs("C31", "100n", "+3V3", "GND", "esp_sup"),
        Rs("R49", "10k", "EN", "+3V3", "esp_sup"), Cs("C32", "1u", "EN", "GND", "esp_sup"),
        Rs("R50", "10k", "BTN_FILTER", "+3V3", "esp_sup"),
        # status RGB LED (WS2812B-type, one GPIO). Powered from +5 V through a diode (about 4.3 V) so its 0.7 x VDD
        # input threshold drops to about 3 V and the 3.3 V GPIO drives it reliably; 100R damps the data edge.
        ic("LED1", "WS2812D-F5 status", "WS2812B", WS2812, [(1, "DIN", "LED_DIN"), (2, "VDD", "LED_VDD"), (3, "GND", "GND"),
                                                            (4, "DOUT", None)], "esp_sup"),
        D("D13", "1N4148W", "LED_VDD", "+5V", "esp_sup", fp=SOD123),
        Cs("C40", "100n", "LED_VDD", "GND", "esp_sup"), Rs("R55", "100R", "STATUS_LED", "LED_DIN", "esp_sup"),
        ic("SW1", "RESET", "SW", TACT, [(1, "1", "EN"), (2, "2", "GND")], "esp_sup"),
        ic("SW2", "BOOT", "SW", TACT, [(1, "1", "BTN_FILTER"), (2, "2", "GND")], "esp_sup"),
        # turned 180 deg so the receptacle mouth is flush with the top board edge (the footprint's pins are at the back)
        ic("J20", "USB-C (flash + serial)", "USB_C", USBC,
           [("A1", "GND", "GND"), ("A4", "VBUS", "VBUS"), ("A5", "CC1", "CC1"), ("A6", "D+", "USB_DP_C"),
            ("A7", "D-", "USB_DM_C"), ("A9", "VBUS", "VBUS"), ("A12", "GND", "GND"), ("B1", "GND", "GND"),
            ("B4", "VBUS", "VBUS"), ("B5", "CC2", "CC2"), ("B6", "D+", "USB_DP_C"), ("B7", "D-", "USB_DM_C"),
            ("B9", "VBUS", "VBUS"), ("B12", "GND", "GND"), ("SH", "SHIELD", "GND")], "usb_c",
           at=(27.4, 3.65), rot=180),
        Rs("R51", "5k1", "CC1", "GND", "usb"), Rs("R52", "5k1", "CC2", "GND", "usb"),
        Rs("R53", "22R", "USB_DP_C", "USB_DP", "usb"), Rs("R54", "22R", "USB_DM_C", "USB_DM", "usb"),
        ic("U12", "USBLC6-2SC6", "ESD", SOT23_6, [(1, "IO1", "USB_DP_C"), (2, "GND", "GND"), (3, "IO2", "USB_DM_C"),
                                                   (4, "IO2", "USB_DM_C"), (5, "VBUS", "VBUS"), (6, "IO1", "USB_DP_C")], "usb"),
        D("D12", "SS14 (USB power OR-in)", "+5V", "VBUS", "usb", fp=SMA_D),
    ]
    # ---- logic: decoupling, heater pull-downs (fail-safe), 1-Wire and encoder pull-ups
    P += [
        Cs("C4", "100n", "+5V", "GND", "esp_sup"), CP("C14", "100u 10V", "+5V", "GND", "esp_sup", fp=CP8),
        Rs("R4", "10k", "HEAT_SSR1", "GND", "inputs"), Rs("R5", "10k", "HEAT_SSR2", "GND", "inputs"),
        Rs("R6", "10k", "HEAT_MASTER", "GND", "inputs"),
        Rs("R15", "4k7", "OW1", "+3V3", "inputs"), Rs("R16", "4k7", "OW2", "+3V3", "inputs"),
        Rs("R17", "4k7", "OW3", "+3V3", "inputs"),
        Rs("R12", "10k", "ENC_A", "+3V3", "inputs"), Rs("R13", "10k", "ENC_B", "+3V3", "inputs"),
    ]
    # Input conditioning: series 1k + 100n at the MCU side. Floats and buttons use the GPIO's internal pull-up;
    # ATO_MAX (overfill safety) has its own 10k so a broken pin config still reads "tripped" when open.
    for i, (ext, net, grp) in enumerate([("FLOAT_ROLLER_EXT", "FLOAT_ROLLER", "inputs"), ("ATO_MIN_EXT", "ATO_MIN", "inputs"),
                                         ("ATO_MAX_EXT", "ATO_MAX", "inputs"), ("BTN_FILTER_EXT", "BTN_FILTER", "inputs"),
                                         ("BTN_TOPUP_EXT", "BTN_TOPUP", "inputs")]):
        P += [Rs(f"R{21 + i}", "1k", ext, net, grp), Cs(f"C{6 + i}", "100n", net, "GND", grp)]
    P += [Rs("R26", "10k", "ATO_MAX", "+3V3", "inputs")]
    P += [
        Rs("R40", "2k2", "FLOW_EXT", "+5V", "inputs"), Rs("R41", "10k", "FLOW_EXT", "PUMP_FLOW", "inputs"),
        Rs("R42", "20k", "PUMP_FLOW", "GND", "inputs"), Cs("C13", "1n", "PUMP_FLOW", "GND", "inputs"),
    ]
    # ---- 24 V input chain: fuse, reverse-polarity P-FET with gate zener and pull-down, bulk cap, TVS
    P += [
        F("F1", "T(main) 24V", "VIN_F1", "VIN_RAW", "input"),
        ic("Q1", "IRF4905 (rev. polarity)", "PMOS", TO220, [(1, "G", "Q1_G"), (2, "D", "VIN_F1"), (3, "S", "+24V")], "input"),
        D("ZD1", "BZT52C15 15V", "+24V", "Q1_G", "input", fp=SOD123),
        Rs("R1", "100k", "Q1_G", "GND", "input"),
        CP("C1", "470u 35V", "+24V", "GND", "input"),
        D("D1", "P6KE33A TVS", "+24V", "GND", "input", fp=SMB),
        # Phoenix MKDS horizontal: the wire entry is on the footprint's +y side, so on the bottom edge rot 0, top edge
        # rot 180, left edge rot 270 puts the openings facing out of the board
        conn("J1", "24V IN (UPS)", TB.format(n=2), ["VIN_RAW", "GND"], "edge_bottom", rot=0),
    ]
    # ---- bucks: LM2596 fixed-output (datasheet application circuit: input cap, 68 uH, 5 A Schottky, output cap;
    # ON/OFF tied to GND = always on, FEEDBACK to the output). 24->12 V for the motors and mains coils, 24->5 V logic.
    P += [
    ]
    # Each buck is hand-placed round its regulator so the switching loops stay short (positions from the footprints:
    # TO-263-5 pins at x-7.65, pitch 1.7, VIN on top; SMC diode pads +-3.4; 12 mm inductor pads +-4.95):
    #   catch diode upright right beside the pins (cathode level with OUT), inductor beside the diode, output cap
    #   under the inductor, 10 uF ceramic input cap directly above VIN, bulk input cap against the tab.
    def buck(u, l, d, cout, cin, cbulk, ux, uy, vin, sw, vout, g, uval, lval, coval):
        return [
            ic(u, uval, "LM2596", TO263_5, [(1, "VIN", vin), (2, "OUT", sw), (3, "GND", "GND"),
                                            (4, "FB", vout), (5, "ON/OFF", "GND")], g, at=(ux, uy), rot=0),
            D(d, "SS54C", sw, "GND", g, fp=SMC_D, at=(ux - 13.85, uy + 0.9), rot=270),
            ic(l, lval, "L", L_PWR, [(1, "1", sw), (2, "2", vout)], g, at=(ux - 24.5, uy - 1.0), rot=180),
            CP(cout, coval, vout, "GND", g, fp=CP8, at=(ux - 26.5 - 1.75, uy + 10.3), rot=0),
            Cs(cin, "10u 50V", vin, "GND", g, fp=C1210, at=(ux - 7.65, uy - 8.1), rot=90),
            CP(cbulk, "100u 50V", vin, "GND", g, fp=CP8, at=(ux + 12.1 - 1.75, uy), rot=0),
        ]
    P += buck("U2", "L1", "D2", "C2", "C17", "C20", 52, 78, "BUCK12_IN", "SW12", "+12V", "power",
              "LM2596S-12", "68uH 4A", "220u 25V")
    P += buck("U3", "L2", "D3", "C3", "C18", "C21", 136, 78, "+24V", "SW5", "+5V", "bucks",
              "LM2596S-5.0", "68uH 3A", "220u 25V")
    P += [
        F("F3", "T2A 12V buck", "+24V", "BUCK12_IN", "power", at=(71.6, 78), rot=0),
        conn("J18", "12V TO MAINS BOARD", TB.format(n=2), ["+12V", "GND"], "edge_left", rot=270),
    ]
    # ---- spare I/O for future boards: every free ESP32 pin plus I2C and power on one 2x7 header (IO3/IO45/IO46 are strapping pins)
    P += [conn("J21", "SPARE I/O (IO3/45/46 = strap pins)", HDR2.format(n=7),
               ["+3V3", "GND", "+5V", "GND", "I2C_SDA", "I2C_SCL", "SP_IO9", "SP_IO11", "SP_IO44", "SP_IO45",
                "SP_IO46", "SP_IO8", "SP_IO3", "GND"], "spare")]
    # ---- pump driver: DRV10987S sensorless 3-phase driver (24 V, 2 A / 3 A peak) + INA226 on its supply.
    # It commutates by itself, so the pump keeps running through an ESP32 reboot: the SPEED pin (analog mode, set once
    # in the driver's EEPROM) sits on the trimpot fallback level and the ESP32 PWM, filtered by R35/C33, is added on top.
    # Datasheet 9.2 / Table 36 external parts. DIR is tied low (swap two motor wires to reverse).
    drv = [(1, "VCP", "DRV_VCP"), (2, "CPP", "DRV_CPP"), (3, "CPN", "DRV_CPN"), (4, "SW", "DRV_SW"),
           (5, "SWGND", "GND"), (6, "VREG", "DRV_5V"), (7, "V1P8", "DRV_1V8"), (8, "GND", "GND"),
           (9, "V3P3", "DRV_3V3"), (10, "SCL", "I2C_SCL"), (11, "SDA", "I2C_SDA"), (12, "FG", "PUMP_FG"),
           (13, "SPEED", "PUMP_SPEED"), (14, "DIR", "GND"), (15, "PGND", "GND"), (16, "PGND", "GND"),
           (17, "U", "MOT_U"), (18, "U", "MOT_U"), (19, "V", "MOT_V"), (20, "V", "MOT_V"),
           (21, "W", "MOT_W"), (22, "W", "MOT_W"), (23, "VCC", "PUMP_24V_OUT"), (24, "VCC", "PUMP_24V_OUT"),
           (25, "EP", "GND")]
    g = "pump"
    PX, PY = 173, 26  # DRV10987 centre
    P += [
        F("F2", "T(pump)", "+24V", "PUMP_24V_F", "pump_pwr"),
        two("RS1", "5mR 1% 2W 2512 shunt", "R", R2512, "PUMP_24V_F", "PUMP_24V_OUT", "pump_pwr"),
        # INA226: IN+ on the supply side of the shunt, IN- and VBUS on the load side; A0/A1 to GND = address 0x40.
        ic("U10", "INA226AIDGSR", "INA226", MSOP10,
           [(1, "A1", "GND"), (2, "A0", "GND"), (3, "ALERT", None), (4, "SDA", "I2C_SDA"), (5, "SCL", "I2C_SCL"),
            (6, "VS", "+3V3"), (7, "GND", "GND"), (8, "VBUS", "INA_INN"), (9, "IN-", "INA_INN"),
            (10, "IN+", "INA_INP")], "pump_pwr"),
        Rs("R47", "10R", "PUMP_24V_F", "INA_INP", "pump_pwr"), Rs("R48", "10R", "PUMP_24V_OUT", "INA_INN", "pump_pwr"),
        Cs("C27", "100n", "INA_INP", "INA_INN", "pump_pwr"), Cs("C26", "100n", "+3V3", "GND", "pump_pwr"),
        Rs("R2", "4k7", "I2C_SDA", "+3V3", "pump_pwr"), Rs("R3", "4k7", "I2C_SCL", "+3V3", "pump_pwr"),
        # hand-placed round the driver: support caps in a column beside their pins (left side, pins 1-9), the buck
        # inductor next to SW, 24 V decoupling right at VCC (pins 23/24, top right); the phases leave to the right.
        ic("U6", "DRV10987SPWPR", "DRV10987", HTSSOP24, drv, "pump_fixed", at=(PX, PY), rot=0),
        Cs("C11", "10u/50V", "PUMP_24V_OUT", "GND", "pump_fixed", fp=C1210, at=(PX + 2.5, PY - 6.3), rot=0),
        CP("C34", "100u 50V", "PUMP_24V_OUT", "GND", "pump_fixed", fp=CP8, at=(PX + 10.5 - 1.75, PY - 8), rot=0),
        Cs("C12", "100n/50V", "DRV_VCP", "PUMP_24V_OUT", "pump_fixed", at=(PX - 8.0, PY - 3.6)),
        Cs("C35", "10n/50V", "DRV_CPP", "DRV_CPN", "pump_fixed", at=(PX - 8.0, PY - 1.0)),
        ic("L3", "47uH 1.15A", "Inductor", L_SMALL, [(1, "1", "DRV_SW"), (2, "2", "DRV_5V")], "pump_fixed",
           at=(PX - 14.0, PY + 0.3), rot=180),
        Cs("C36", "10u/10V", "DRV_5V", "GND", "pump_fixed", at=(PX - 8.0, PY + 1.6)),
        Cs("C37", "1u", "DRV_1V8", "GND", "pump_fixed", at=(PX - 8.0, PY + 4.2)),
        Cs("C38", "1u", "DRV_3V3", "GND", "pump_fixed", at=(PX - 8.0, PY + 6.8)),
        Rs("R37", "4k7", "PUMP_FG", "DRV_3V3", g), Rs("R38", "1k", "PUMP_FG", "PUMP_TACH", g),
        Cs("C39", "1n", "PUMP_TACH", "GND", g),
        # speed command: trimpot level (from the driver's own 3V3) via 100k, ESP32 PWM via 10k + 1u smoothing
        ic("RV1", "10k fallback speed", "Trimpot", TRIM, [(1, "1", "DRV_3V3"), (2, "W", "SV_FB"), (3, "3", "GND")], g),
        Rs("R34", "100k", "SV_FB", "PUMP_SPEED", g), Rs("R35", "10k", "PUMP_PWM", "PUMP_SPEED", g),
        Cs("C33", "1u", "PUMP_SPEED", "GND", g),
        conn("J2", "PUMP MOTOR U/V/W", TB.format(n=3), ["MOT_U", "MOT_V", "MOT_W"], "out_pump", rot=180),
    ]
    # ---- motors: H-bridge modules (DRV8871 input pull-downs keep both motors coasting with the DevKit in reset)
    P += [
        # DRV8871DDA H-bridges (datasheet: 0.1 uF + bulk on VM; RILIM sets the current limit, ITRIP = 64 kV / RILIM,
        # so 22k = about 2.9 A). Input pull-downs inside keep both motors coasting with the module in reset.
        ic("U7", "DRV8871DDAR ROLLER", "DRV8871", HSOP8,
           [(1, "GND", "GND"), (2, "IN2", "ROLLER_PWM"), (3, "IN1", "ROLLER_DIR"), (4, "ILIM", "ILIM_R"),
            (5, "VM", "+12V"), (6, "OUT1", "ROLLER_M1"), (7, "PGND", "GND"), (8, "OUT2", "ROLLER_M2"),
            (9, "PAD", "GND")], "motor_a"),
        Rs("R45", "22k", "ILIM_R", "GND", "motor_a"), Cs("C22", "100n", "+12V", "GND", "motor_a"),
        CP("C23", "220u 25V", "+12V", "GND", "motor_a", fp=CP8),
        # ATO: a 12 V brushless pump with its own controller, so on/off only and never reversed. IN2 is tied to GND, so
        # IN1 high = OUT1 (J5 pin 1, "+") high and OUT2 low; IN1 low = coast. The input pull-down keeps it off at boot.
        ic("U8", "DRV8871DDAR ATO", "DRV8871", HSOP8,
           [(1, "GND", "GND"), (2, "IN2", "GND"), (3, "IN1", "ATO_IN1"), (4, "ILIM", "ILIM_A"),
            (5, "VM", "+12V"), (6, "OUT1", "ATO_M1"), (7, "PGND", "GND"), (8, "OUT2", "ATO_M2"),
            (9, "PAD", "GND")], "motor_b"),
        # hardware overfill cut-off: ATO_ON reaches IN1 through R56, and Q6 clamps IN1 to GND whenever the max float
        # reads full or is unplugged (ATO_MAX pulled high by R26), so the pump stops even if the firmware hangs with it on
        Rs("R56", "1k", "ATO_ON", "ATO_IN1", "motor_b"),
        ic("Q6", "2N7002 overfill cut-off", "NMOS", SOT23, [(1, "G", "ATO_MAX"), (2, "S", "GND"), (3, "D", "ATO_IN1")], "motor_b"),
        Rs("R46", "22k", "ILIM_A", "GND", "motor_b"), Cs("C24", "100n", "+12V", "GND", "motor_b"),
        CP("C25", "220u 25V", "+12V", "GND", "motor_b", fp=CP8),
        conn("J4", "ROLLER MOTOR", TB.format(n=2), ["ROLLER_M2", "ROLLER_M1"], "out_motor", rot=180),
        conn("J5", "ATO PUMP (1 = +)", TB.format(n=2), ["ATO_M1", "ATO_M2"], "out_motor", rot=180),
    ]
    # ---- sensor and input connectors: top-entry JST XH in one bank, reachable from above (no edge needed)
    e = "bank"
    P += [
        # roller encoder: 600 p/r, 5-24 V supply, NPN open-collector A/B. Powered from 5 V; A/B are pulled up to
        # 3V3 on the board (R12/R13), so the ESP32 never sees more than 3.3 V.
        conn("J13", "ENCODER 5V", XH.format(n=4), ["+5V", "GND", "ENC_A", "ENC_B"], e),
        conn("J16", "FLOAT ATO max (overfill)", XH.format(n=2), ["ATO_MAX_EXT", "GND"], e),
        conn("J15", "FLOAT ATO min", XH.format(n=2), ["ATO_MIN_EXT", "GND"], e),
        conn("J10", "DS18B20 AMBIENT", XH.format(n=3), ["+3V3", "OW3", "GND"], e),
        conn("J8", "DS18B20 HEATER1", XH.format(n=3), ["+3V3", "OW1", "GND"], e),
        conn("J9", "DS18B20 HEATER2", XH.format(n=3), ["+3V3", "OW2", "GND"], e),
        conn("J17", "TO MAINS BOARD", IDC10, MAINS_RIBBON, "edge_left", rot=0),
        conn("J12", "BUTTONS topup/filter", XH.format(n=4), ["BTN_TOPUP_EXT", "GND", "BTN_FILTER_EXT", "GND"], e),
        conn("J11", "FLOAT roller trigger", XH.format(n=2), ["FLOAT_ROLLER_EXT", "GND"], e),
        conn("J14", "FLOW SENSOR", XH.format(n=3), ["+5V", "GND", "FLOW_EXT"], e),
    ]
    W, H = 210, 98
    # Connectors sit beside the block they serve: USB-C on the top edge by the ESP32, the motor and pump outputs on the
    # top edge above their drivers, the 24 V input by its protection chain, the mains link on the left edge.
    order = {r: i for i, r in enumerate(["J17", "J18", "J20", "J4", "J5", "J2", "J1",
                                         "J10", "J8", "J9", "J11", "J15", "J16", "J12", "J14", "J13"])}
    return dict(
        name="picklereef-main", title="PickleReef V2 main board (controller + drive)",
        size=(W, H), parts=placed(P, order, {"J4": 120.0}), slot=None, jlc=True, layers=4,
        # M3 holes: four corners plus two across the middle at about 1/3 and 2/3 of the length (free space between sections)
        mounts=[(4, 4), (W - 4, 4), (4, H - 4), (W - 4, H - 4), (70, 56.5), (150, 50)],
        mount_keepout=3.6,
        regions={  # x, y, w, h (mm, board coords) [, "ordered"]; parts are shelf-packed inside
            "mcu_fixed": (0, 0, 0, 0),
            "edge_left": (2, 8, 14, 56, "ordered"), "spare": (6, 68, 12, 22),
            "usb_c": (22, 0, 14, 11), "usb": (20, 12, 24, 14),
            "esp_sup": (74, 6, 40, 26),
            "inputs": (20, 31, 92, 14), "bank": (20, 45, 92, 17, "ordered"),
            "power": (20, 69, 82, 22), "bucks": (104, 69, 52, 22),
            "out_motor": (120, 0, 56, 13, "ordered"), "out_pump": (158, 0, 30, 13, "ordered"),
            "motor_a": (120, 18, 26, 17), "motor_b": (120, 37, 26, 17), 
            "pump_fixed": (0, 0, 0, 0), "pump": (162, 35, 42, 7), "pump_pwr": (158, 43, 46, 16),
            "input": (158, 64, 50, 22), "edge_bottom": (186, H - 14, 22, 12, "ordered"),
        },
        # pre-wired stubs between paired same-net pins of the pump driver (its 0.65 mm pitch defeats the router)
        # USB-C (J20) D+/D- crossover, relative to pad A7 (pads at 0.5 mm pitch: B7 -1.0, A6 -0.5, A7 0, B6 +0.5):
        # D+ runs A6 straight down, B6 loops round and joins it; D- A7 drops to a via inside that loop and crosses on
        # B.Cu to a via at the end of B7's trunk.
        # USB-C is turned 180 deg (mouth on the top edge, pins facing into the board), so these offsets from pad A7 are the
        # mirror image of the rot-0 ones: D+ pads at -0.5 (B6) / +0.5 (A6), D- at 0 (A7) / +1.0 (B7), tracks heading down
        prewire=[dict(ref="J20", pad="A7", net="USB_DP_C",
                      paths=[("F", [(0.5, 0), (0.5, 3.55)]),
                             ("F", [(-0.5, 0), (-0.5, 0.95), (-1.01, 1.46), (-1.01, 3.55), (0.5, 3.55)])]),
                 dict(ref="J20", pad="A7", net="USB_DM_C",
                      paths=[("F", [(1.0, 0), (1.0, 3.3), (1.6, 3.9)]),
                             ("F", [(0, 0), (0, 1.35), (-0.25, 1.6), (-0.25, 2.05)]),
                             ("B", [(-0.25, 2.05), (1.6, 3.9)])],
                      vias=[(-0.25, 2.05), (1.6, 3.9)])],
        pad_labels=[("J5", "1", "+", 0, 7.0), ("J5", "2", "-", 0, 7.0),
                    ("J2", "1", "U", 0, 7.0), ("J2", "2", "V", 0, 7.0), ("J2", "3", "W", 0, 7.0),
                    ("J1", "1", "+", 0, -6.8), ("J1", "2", "-", 0, -6.8),
                    ("J18", "1", "+", 5.9, 0), ("J18", "2", "-", 5.9, 0)],
        hand_solder=["U1"],  # ESP32 module: Standard-PCBA-only at JLC, so it is fitted by hand (keeps the order on Economic)
        polarity_dots=dict(prefixes=["D", "ZD", "LED", "U", "Q", "J"], skip=["J20"]),
        # short function names printed in place of the connector reference designators
        conn_labels={"J1": ("24V IN", 1.3, 0, -2.2), "J2": ("PUMP", 1.3, 0, 2.2), "J4": ("ROLLER", 1.3, 0, 2.2), "J5": ("ATO", 1.3, 0, 2.2),
                     "J18": ("12V OUT", 1.1), "J17": ("MAINS BUS", 1.1), "J21": ("SPARE", 1.0), "J20": ("USB", 1.0),
                     "J8": ("TEMP H1", 1.0), "J9": ("TEMP H2", 1.0), "J10": ("TEMP AMB", 1.0), "J11": ("ROLLER FLT", 1.0), "J15": ("ATO MIN", 1.0),
                     "J12": ("BUTTONS", 1.0), "J13": ("ENCODER", 1.0), "J14": ("FLOW", 1.0), "J16": ("ATO MAX", 1.0)},
        # PickleReef logo (from the app's picklereeflogo.png, dark line art only) in the free space by the motor drivers;
        # nothing on the bottom silk
        logos=[dict(img="assets/picklereef-logo-silk.png", x=111.5, y=54.5, w=34)],
        solid_gnd=["U6", "U1", "J17", "J21", "J8", "J9", "J10", "J11", "J12", "J13", "J14", "J15", "J16"],
        ties=[*[t for u, l, d, ci, co in (("U2", "L1", "D2", "C17", "C2"), ("U3", "L2", "D3", "C18", "C3"))
                for t in ((u, "2", d, "1", 1.2), (d, "1", l, "1", 1.2), (ci, "1", u, "1", 1.0), (l, "2", co, "1", 1.2))],
              ("U8", "1", "2"), ("U6", "15", "16"), ("U6", "17", "18"), ("U6", "19", "20"), ("U6", "21", "22"), ("U6", "23", "24")],
        power_nets=["+24V", "+12V", "+5V", "VIN_*", "PUMP_24V_*", "BUCK12_IN", "ROLLER_M*", "ATO_M*",
                    "SW12", "SW5", "MOT_*"],
        sections=[("ESP32", ["mcu_fixed", "esp_sup"]), ("INPUT CONDITIONING", ["inputs"]),
                  ("INPUTS", ["bank"]), ("MAINS LINK", ["edge_left"]), ("POWER 12V / 5V", ["power", "bucks"]),
                  ("24V IN", ["input", "edge_bottom"]), ("USB", ["usb", "usb_c"]), ("SPARE I/O", ["spare"]),
                  ("MOTOR DRIVERS", ["motor_a", "motor_b", "out_motor"]),
                  ("PUMP", ["pump_fixed", "pump", "pump_pwr", "out_pump"])],
    )


# =========================================================================== MAINS
SLOT_X = 28.0  # centre of the mains/SELV isolation slot


def mains():
    P = []
    S = SLOT_X
    uln_in = ["GP_CMD", "SKIMMER_CMD", "HEAT_MASTER", "HEAT_SSR1", "HEAT_SSR2", None, None, None]
    uln_out = ["GP_N", "SKIMMER_N", "HEAT_MASTER_N", "HEAT_SSR1_N", "HEAT_SSR2_N", None, None, None]
    uln = [(i + 1, f"I{i + 1}", uln_in[i]) for i in range(8)] + [(9, "GND", "GND"), (10, "COM", "+12V")]
    uln += [(18 - i, f"O{i + 1}", uln_out[i]) for i in range(8)]
    P += [
        conn("J1", "FROM CONTROLLER", IDC10, MAINS_RIBBON, "fixed", at=(4.5, 38), rot=0),
        # ULN2803: sinks the coils and SSR inputs; COM to +12 V gives the relay coils their flyback clamp.
        # Its inputs have internal pull-downs, so an unplugged ribbon leaves everything off.
        ic("U5", "ULN2803A", "ULN2803", DIP.format(n=18), uln, "fixed", at=(4.5, 55.5), rot=0),
        # 12 V for the coils and SSR inputs, from drive board J18. On the left edge (rot 270: wires from the left),
        # +12 V at the top, next to K2's coil; GND below, towards the ribbon's GND pins.
        conn("J7", "12V IN", TB.format(n=2), ["+12V", "GND"], "fixed", at=(5, 16), rot=270),
    ]
    # No mains sense: the UPS on the same distribution reports mains loss.
    # Planar mains flow (no copper crossings): every channel is one row, switch -> fuse -> output terminal.
    #   J2 (top right) -> F1 -> live bus down beside the slot: K2 COM/NC -> U3 line pin -> K1 COM/NC;
    #   K1 NO = heater live -> U1, U2 line pins. K1 has no fuse of its own, so its fuse slot holds the input
    #   suppression (X2 cap C1 and MOV RV1, after F1), tapped off K1's COM, with neutral fed in from J3.
    #   Neutral runs down the back (edge side) of the output terminals.
    #   PE is not on the board: earth wires go to the case busbar.
    # Finder 40.31 at (x, y): A1 (x, y), A2 (x, y+7.5), COM (x+20, y), NC (x+16.5, y+7.5), NO (x+23.5, y+7.5).
    # NC is tied to COM's net (both are the live bus), so the bus can run through it.
    relay = lambda ref, val, coil_n, com, no, y: ic(ref, val, "Relay_SPDT", RELAY,
                                                    [("A1", "A1", "+12V"), ("A2", "A2", coil_n), ("11", "COM", com),
                                                     ("12", "NC", com), ("14", "NO", no)], "fixed", at=(S - 8, y))
    # G3MB rotated 180: pin1 at x0, pin2 x0-7.62, pin3 x0-12.7, pin4 x0-15.24, so the slot sits midway between pins 2 and 3.
    # pin 2 (next to the slot) takes the live bus, pin 1 is the switched output.
    ssr = lambda ref, val, ctl, lin, lout, y: ic(ref, val, "SSR", SSR,
                                                 [(1, "~1", lout), (2, "~2", lin), (3, "+", "+12V"), (4, "-", ctl)],
                                                 "fixed", at=(S + 10.16, y), rot=180)
    rows = {"K2": 8, "U3": 26, "K1": 40, "U1": 62, "U2": 76}
    P += [
        relay("K2", "GP OUTLET 40.31 12V", "GP_N", "AC_L", "AC_GP_SW", rows["K2"]),
        ssr("U3", "G3MB-202P DC12 SKIMMER", "SKIMMER_N", "AC_L", "AC_SK_SW", rows["U3"]),
        relay("K1", "HEATER MASTER 40.31 12V", "HEAT_MASTER_N", "AC_L", "AC_L_HEAT", rows["K1"]),
        ssr("U1", "G3MB-202P DC12 HEATER1", "HEAT_SSR1_N", "AC_L_HEAT", "AC_H1_SW", rows["U1"]),
        ssr("U2", "G3MB-202P DC12 HEATER2", "HEAT_SSR2_N", "AC_L_HEAT", "AC_H2_SW", rows["U2"]),
    ]
    # Fuses on the output side of each switch (same protection: the fuse is in series either way).
    # Schurter OGN: pads 22.5 mm apart, origin on pad 1; rot 0 puts pad 1 (from the switch) on the left.
    fx = S + 21.0
    T = fx + 37.0  # output terminal pin column
    fuse = lambda ref, val, a, b, y: F(ref, val, a, b, "fixed", fp=FUSE_MAINS, at=(fx, y))
    P += [
        F("F1", "T10A", "AC_L_IN", "AC_L", "fixed", fp=FUSE_MAINS, at=(fx + 22.5, 6.0), rot=180),
        fuse("F5", "T5A GP", "AC_GP_SW", "AC_GP_OUT", 17.5),
        fuse("F4", "T2A skimmer", "AC_SK_SW", "AC_SK_OUT", 29),
        fuse("F2", "T1A heater1", "AC_H1_SW", "AC_H1_OUT", rows["U1"]),
        fuse("F3", "T1A heater2", "AC_H2_SW", "AC_H2_OUT", rows["U2"]),
    ]
    mov = lambda ref, out, bus, y: two(ref, "S10K275", "Varistor", MOV, out, bus, "fixed", at=(S + 12.66, y + 6.5), rot=180)
    P += [
        # SSR MOVs directly under their SSR: pad1 under pin1 (output), pad2 under pin2 (live bus)
        mov("RV4", "AC_SK_SW", "AC_L", rows["U3"]),
        mov("RV2", "AC_H1_SW", "AC_L_HEAT", rows["U1"]),
        mov("RV3", "AC_H2_SW", "AC_L_HEAT", rows["U2"]),
        # Input suppression in K1's fuse slot: L pads on the left (from K1 COM), N pads on the right.
        two("C1", "100n X2 275VAC P10", "C", X2CAP, "AC_L", "AC_N", "fixed", at=(fx + 3, rows["K1"] + 1), rot=0),
        two("RV1", "S10K275", "Varistor", MOV, "AC_L", "AC_N", "fixed", at=(fx + 3, rows["K1"] + 9), rot=0),
    ]
    # Input on the top edge (rot 180: wires enter from the top; pin 1 = N on the right, towards the neutral lane).
    # Outputs on the right edge (rot 90: wires enter from the right; pin 1 = L at the bottom, pin 2 = N above it).
    out = lambda ref, val, l, ly: conn(ref, val, TB_MAINS2, [l, "AC_N"], "fixed", at=(T, ly), rot=90)
    P += [
        conn("J2", "MAINS IN N/L", TB_MAINS2, ["AC_N", "AC_L_IN"], "fixed", at=(T, 7.0), rot=180),
        out("J6", "GP OUTLET", "AC_GP_OUT", 26),
        out("J5", "SKIMMER", "AC_SK_OUT", 43),
        out("J3", "HEATER 1", "AC_H1_OUT", rows["U1"]),
        out("J4", "HEATER 2", "AC_H2_OUT", rows["U2"] + 2.5),
    ]
    H = 90
    return dict(
        name="picklereef-mains", title="PickleReef V2 mains board (240 VAC)",
        size=(T + 14, H), parts=P,
        slot=(S - 0.8, 4.0, S + 0.8, H - 4.0),  # x1, y1, x2, y2: 1.6 mm wide (1.5 mm end mill), tabs top and bottom
        gap=3.5,
        mounts=[(4, 4), (T + 10, 4), (4, H - 4), (T + 10, H - 4)],
        regions={
            "fixed": (0, 0, 0, 0),
        },
        power_nets=[],
        # The live bus is laid by hand: the autorouter keeps a flat 4 mm everywhere and will not use the lane
        # beside the slot, where the DRC allows 2.5 mm (the slot breaks the creepage path).
        stubs=bus(S, fx, T, rows),
    )

def bus(S, fx, T, rows):
    """Hand-laid copper for the mains board, as (net, start, end, width) in board coordinates.
    The autorouter keeps one flat clearance per class and will not use the lanes beside the slot,
    where the DRC allows less (the slot breaks the creepage path)."""
    k2, u3, k1, u1, u2 = (rows[k] for k in ("K2", "U3", "K1", "U1", "U2"))
    com = lambda y: (S + 12.0, y)        # relay COM
    nc = lambda y: (S + 8.5, y + 7.5)    # relay NC (tied to COM)
    no = lambda y: (S + 15.5, y + 7.5)   # relay NO
    a1 = lambda y: (S - 8.0, y)          # relay coil +
    line = lambda y: (S + 2.54, y)       # SSR pin 2 (line)
    outp = lambda y: (S + 10.16, y)      # SSR pin 1 (switched output)
    vcc = lambda y: (S - 2.54, y)        # SSR pin 3 (+12 V input)
    movb = lambda y: (S + 5.16, y + 6.5)   # MOV pad 2, under the line pin
    mova = lambda y: (S + 12.66, y + 6.5)  # MOV pad 1, under the output pin
    cl, cn = (fx + 3, k1 + 1), (fx + 13, k1 + 1)                # C1 pads: L, N
    rl, rn = (fx + 3, k1 + 9), (fx + 10.5, k1 + 9 + 1.63)       # RV1 pads: L, N
    L, H, M, V = "AC_L", "AC_L_HEAT", 2.5, 0.8
    seg = lambda net, w, *pts: [(net, pts[i], pts[i + 1], w) for i in range(len(pts) - 1)]
    return (
        # live bus: F1 -> K2 COM/NC -> U3 line -> K1 COM/NC
        seg(L, M, (fx, 6.0), com(k2), nc(k2), line(u3), movb(u3), (S + 5.16, u3 + 10), com(k1), nc(k1))
        # suppression tap: K1 COM -> C1 -> RV1; neutral from J3's N pin -> RV1 -> C1
        + seg(L, M, com(k1), cl, rl)
        + seg("AC_N", M, (T, u1 - 7.5), (rn[0] + 3, u1 - 7.5), rn, cn)
        # heater live: K1 NO -> U1 line -> U2 line
        + seg(H, M, no(k1), (S + 15.5, k1 + 14.5), (S + 5.5, k1 + 14.5), line(u1), movb(u1), line(u2), movb(u2))
        # switched outputs to their fuses (and the SSR MOVs)
        + seg("AC_GP_SW", M, no(k2), (fx, 17.5))
        + seg("AC_SK_SW", M, mova(u3), outp(u3), (fx, 29))
        + seg("AC_H1_SW", M, mova(u1), outp(u1), (fx, u1))
        + seg("AC_H1_OUT", M, (fx + 22.5, u1), (T, u1))
        + seg("AC_H2_SW", M, mova(u2), outp(u2), (fx, u2))
        # +12 V: J7 (left edge) -> K2 coil -> down the slot side -> U3, K1 coil, U1, U2 -> under U2 -> ULN COM
        + seg("+12V", V, (5, 16), (9, 12), (16, 8), a1(k2))
        + seg("+12V", V, a1(k2), (S - 2.54, k2 + 5.46), vcc(u3), (S - 2.54, k1 - 5), a1(k1),
              (S - 2.54, k1 + 5.46), vcc(u1), vcc(u2), (S - 2.54, u2 + 4), (12.12, u2 + 4), (12.12, 75.82))
        # ribbon J1 -> ULN inputs, fanned down between the ULN's pin rows (J1 at (4.5, 38), U5 pin 1 at (4.5, 55.5))
        + seg("GP_CMD", 0.5, (4.5, 48.16), (4.5, 55.5))
        + seg("SKIMMER_CMD", 0.5, (7.04, 48.16), (6.2, 50.0), (6.2, 58.04), (4.5, 58.04))
        + seg("HEAT_MASTER", 0.5, (7.04, 45.62), (8.75, 47.2), (8.75, 50.0), (7.2, 51.4), (7.2, 60.58), (4.5, 60.58))
        + seg("HEAT_SSR1", 0.5, (7.04, 43.08), (9.75, 44.6), (9.75, 50.5), (8.2, 51.9), (8.2, 63.12), (4.5, 63.12))
        + seg("HEAT_SSR2", 0.5, (7.04, 40.54), (10.75, 42.0), (10.75, 51.0), (9.2, 52.4), (9.2, 65.66), (4.5, 65.66))
    )


# ========================================================================= GYRE DRIVER BOARD (JLC)
# Two MCF8316A sensorless-FOC drivers for the two Maxspect Gyre pumps (24 V, 5-52 W each). Plugs into the main board's
# spare header J21 with a straight 14-way ribbon (same pin order on both ends); takes its own fused 24 V feed from the UPS.
# Datasheet facts (TI SLLSFI0C): VM 4.5-35 V, 8 A peak, 95 mohm HS+LS, 40-pin RGF 5x7 mm; default I2C target ID is 0x01
# (changeable via I2C_TARGET_ADDR), so channel B's SCL sits behind a tri-state buffer to give channel A a new address first.
RGF40 = "picklereef:VQFN-40-1EP_5x7mm_P0.5mm_TI-RGF0040E"
SOT23_5 = "Package_TO_SOT_SMD:SOT-23-5"
LED0805 = "LED_SMD:LED_0805_2012Metric"


def gyre_channel(s, cx, cy, vm_fuse_ref):
    """One MCF8316A channel (s = 'A' or 'B') centred on (cx, cy). Returns its parts."""
    n = lambda base: f"{base}_{s}"
    i = 1 if s == "A" else 2  # reference numbering: U1/U2, C-series offset per channel
    c0, r0 = (10 if s == "A" else 30), (10 if s == "A" else 30)
    scl = "I2C_SCL" if s == "A" else "SCL_B"
    pins = [(1, "DVDD", n("DVDD")), (2, "DGND", "GND"), (3, "FB_BK", n("BK")), (4, "GND_BK", "GND"), (5, "SW_BK", n("SW")),
            (6, "CPL", n("CPL")), (7, "CPH", n("CPH")), (8, "CP", n("CP")),
            (9, "VM", n("VM")), (10, "VM", n("VM")), (11, "VM", n("VM")), (12, "PGND", "GND"),
            (13, "OUTA", n("U")), (14, "OUTA", n("U")), (15, "PGND", "GND"), (16, "OUTB", n("V")), (17, "OUTB", n("V")),
            (18, "PGND", "GND"), (19, "OUTC", n("W")), (20, "OUTC", n("W")),
            (21, "DRVOFF", n("DRVOFF")), (22, "NC", None), (23, "NC", None), (24, "NC", None), (25, "NC", None),
            (26, "AGND", "GND"), (27, "AVDD", n("AVDD")), (28, "SPEED", n("SPD")), (29, "FG", n("FG")),
            (30, "SDA", "I2C_SDA"), (31, "SCL", scl), (32, "EXT_WD", n("WD")), (33, "EXT_CLK", n("CLK")),
            (34, "DIR", n("DIR")), (35, "BRAKE", n("BRK")), (36, "NC", None), (37, "NC", None), (38, "SOX", None),
            (39, "NC", None), (40, "nFAULT", n("FLT")), (41, "EP", "GND")]
    g, gp = f"gy{s}", f"gy{s}_pass"
    P = [
        ic(f"U{i}", "MCF8316A1VRGFR", "MCF8316A", RGF40, pins, g, at=(cx, cy), rot=0),
        # supply and charge pump, hand-placed in two columns left of the VM / CP pins (datasheet Table 8-1)
        Cs(f"C{c0}", "100n/50V", n("VM"), "GND", g, at=(cx - 5.6, cy + 2.5)),
        Cs(f"C{c0 + 1}", "1u/50V", n("CP"), n("VM"), g, at=(cx - 5.6, cy + 0.3)),
        Cs(f"C{c0 + 2}", "47n/50V", n("CPH"), n("CPL"), g, at=(cx - 5.6, cy - 1.9)),
        Cs(f"C{c0 + 3}", "1u/16V", n("DVDD"), "GND", g, at=(cx - 5.6, cy - 4.1)),
        Cs(f"C{c0 + 4}", "10u/50V", n("VM"), "GND", g, fp=C1210, at=(cx - 9.8, cy + 3.5)),
        CP(f"C{c0 + 5}", "100u 50V", n("VM"), "GND", g, fp=CP8, at=(cx - 10.0, cy + 10.5)),
        Cs(f"C{c0 + 6}", "1u/16V", n("AVDD"), "GND", g, at=(cx + 5.6, cy + 0.0)),
        # buck (inductor mode, output unused: the pin still needs its L and C), datasheet Table 8-1 / Fig 7-2
        ic(f"L{i}", "47uH", "Inductor", L_SMALL, [(1, "1", n("SW")), (2, "2", n("BK"))], g, at=(cx - 15.0, cy - 5.5), rot=0),
        Cs(f"C{c0 + 7}", "22u/10V", n("BK"), "GND", g, at=(cx - 9.8, cy - 0.5)),
        # tie-offs from the pin table: BRAKE low and DIR high through 10 k, DRVOFF low, EXT_WD / EXT_CLK low
        Rs(f"R{r0}", "10k", n("BRK"), "GND", gp), Rs(f"R{r0 + 1}", "10k", n("DIR"), n("AVDD"), gp),
        Rs(f"R{r0 + 2}", "10k", n("DRVOFF"), "GND", gp), Rs(f"R{r0 + 3}", "10k", n("WD"), "GND", gp),
        Rs(f"R{r0 + 4}", "10k", n("CLK"), "GND", gp),
        # tach: open-drain FG pulled up to the host's 3V3, then 1 k / 1 n like the main board's pump tach
        Rs(f"R{r0 + 5}", "4k7", n("FG"), "+3V3", gp), Rs(f"R{r0 + 6}", "1k", n("FG"), f"FG_{s}_H", gp),
        Cs(f"C{c0 + 8}", "1n", f"FG_{s}_H", "GND", gp),
        # speed: ESP32 PWM (or leave the pin idle and command the speed over I2C), 100 k pull-down so it never floats
        Rs(f"R{r0 + 7}", "1k", f"PWM_{s}_H", n("SPD"), gp), Rs(f"R{r0 + 8}", "100k", n("SPD"), "GND", gp),
        # fault LED: nFAULT is open drain, so the pull-up to AVDD and the LED + 1 k both light it when it is pulled low
        Rs(f"R{r0 + 9}", "5k1", n("FLT"), n("AVDD"), gp), Rs(f"R{r0 + 10}", "1k", n("AVDD"), n("LEDA"), gp),
        ic(f"LED{i}", f"FAULT {s}", "LED", LED0805, [(1, "K", n("FLT")), (2, "A", n("LEDA"))], gp),
        F(f"F{i + 1}", "T3.15A", "+24V", n("VM"), "fuses", fp=FUSE_LV),
        conn(f"J{i + 2}", f"GYRE {s} MOTOR U/V/W", TB.format(n=3), [n("U"), n("V"), n("W")], f"motor{s}", rot=0),
    ]
    return P


def gyre_board():
    P = []
    # 24 V input, same chain as the main board: fuse, reverse-polarity P-FET, bulk cap, TVS. Own feed from the UPS.
    P += [
        F("F1", "T6.3A main", "VIN_F1", "VIN_RAW", "input"),
        ic("Q1", "IRF4905 (rev. polarity)", "PMOS", TO220, [(1, "G", "Q1_G"), (2, "D", "VIN_F1"), (3, "S", "+24V")], "input"),
        D("ZD1", "BZT52C15 15V", "+24V", "Q1_G", "input", fp=SOD123),
        Rs("R1", "100k", "Q1_G", "GND", "input"),
        CP("C1", "470u 50V", "+24V", "GND", "input", fp=CP10),
        D("D1", "SMBJ28A TVS", "+24V", "GND", "input", fp=SMB_D),
        conn("J1", "24V IN (UPS)", TB.format(n=2), ["VIN_RAW", "GND"], "edge_bottom", rot=0),
    ]
    # host header: same pin order as the main board's J21, so one straight ribbon joins them. Only IO8/9/11/44 (no
    # strapping pins) carry the speed and tach signals; IO3 (JTAG-source strap, must be low at reset) is the channel-B
    # I2C enable with a pull-down; IO45/46 stay unconnected.
    P += [conn("J2", "FROM MAIN J21 (straight ribbon)", HDR2.format(n=7),
               ["+3V3", "GND", None, "GND", "I2C_SDA", "I2C_SCL", "PWM_A_H", "PWM_B_H", "FG_A_H", None, None, "FG_B_H",
                "GYRE_B_EN", "GND"], "host", rot=90)]
    P += [
        ic("U3", "SN74LVC1G126DBVR", "BUF", SOT23_5, [(1, "OE", "GYRE_B_EN"), (2, "A", "I2C_SCL"), (3, "GND", "GND"),
                                                      (4, "Y", "SCL_B"), (5, "VCC", "+3V3")], "logic"),
        Cs("C2", "100n", "+3V3", "GND", "logic"),
        Rs("R2", "100k", "GYRE_B_EN", "GND", "logic"), Rs("R3", "4k7", "SCL_B", "+3V3", "logic"),
    ]
    cx_a, cx_b = 58, 102
    P += gyre_channel("A", cx_a, 34, "F2")
    P += gyre_channel("B", cx_b, 34, "F3")
    W, H = 126, 70
    return dict(
        name="picklereef-gyre", title="PickleReef V2 Gyre driver board (2x MCF8316A)",
        size=(W, H), parts=P, slot=None, jlc=True, layers=4,
        mounts=[(4, 4), (W - 4, 4), (4, H - 4), (W - 4, H - 4)],
        mount_keepout=3.6,
        regions={
            "gyA_fixed": (0, 0, 0, 0), "gyB_fixed": (0, 0, 0, 0),
            "input": (2, 12, 30, 42), "edge_bottom": (9, H - 14, 20, 12, "ordered"),
            "host": (62, 2, 20, 8), "logic": (84, 2, 30, 10),
            "motorA": (cx_a - 6, H - 14, 22, 12, "ordered"), "motorB": (cx_b - 6, H - 14, 22, 12, "ordered"),
            "fuses": (34, 14, 80, 10),
            "gyA": (0, 0, 0, 0), "gyB": (0, 0, 0, 0),
            "gyA_pass": (68, 25, 12, 32), "gyB_pass": (110, 25, 14, 32),
        },
        solid_gnd=["U1", "U2"],
        power_nets=["+24V", "VIN_*", "VM_*", "U_?", "V_?", "W_?", "SW_*"],
        sections=[("INPUT", ["input", "edge_bottom"]), ("HOST", ["host", "logic"]),
                  ("GYRE A", ["gyA", "gyA_pass"]), ("GYRE B", ["gyB", "gyB_pass"]), ("FUSES", ["fuses"])],
        pad_labels=[("J1", "1", "+", 0, -6.8), ("J1", "2", "-", 0, -6.8)]
        + [(j, str(k + 1), ch, 0, -6.8) for j in ("J3", "J4") for k, ch in enumerate("UVW")],
        conn_labels={"J1": ("24V IN", 1.3, 0, -2.2), "J2": ("MAIN J21", 1.0), "J3": ("GYRE A", 1.3, 0, -2.2),
                     "J4": ("GYRE B", 1.3, 0, -2.2)},
        polarity_dots=dict(prefixes=["D", "ZD", "LED", "U", "Q", "J"], skip=[]),
    )


# ========================================================================= ONE BOARD (main + Gyre + mains, JLC)
# main_board() + gyre_channel() x2 + mains() composed into one 4-layer board. Nothing in the three source boards is
# changed: this function copies and moves their parts.
#   ref map:  main board refs unchanged;  Gyre refs +100 (U1 -> U101, C10 -> C110, J3 -> J103, F2 -> F102 ...);
#             mains refs +200 (K1 -> K201, U5 -> U205, J2 -> J202, F1 -> F201 ...).
#   dropped:  main J17 (mains ribbon) and J18 (12 V to mains), mains J1 / J7 (their ends), the Gyre board's own 24 V
#             input chain (F1 Q1 ZD1 R1 C1 D1 J1) and host header J2: the main board's input chain feeds everything.
#   merged nets: GND +3V3 +5V +24V +12V I2C_SDA I2C_SCL and the five mains command nets (same names on both sides).
#   Gyre signals use the main board's spare GPIOs directly (nets renamed to SP_IOnn); J21 keeps only the pins left.
MAINS_OX, MAINS_OY = 110.0, 0.0


def _renum(part, offset, netmap=None):
    import re
    m = re.match(r"([A-Za-z]+)(\d+)$", part.ref)
    part.ref = f"{m.group(1)}{int(m.group(2)) + offset}"
    if netmap:
        part.pins = [(n, nm, netmap.get(net, net)) for n, nm, net in part.pins]
    return part


def _shift(part, dx, dy):
    if part.at is not None:
        part.at = (part.at[0] + dx, part.at[1] + dy)
    return part


ONE_DRU = """(version 1)

# PickleReef V2 one-board design: main + Gyre drivers + 240 V mains section on one JLC 4-layer board.
# Net classes come from the project file: MAINS = AC_*, MAINS_SIG = ACS_*.
# Mains copper is on the outer layers only; the mains zone has rule areas that keep every inner-layer pour, track
# and via out, and the outer-layer GND pours out (MAINS_KEEPOUT_*). Refs: mains parts are K2xx / U20x / F20x.

(rule "Mains track width"
  (condition "A.NetClass == 'MAINS'")
  (constraint track_width (min 2.5mm)))

(rule "Mains signal track width"
  (condition "A.NetClass == 'MAINS_SIG'")
  (constraint track_width (min 0.8mm)))

(rule "Mains between nets"
  (condition "A.NetClass == 'MAINS*' && B.NetClass == 'MAINS*' && A.Net != B.Net")
  (constraint clearance (min 3mm))
  (constraint creepage (min 3mm)))

# Mains to anything low-voltage that has a net: 6 mm air, 8 mm creepage.
(rule "Mains to SELV"
  (condition "A.NetClass == 'MAINS*' && B.NetClass != 'MAINS*' && B.NetName != ''")
  (constraint clearance (min 6mm))
  (constraint creepage (min 8mm)))

# Across the milled slot (rule area SLOT_MARGIN) the slot supplies the creepage, as on the standalone mains board.
(rule "Mains to SELV across the slot"
  (condition "A.NetClass == 'MAINS*' && B.NetClass != 'MAINS*' && B.NetName != '' && A.intersectsArea('SLOT_MARGIN') && B.intersectsArea('SLOT_MARGIN')")
  (constraint clearance (min 2.5mm))
  (constraint creepage (min 8mm)))

(rule "Mains to board edge"
  (condition "A.NetClass == 'MAINS*'")
  (constraint edge_clearance (min 3mm)))

# Relays (K2xx) and SSR / opto (U20x) carry their own rated input-to-output spacing.
(rule "Slot-bridging relays"
  (condition "A.NetClass == 'MAINS*' && B.NetClass != 'MAINS*' && B.NetName != '' && A.memberOfFootprint('K2*') && B.memberOfFootprint('K2*')")
  (constraint clearance (min 2mm))
  (constraint creepage (min 2mm)))

(rule "Slot-bridging SSR"
  (condition "A.NetClass == 'MAINS*' && B.NetClass != 'MAINS*' && B.NetName != '' && A.memberOfFootprint('U20?') && B.memberOfFootprint('U20?')")
  (constraint clearance (min 2mm))
  (constraint creepage (min 2mm)))

(rule "Slot-bridging parts near slot"
  (condition "A.memberOfFootprint('K2*') || A.memberOfFootprint('U20?')")
  (constraint edge_clearance (min 0.3mm)))

(rule "Slot margin"
  (condition "A.intersectsArea('SLOT_MARGIN')")
  (constraint edge_clearance (min 0.3mm)))

(rule "Opto input pair"
  (condition "A.NetClass == 'MAINS_SIG' && B.NetClass == 'MAINS_SIG'")
  (constraint clearance (min 0.4mm))
  (constraint creepage (min 0.4mm)))
"""


def one_board():
    """Function-grouped layout (210 x 164):
         top left   logic (ESP32, USB-C at the far corner from mains, input conditioning, JST sensor bank), J21 spare
         top right  mains block (inlet on the top edge, outlets on the right edge, slot, keep-outs), 12 V taken from the buck
         left col   12 V buck, 5 V buck, 24 V input chain (J1 bottom edge); pump driver; roller / ATO H-bridges
         right low  Gyre A and B with their fuses and SCL buffer above; every DC output terminal on the bottom edge."""
    mb, nb = main_board(), mains()
    W, H = 210, 156
    ox, oy = MAINS_OX, MAINS_OY
    gy_net = {"PWM_A_H": "SP_IO9", "PWM_B_H": "SP_IO11", "FG_A_H": "SP_IO44", "FG_B_H": "SP_IO8", "GYRE_B_EN": "SP_IO3"}
    used = set(gy_net.values())
    group_shift = {"mcu_fixed": (-14, 0), "usb_c": (-14, 0), "power": (-17, 0), "bucks": (-49, 0),
                   "pump_fixed": (-155, 84)}
    parts = []
    for p in mb["parts"]:
        if p.ref in ("J17", "J18"):
            continue
        if p.ref == "J21":
            p.pins = [(n, nm, None if net in used else net) for n, nm, net in p.pins]
        if p.group in group_shift:
            _shift(p, *group_shift[p.group])
        if p.ref == "F3":  # the 12 V buck's fuse joins the 24 V input chain
            p.at, p.group = None, "input"
        parts.append(p)
    # ---- Gyre channels: connectors on the bottom edge, bulk caps under the chips
    ax, bx, cy = 128, 176, 125
    gy = gyre_channel("A", ax, cy, "F2") + gyre_channel("B", bx, cy, "F3")
    gy += [
        ic("U3", "SN74LVC1G126DBVR", "BUF", SOT23_5, [(1, "OE", "GYRE_B_EN"), (2, "A", "I2C_SCL"), (3, "GND", "GND"),
                                                      (4, "Y", "SCL_B"), (5, "VCC", "+3V3")], "logic"),
        Cs("C2", "100n", "+3V3", "GND", "logic"),
        Rs("R2", "100k", "GYRE_B_EN", "GND", "logic"), Rs("R3", "4k7", "SCL_B", "+3V3", "logic"),
    ]
    parts += [_renum(p, 100, gy_net) for p in gy]
    # ---- mains block at the top-right corner, exactly as on the standalone board
    for p in nb["parts"]:
        if p.ref in ("J1", "J7"):
            continue
        _shift(p, ox, oy)
        parts.append(_renum(p, 200))
    ribbon = {"GP_CMD", "SKIMMER_CMD", "HEAT_MASTER", "HEAT_SSR1", "HEAT_SSR2"}
    stubs = []
    for net, a, b, w in nb["stubs"]:
        if net in ribbon:
            continue
        if net == "+12V" and (a, b) in (((5, 16), (9, 12)), ((9, 12), (16, 8)), ((16, 8), (20, 8))):
            continue
        stubs.append((net, (a[0] + ox, a[1] + oy), (b[0] + ox, b[1] + oy), w))
    sx1, sy1, sx2, sy2 = nb["slot"]
    slot = (sx1 + ox, sy1 + oy, sx2 + ox, sy2 + oy)
    mw, mh = nb["size"]
    mounts = [(4, 4), (56, 56.5), (4, H - 4), (112, H - 4), (W - 4, H - 4)] + [(mx + ox, my + oy) for mx, my in nb["mounts"]]
    regions = dict(mb["regions"])
    regions.update({
        "usb": (6, 12, 24, 14), "usb_c": (8, 0, 14, 11), "esp_sup": (60, 6, 40, 26),
        "inputs": (6, 31, 92, 14), "bank": (6, 45, 92, 17, "ordered"),
        "spare": (92, 43, 14, 20),
        "input": (52, 97, 52, 24), "edge_bottom": (97, H - 14, 12, 12, "ordered"),
        "pump": (4, 119, 42, 7), "pump_pwr": (4, 128, 44, 16), "out_pump": (50, H - 14, 20, 12, "ordered"),
        "out_motor": (72, H - 14, 24, 12, "ordered"),
        "motor_a": (56, 125, 26, 17), "motor_b": (82, 125, 26, 17),
        "fixed": (0, 0, 0, 0), "gyA": (0, 0, 0, 0), "gyB": (0, 0, 0, 0),
        "fuses": (110, 94, 96, 9), "logic": (112, 105, 60, 9),
        "gyA_pass": (ax + 9, cy - 9, 12, 24), "gyB_pass": (bx + 9, cy - 9, 12, 24),
        "motorA": (ax - 6, H - 14, 22, 12, "ordered"), "motorB": (bx - 6, H - 14, 22, 12, "ordered"),
    })
    sol = [r for r in mb["solid_gnd"] if r != "J17"] + ["U101", "U102"]
    sections = [("ESP32", ["mcu_fixed", "esp_sup"]), ("INPUT CONDITIONING", ["inputs"]), ("INPUTS", ["bank"]),
                ("USB", ["usb", "usb_c"]), ("SPARE I/O", ["spare"]),
                ("12V BUCK", ["power"]), ("5V BUCK", ["bucks"]), ("24V INPUT", ["input"]),
                ("PUMP", ["pump_fixed", "pump", "pump_pwr"]), ("ROLLER / ATO", ["motor_a", "motor_b"]),
                ("GYRE A", ["gyA", "gyA_pass"]), ("GYRE B", ["gyB", "gyB_pass"]), ("GYRE FEED", ["fuses", "logic"]),
                ("MAINS 240V", ["fixed"])]
    pad_labels = [t for t in mb["pad_labels"] if t[0] != "J18"] + \
        [(j, str(k + 1), ch, 0, -6.8) for j in ("J103", "J104") for k, ch in enumerate("UVW")]
    labels = {k: v for k, v in mb["conn_labels"].items() if k not in ("J17", "J18")}
    labels.update({"J103": ("GYRE A", 1.3, 0, -2.2), "J104": ("GYRE B", 1.3, 0, -2.2)})
    keep = [(slot[2], 0, ox + mw, oy + mh)]
    return dict(
        name="picklereef-one", title="PickleReef V2 one-board",
        size=(W, H), parts=placed(parts, {r: i for i, r in enumerate(["J4", "J5", "J2", "J1"])}, {}),
        slot=slot, slot_label_y=3, title_pos=(30, 148), mains_keepouts=keep, mains_classes=True, dru=ONE_DRU,
        jlc=True, layers=4, mounts=mounts, mount_keepout=3.6, regions=regions,
        prewire=mb["prewire"], pad_labels=pad_labels, hand_solder=mb["hand_solder"], polarity_dots=mb["polarity_dots"],
        conn_labels=labels, logos=[], solid_gnd=sol, ties=mb["ties"], stubs=stubs,
        power_nets=mb["power_nets"] + ["VM_?", "U_?", "V_?", "W_?", "SW_?"], sections=sections,
    )
