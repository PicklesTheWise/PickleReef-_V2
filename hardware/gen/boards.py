"""PickleReef V2: the netlist and placement data for both boards (control board with the drives, mains board).

This file is the single source of truth. Run build.py with KiCad's Python and the board name to regenerate one board
(without a name it rebuilds both and overwrites their routed PCBs):
    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/build.py picklereef-control

Pin maps come from docs/io-budget.md. Change that file and this one together.
"""

# ---------------------------------------------------------------- footprints
R1206 = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal"  # 1/4 W through-hole
C1206 = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"  # ceramic disc
LED1206 = "LED_THT:LED_D3.0mm"
LED_RA = "LED_THT:LED_D3.0mm_Horizontal_O3.81mm_Z2.0mm"   # right-angle 3 mm, through a panel (mains board)
R0204 = "Resistor_THT:R_Axial_DIN0204_L3.6mm_D1.6mm_P7.62mm_Horizontal"  # mini 1/4 W
R1W = "Resistor_THT:R_Axial_DIN0414_L11.9mm_D4.5mm_P15.24mm_Horizontal"
SHUNT = "Resistor_THT:R_Axial_DIN0617_L17.0mm_D6.0mm_P20.32mm_Horizontal"
CP10 = "Capacitor_THT:CP_Radial_D10.0mm_P5.00mm"
CP8 = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
DO35 = "Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal"
DO201 = "Diode_THT:D_DO-201AD_P15.24mm_Horizontal"
SMB = "Diode_THT:D_DO-15_P10.16mm_Horizontal"  # P6KE36A TVS
TO220 = "Package_TO_SOT_THT:TO-220-3_Vertical"
TO92 = "Package_TO_SOT_THT:TO-92_Inline_Wide"  # 2.54 mm pitch: legs bent out, CNC friendly
FUSE_LV = "Fuse:Fuseholder_Clip-5x20mm_Littelfuse_111_Inline_P20.00x5.00mm_D1.05mm_Horizontal"
FUSE_BLADE = "Fuse:Fuseholder_Blade_Mini_Keystone_3568"  # mini blade (ATM, 32 V DC rated) PCB holder
FUSE_MAINS = "Fuse:Fuseholder_Cylinder-5x20mm_Schurter_0031_8201_Horizontal_Open"  # OGN + snap-on cover
TB = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-{n}-5.08_1x0{n}_P5.08mm_Horizontal"
TB35_3 = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_PT-1,5-3-3.5-H_1x03_P3.50mm_Horizontal"
TB_MAINS = "TerminalBlock_MetzConnect:TerminalBlock_MetzConnect_Type175_RT02703HBLC_1x03_P7.50mm_Horizontal"
# Front panel bond: 6.3 mm (250 series) vertical PCB quick-connect tab, TE 63849-1 (two solder legs, 5.08 mm). The lead
# carries a crimped, fully insulated 6.3 mm receptacle, so the earth does not rely on solder alone.
PANEL_PE = "picklereef:FASTON_250_PCB_Tab_Vertical"
PE_PAD = (66.0, 29.75)  # mains board: halfway between the F1 and F5 holders (board mm)
TB_MAINS2 = "TerminalBlock_MetzConnect:TerminalBlock_MetzConnect_Type175_RT02702HBLC_1x02_P7.50mm_Horizontal"
XH = "Connector_JST:JST_XH_B{n}B-XH-A_1x0{n}_P2.50mm_Vertical"
# rear-edge pluggable headers (plug in from the rear panel): Phoenix MSTBA 5.08 mm for 24 V and the motor phases,
# MC 1,5 3.5 mm for everything else. One header can carry several plugs side by side (an n-way plug is n x pitch wide)
MSTBA = "Connector_Phoenix_MSTB:PhoenixContact_MSTBA_2,5_{n}-G-5,08_1x0{n}_P5.08mm_Horizontal"
REAR_PASS = 2.77   # rear-strip plug faces pushed through the 2.5 mm rear wall, flush with its outside (see control_board)
SMKDS = "picklereef:PhoenixContact_SMKDS_2,5_2-5,08_1x02_P5.08mm_45deg"   # 1705469: 45 deg screw entry, wires on +y
MC35 = "Connector_Phoenix_MC:PhoenixContact_MC_1,5_{n}-G-3.5_1x0{n}_P3.50mm_Horizontal"
MCD = "picklereef:PhoenixContact_MCD_1,5_{n}-G1-3,81_2x{n}_P3.81mm_Horizontal"   # two-level: upper 1..n, lower n+1..2n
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
SSR = "picklereef:SSR_Omron_G3MB-202P"
OPTO_W2 = "Package_DIP:DIP-8_W10.16mm"   # LTV-824M, the dual version (U6: MAINS LED + MAINS_OK)
OPTO_W = "Package_DIP:DIP-4_W10.16mm"   # 400 mil (M option) leads: 8 mm creepage across the body, straddles the slot
R_SENSE = "Resistor_THT:R_Axial_DIN0309_L9.0mm_D3.2mm_P12.70mm_Horizontal"   # VR37 (0.5 W, 3.5 kV) mains sense
LED_RA3 = "picklereef:LED_D3.0mm-3_Horizontal_O3.81mm_Z2.0mm"   # right-angle 3 mm bicolour (see fp_led3.py)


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


def LED(ref, value, k, a, group, fp=LED1206, **kw):
    return two(ref, value, "LED", fp, k, a, group, names=("K", "A"), **kw)


def F(ref, value, n1, n2, group, fp=FUSE_LV, **kw):
    return two(ref, value, "Fuse", fp, n1, n2, group, **kw)


def conn(ref, value, fp, nets, group, **kw):
    pins = [(str(i + 1), str(i + 1), n) for i, n in enumerate(nets)]
    return Part(ref, value, f"Conn_{len(nets)}", fp, pins, group, **kw)


def ic(ref, value, symbol, fp, pinmap, group, **kw):
    """pinmap: list of (number, name, net)."""
    return Part(ref, value, symbol, fp, [(str(n), nm, net) for n, nm, net in pinmap], group, **kw)


# Control board J17 <-> mains board J1: one latched, keyed Molex Micro-Fit 3.0 8-way lead (43025-0800 receptacle at
# each end, crimped straight through: pin n to pin n). It carries the 12 V for the relay coils and SSR inputs and the
# five logic-level (3.3 V) commands into the mains board's ULN2803, whose input pull-downs leave every output off
# with the lead unplugged. +12V (pin 1) and its GND return (pin 5) share one column; the second GND (pin 8) sits
# in the other row beside the SSR commands.
MF8 = "Connector_Molex:Molex_Micro-Fit_3.0_43045-0812_2x04_P3.00mm_Vertical"
# pin 8: MAINS_OK back from the mains board (its opto U6 pulls it to pin 5 GND while there is mains after F1)
MAINS_LINK = ["+12V", "GP_CMD", "SKIMMER_CMD", "HEAT_MASTER", "GND", "HEAT_SSR1", "HEAT_SSR2", "MAINS_OK"]


def placed(P, order, xmin):
    """Sort parts so edge connectors keep their order, and attach each one's minimum x."""
    return [setattr(q, "xmin", xmin.get(q.ref)) or q for q in sorted(P, key=lambda q: order.get(q.ref, 0))]


# ======================================================================= CONTROL BOARD (JLC)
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
C0402 = "Capacitor_SMD:C_0402_1005Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"
NETTIE = "NetTie:NetTie-2_SMD_Pad2.0mm"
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
TACT_SIDE = "Button_Switch_SMD:SW_Push_1P1T-MP_NO_Horizontal_Alps_SKRTLAE010"  # side push, JLC C110293
WS2812 = "LED_THT:LED_D5.0mm-4_RGB_Wide_Pins"  # WS2812D-F5 5 mm through-hole addressable LED


def Rs(ref, value, n1, n2, group, **kw):
    return R(ref, value, n1, n2, group, fp=R0805, **kw)


def Cs(ref, value, n1, n2, group, **kw):
    kw.setdefault("fp", C0805)
    return C(ref, value, n1, n2, group, **kw)


def pump_block(PX, PY, fixed, pwr, small, outg, conn_rot=180):
    """Return-pump driver, shared by the control board (old layout, one-board) and the drive board: DRV10987S
    sensorless 3-phase driver + INA226 on its supply, fuse, shunt, speed trimpot, tach filter, U/V/W terminal.
    (PX, PY) = driver centre; fixed / pwr / small / outg = placement groups. The I2C pull-ups are not included."""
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
    g = small
    P = [
        F("F2", "T(pump)", "+24V", "PUMP_24V_F", pwr),
        two("RS1", "5mR 1% 2W 2512 shunt", "R", R2512, "PUMP_24V_F", "PUMP_24V_OUT", pwr),
        # INA226: IN+ on the supply side of the shunt, IN- and VBUS on the load side; A0/A1 to GND = address 0x40.
        ic("U10", "INA226AIDGSR", "INA226", MSOP10,
           [(1, "A1", "GND"), (2, "A0", "GND"), (3, "ALERT", None), (4, "SDA", "I2C_SDA"), (5, "SCL", "I2C_SCL"),
            (6, "VS", "+3V3"), (7, "GND", "GND"), (8, "VBUS", "INA_INN"), (9, "IN-", "INA_INN"),
            (10, "IN+", "INA_INP")], pwr),
        Rs("R47", "10R", "PUMP_24V_F", "INA_INP", pwr), Rs("R48", "10R", "PUMP_24V_OUT", "INA_INN", pwr),
        Cs("C27", "100n", "INA_INP", "INA_INN", pwr), Cs("C26", "100n", "+3V3", "GND", pwr),
        # hand-placed round the driver: support caps in a column beside their pins (left side, pins 1-9), the buck
        # inductor next to SW, 24 V decoupling right at VCC (pins 23/24, top right); the phases leave to the right.
        ic("U6", "DRV10987SPWPR", "DRV10987", HTSSOP24, drv, fixed, at=(PX, PY), rot=0),
        Cs("C11", "10u/50V", "PUMP_24V_OUT", "GND", fixed, fp=C1210, at=(PX + 2.5, PY - 6.3), rot=0),
        CP("C34", "100u 50V", "PUMP_24V_OUT", "GND", fixed, fp=CP8, at=(PX + 10.5 - 1.75, PY - 8), rot=0),
        Cs("C12", "100n/50V", "DRV_VCP", "PUMP_24V_OUT", fixed, at=(PX - 8.0, PY - 3.6)),
        Cs("C35", "10n/50V", "DRV_CPP", "DRV_CPN", fixed, at=(PX - 8.0, PY - 1.0)),
        ic("L3", "47uH 1.15A", "Inductor", L_SMALL, [(1, "1", "DRV_SW"), (2, "2", "DRV_5V")], fixed,
           at=(PX - 14.0, PY + 0.3), rot=180),
        Cs("C36", "10u/10V", "DRV_5V", "GND", fixed, at=(PX - 8.0, PY + 1.6)),
        Cs("C37", "1u", "DRV_1V8", "GND", fixed, at=(PX - 8.0, PY + 4.2)),
        Cs("C38", "1u", "DRV_3V3", "GND", fixed, at=(PX - 8.0, PY + 6.8)),
        Rs("R37", "4k7", "PUMP_FG", "DRV_3V3", g), Rs("R38", "1k", "PUMP_FG", "PUMP_TACH", g),
        Cs("C39", "1n", "PUMP_TACH", "GND", g),
        # speed command: trimpot level (from the driver's own 3V3) via 100k, ESP32 PWM via 10k + 1u smoothing
        ic("RV1", "10k fallback speed", "Trimpot", TRIM, [(1, "1", "DRV_3V3"), (2, "W", "SV_FB"), (3, "3", "GND")], g),
        Rs("R34", "100k", "SV_FB", "PUMP_SPEED", g), Rs("R35", "10k", "PUMP_PWM", "PUMP_SPEED", g),
        Cs("C33", "1u", "PUMP_SPEED", "GND", g),
        conn("J2", "PUMP MOTOR U/V/W", TB.format(n=3), ["MOT_U", "MOT_V", "MOT_W"], outg, rot=conn_rot),
    ]
    return P


def control_base(with_pump=True, link=True):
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
    drive_link = (not with_pump) and link  # J21 is the ribbon to a separate drive board
    if drive_link:  # IO45 / IO46 (strap pins) are not brought out any more
        esp = [(n, nm, None if net == "SP_IO45" else net) for n, nm, net in esp]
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
        D("D1", "P6KE36A TVS", "+24V", "GND", "input", fp=SMB),
        # Phoenix MKDS horizontal: the wire entry is on the footprint's +y side, so on the bottom edge rot 0, top edge
        # rot 180, left edge rot 270 puts the openings facing out of the board
        conn("J1", "24V IN (UPS) (1 = -, 2 = +)", SMKDS, ["GND", "VIN_RAW"], "edge_bottom", rot=0),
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
    ]
    # ---- spare I/O for future boards: every free ESP32 pin plus I2C and power on one 2x7 header (IO3/IO45/IO46 are strapping pins)
    # Without the pump on this board, J21 is the link to the drive board and carries PUMP_PWM / PUMP_TACH on the two
    # strap-pin positions (IO45 / IO46 go unconnected).
    p45, p46 = ("PUMP_PWM", "PUMP_TACH") if drive_link else ("SP_IO45", "SP_IO46")
    p5v = "SP_IO46" if drive_link else "+5V"  # drive-board link: pin 3 is GYRE_P_EN (IO46) instead of +5V
    P += [conn("J21", "DRIVE BOARD LINK" if drive_link else "SPARE I/O (IO3/45/46 = strap pins)", HDR2.format(n=7),
               ["+3V3", "GND", p5v, "GND", "I2C_SDA", "I2C_SCL", "SP_IO9", "SP_IO11", "SP_IO44", p45,
                p46, "SP_IO8", "SP_IO3", "GND"], "spare")]
    # ---- pump driver: on this board only in the old layout; the new layout has it on the drive board
    if with_pump:
        P += pump_block(173, 26, "pump_fixed", "pump_pwr", "pump", "out_pump")
        P += [Rs("R2", "4k7", "I2C_SDA", "+3V3", "pump_pwr"), Rs("R3", "4k7", "I2C_SCL", "+3V3", "pump_pwr")]
    else:
        P += [Rs("R2", "4k7", "I2C_SDA", "+3V3", "inputs"), Rs("R3", "4k7", "I2C_SCL", "+3V3", "inputs")]
    # ---- motors: H-bridge modules (DRV8871 input pull-downs keep both motors coasting with the DevKit in reset)
    P += [
        # DRV8871DDA H-bridges (datasheet: 0.1 uF + bulk on VM; RILIM sets the current limit, ITRIP = 64 kV / RILIM,
        # so 22k = about 2.9 A for the roller; the ATO's 47k = about 1.4 A, as its 4.8 W pump draws 0.4 A and a lower
        # limit keeps a stalled pump from loading the 3 A 12 V buck). Input pull-downs inside keep both motors
        # coasting with the module in reset.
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
        Rs("R46", "47k", "ILIM_A", "GND", "motor_b"), Cs("C24", "100n", "+12V", "GND", "motor_b"),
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
        conn("J17", "TO MAINS BOARD (Micro-Fit 3.0 43045-0812)", MF8, MAINS_LINK, "edge_left", rot=270),
        conn("J12", "BUTTONS topup/filter", XH.format(n=4), ["BTN_TOPUP_EXT", "GND", "BTN_FILTER_EXT", "GND"], e),
        conn("J11", "FLOAT roller trigger", XH.format(n=2), ["FLOAT_ROLLER_EXT", "GND"], e),
        conn("J14", "FLOW SENSOR", XH.format(n=3), ["+5V", "GND", "FLOW_EXT"], e),
    ]
    W, H = 210, 98
    # Connectors sit beside the block they serve: USB-C on the top edge by the ESP32, the motor and pump outputs on the
    # top edge above their drivers, the 24 V input by its protection chain, the mains link on the left edge.
    order = {r: i for i, r in enumerate(["J17", "J20", "J4", "J5", "J2", "J1",
                                         "J10", "J8", "J9", "J11", "J15", "J16", "J12", "J14", "J13"])}
    bd = dict(
        name="picklereef-control", title="PickleReef V2 control board",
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
                    ("J1", "1", "-", 0, -6.8), ("J1", "2", "+", 0, -6.8)],
        hand_solder=["U1"],  # ESP32 module: Standard-PCBA-only at JLC, so it is fitted by hand (keeps the order on Economic)
        polarity_dots=dict(prefixes=["D", "ZD", "LED", "U", "Q", "J"], skip=["J20"]),
        # short function names printed in place of the connector reference designators
        conn_labels={"J1": ("24V IN", 1.3, 0, -2.2), "J2": ("PUMP", 1.3, 0, 2.2), "J4": ("ROLLER", 1.3, 0, 2.2), "J5": ("ATO", 1.3, 0, 2.2),
                     "J17": ("MAINS LINK", 1.1), "J21": ("SPARE", 1.0), "J20": ("USB", 1.0),
                     "J8": ("TEMP H1", 1.0), "J9": ("TEMP H2", 1.0), "J10": ("TEMP AMB", 1.0), "J11": ("ROLLER FLT", 1.0), "J15": ("ATO MIN", 1.0),
                     "J12": ("MENU KNOB", 1.0), "J13": ("ROLLER ENC", 1.0), "J14": ("FLOW", 1.0), "J16": ("ATO MAX", 1.0)},
        # PickleReef logo (from the app's picklereeflogo.png, dark line art only) in the free space by the motor drivers;
        # nothing on the bottom silk
        logos=[dict(img="assets/picklereef-logo-silk.png", x=111.5, y=54.5, w=34)],
        solid_gnd=["U6", "U1", "J17", "J21", "J8", "J9", "J10", "J11", "J12", "J13", "J14", "J15", "J16"],
        ties=[*[t for u, l, d, ci, co in (("U2", "L1", "D2", "C17", "C2"), ("U3", "L2", "D3", "C18", "C3"))
                for t in ((u, "2", d, "1", 1.2), (d, "1", l, "1", 1.2), (ci, "1", u, "1", 1.0), (l, "2", co, "1", 1.2))],
              ("U8", "1", "2"), ("U6", "15", "16"), ("U6", "17", "18"), ("U6", "19", "20"), ("U6", "21", "22"), ("U6", "23", "24")],
        power_nets=["+24V", "+12V", "+5V", "VIN_*", "PUMP_24V_*", "BUCK12_IN", "ROLLER_M?", "ATO_M?",   # M1 / M2 only: not ATO_MIN / ATO_MAX
                    "SW12", "SW5", "MOT_*"],
        sections=[("ESP32", ["mcu_fixed", "esp_sup"]), ("INPUT CONDITIONING", ["inputs"]),
                  ("INPUTS", ["bank"]), ("MAINS LINK", ["edge_left"]), ("POWER 12V / 5V", ["power", "bucks"]),
                  ("24V IN", ["input", "edge_bottom"]), ("USB", ["usb", "usb_c"]), ("SPARE I/O", ["spare"]),
                  ("MOTOR DRIVERS", ["motor_a", "motor_b", "out_motor"]),
                  ("PUMP", ["pump_fixed", "pump", "pump_pwr", "out_pump"])],
    )
    if not with_pump:  # the pump driver lives on the drive board: drop everything that names it
        bd["pad_labels"] = [t for t in bd["pad_labels"] if t[0] != "J2"]
        bd["conn_labels"] = {k: v for k, v in bd["conn_labels"].items() if k != "J2"}
        bd["solid_gnd"] = [r for r in bd["solid_gnd"] if r != "U6"]
        bd["ties"] = [t for t in bd["ties"] if t[0] != "U6"]
        bd["sections"] = [t for t in bd["sections"] if t[0] != "PUMP"]
        if drive_link:
            bd["conn_labels"]["J21"] = ("DRIVE LINK", 1.0)
            bd["sections"] = [("DRIVE LINK" if t[0] == "SPARE I/O" else t[0], t[1]) for t in bd["sections"]]
    return bd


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
        # J1, the Micro-Fit mains link from control board J17 (12 V plus the five commands), beside the divider-wall
        # edge (board y = 0), turned 90 deg clockwise (rot 270) so the lead leaves square to the wall: pins 1-4 run
        # away from the wall (+y), the second row and the latch towards the front edge; centred in the space between the front edge, the slot and K2.
        conn("J1", "FROM CONTROLLER (Micro-Fit 3.0 43045-0812)", MF8, MAINS_LINK, "fixed", at=(15.5, 12.3), rot=270),
        # ULN2803: sinks the coils and SSR inputs; COM to +12 V gives the relay coils their flyback clamp.
        # Its inputs have internal pull-downs, so an unplugged mains link leaves everything off.
        ic("U5", "ULN2803A", "ULN2803", DIP.format(n=18), uln, "fixed", at=(4.5, 55.5), rot=0),
    ]
    # No mains sense: the UPS on the same distribution reports mains loss.
    # Planar mains flow (no copper crossings): every channel is one row, switch -> fuse -> output terminal.
    #   J2 (top right) -> F1 -> live bus down beside the slot: K2 COM/NC -> U3 line pin -> K1 COM/NC;
    #   K1 NO = heater live -> U1, U2 line pins. K1 has no fuse of its own, so its fuse slot holds the input
    #   suppression (X2 cap C1 and MOV RV1, after F1), tapped off K1's COM, with neutral fed in from J3.
    #   Neutral runs down the back (edge side) of the output terminals on the top layer; PE runs the same lane on
    #   the bottom layer, from every terminal's PE pin, and out to J8 (the front panel's bond lead).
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
    # Every terminal sits on the rear edge straight in front of its powerCON on the case's back wall (32 mm pitch):
    # TC are the terminal centres along the board's y (in, GP, skimmer, heater 1, heater 2), YF the matching L pins
    # (pin 1, the lower one). Each channel's fuse runs straight into its L pin, and the switches sit up beside them.
    TC = [10, 42, 74, 106, 138]
    YF = [c + 3.75 for c in TC]
    rows = {"K2": YF[1] - 9.5, "U3": YF[2] - 5, "K1": YF[3] - 22, "U1": YF[3], "U2": YF[4]}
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
        F("F1", "T10A", "AC_L_IN", "AC_L", "fixed", fp=FUSE_MAINS, at=(fx + 22.5, YF[0]), rot=180),
        fuse("F5", "T5A GP", "AC_GP_SW", "AC_GP_OUT", YF[1]),
        fuse("F4", "T2A skimmer", "AC_SK_SW", "AC_SK_OUT", YF[2]),
        fuse("F2", "T1A heater1", "AC_H1_SW", "AC_H1_OUT", rows["U1"]),
        fuse("F3", "T1A heater2", "AC_H2_SW", "AC_H2_OUT", rows["U2"]),
    ]
    mov = lambda ref, out, bus, y: two(ref, "S10K275", "Varistor", MOV, out, bus, "fixed", at=(S + 12.66, y + 6.5), rot=180)
    P += [
        # The skimmer SSR's MOV directly under it: pad1 under pin1 (output), pad2 under pin2 (live bus). It takes the
        # pump motor's turn-off kick. The heater SSRs switch resistive loads, so they have none: a line surge across an
        # off SSR is the same one RV1 already clamps (same S10K275), and the lane under them holds the fuse-sense optos.
        mov("RV4", "AC_SK_SW", "AC_L", rows["U3"]),
        # Input suppression in K1's fuse slot: L pads on the left (from K1 COM), N pads on the right.
        two("C1", "100n X2 275VAC P10", "C", X2CAP, "AC_L", "AC_N", "fixed", at=(fx + 3, rows["K1"] + 1), rot=0),
        two("RV1", "S10K275", "Varistor", MOV, "AC_L", "AC_N", "fixed", at=(fx + 3, rows["K1"] + 9), rot=0),
        # X2 bleed (EN 60335-1 cl. 22.5): 1 Mohm across C1 takes the inlet pins below 34 V in about 0.3 s (120 nF
        # worst case), 53 mW. A VR25 is rated 1.6 kV, so one part carries the full mains; if it ever shorted, F1 blows.
        # It sits in the gap between C1 and RV1, pad 1 on the L tap, pad 2 on the N branch.
        R("R7", "1M VR25 1.6kV", "AC_L", "AC_N", "fixed", fp=R1206, rot=0, at=(fx + 3, rows["K1"] + 5.65)),
    ]
    # All five terminals on the right (rear) edge, wires entering from the powerCONs (rot 90: pin 1 = PE at the
    # bottom, pin 2 = L, pin 3 = N above it). L and N keep their rows; PE is one pitch further down.
    out = lambda ref, val, l, ly: conn(ref, val, TB_MAINS, ["AC_PE", l, "AC_N"], "fixed", at=(T, ly + 7.5), rot=90)
    P += [
        out("J2", "MAINS IN", "AC_L_IN", YF[0]),
        out("J6", "GP OUTLET", "AC_GP_OUT", YF[1]),
        out("J5", "SKIMMER", "AC_SK_OUT", YF[2]),
        out("J3", "HEATER 1", "AC_H1_OUT", YF[3]),
        out("J4", "HEATER 2", "AC_H2_OUT", YF[4]),
        # Front panel bond: a 1.5 mm2 green/yellow lead crimped onto this tab runs to the panel's M4 earth stud. It
        # sits as far forward as PE gets without crossing the live bus (in the clear patch between F1 and F5, fed
        # from J2's PE).
        conn("J8", "PANEL EARTH TE 63849-1", PANEL_PE, ["AC_PE"], "fixed", at=PE_PAD, rot=90),
    ]
    # Channel indicators on the SELV strip, below the ULN: one bicolour LED per channel (common cathode on the ULN
    # output, so nothing lights unless the channel is commanded). Green: the anode via 4k7 to +12 V, about 2 mA.
    # Red: blown fuse. An AC-input opto across each channel's fuse sees nothing while the fuse is whole (no voltage
    # across it); once it blows with the channel on, the load pulls the far side to N and the opto's transistor
    # steers the LED current from the green anode into the red one (lower forward voltage: red, or red-orange).
    # MAINS (D6) is the exception: see ind below. The heater master has no fuse of its own and no LED.
    # The board's x = 0 edge sits 1.5 mm behind the front panel, so the LEDs are right-angle (3 mm, 3 leads, offset
    # 3.81, axis 2 mm up), pointing out over the edge through 3.1 mm holes in the panel: pins at x = 4.67 (rot 270:
    # red anode at y, cathode y + 2.54, green anode y + 5.08), the dome over the middle lead, 4.5 mm past the edge.
    # R pad 1 (green anode) at x = 8.5 in line with the green lead, pad 2 (+12 V) at 16.12. Rows every 12 mm (see LED_Y).
    # Seen from the front the lowest y is on the left (the board's y runs to the viewer's right), so the panel reads
    # MAINS, 12V, HT1, HT2, SKM, ACC (the GP outlet). The heater master has no LED.
    # MAINS: green through U6 (across L after F1 and N) as a series switch, its 4k7 (R1) to the opto's collector and
    # the emitter on the green anode (LTV-824's CTR, 50 % min, passes at least 1.2 mA). Red has its own 4k7 (R18) from
    # +12 V, shorted to GND by Q1 (2N3904) whose base hangs off the green anode through 10k (R19): green lit (about
    # 2 V there) turns Q1 on and the red off; no mains (F1 open, or an outage with the UPS holding 12 V up) turns Q1
    # off and the LED red. A plain opto can't steer it to red: red's lower forward voltage wins. 12V is plain green.
    ind = [("MAINS", "GND", "U6"), ("12V", "GND", None), ("HT1", "HEAT_SSR1_N", "U9"),
           ("HT2", "HEAT_SSR2_N", "U10"), ("SKM", "SKIMMER_N", "U8"), ("ACC", "GP_N", "U7")]
    series = {"U6"}
    # 12 mm pitch (room to engrave a label beside each hole in the front panel), from just under the ULN to just above
    # the front-right mounting hole H3
    LED_Y = [79.5 + 12.0 * i for i in range(6)]
    labels, refs, opto_out = [], {}, {}
    for i, (lab, k, u) in enumerate(ind):
        y = LED_Y[i]
        g, r = f"LED{i + 1}_G", (f"LED{i + 1}_R" if u else None)
        c = f"LED{i + 1}_C" if u in series else None   # the 4k7's end on the opto collector
        P += [ic(f"D{i + 1}", "LED 3mm bicolour R/G CC", "LED_RG", LED_RA3, [(1, "RA", r), (2, "K", k), (3, "GA", g)],
                 "fixed", at=(4.67, y), rot=270),
              R(f"R{i + 1}", "4k7", c or g, "+12V", "fixed", fp=R0204, rot=0, at=(8.5, y + 5.08))]
        if u:
            opto_out[u] = (c, g) if c else (g, r)   # (collector, emitter)
        # channel name, LED and resistor references side by side in the gap above the resistor (read with the front
        # at the top, to its left)
        labels.append((f"R{i + 1}", "2", lab, 10.0 - 16.12, -3.08, 1.0))
        refs[f"R{i + 1}"] = (14.6, y + 2.0, 1.0)
        refs[f"D{i + 1}"] = (7.2, y + 2.54, 1.0)
    # MAINS red (see above): Q1 and R19 side by side in the gap under the MAINS row, R18 in the gap under the 12V row
    gap = lambda i: LED_Y[i] + 9.1   # midway between row i's resistor and row i + 1's LED
    P += [ic("Q1", "2N3904", "NPN", TO92, [(1, "E", "GND"), (2, "B", "Q1_B"), (3, "C", "LED1_R")],
             "fixed", at=(1.3, gap(0)), rot=0),
          R("R19", "10k", "LED1_G", "Q1_B", "fixed", fp=R0204, rot=0, at=(8.5, gap(0))),
          R("R18", "4k7", "LED1_R", "+12V", "fixed", fp=R0204, rot=0, at=(8.5, gap(1)))]
    refs |= {"Q1": (3.84, gap(0), 0.8), "R19": (12.31, gap(0), 0.8), "R18": (12.31, gap(1), 0.8)}   # no room beside: on the body
    # Fuse sense: opto U (LTV-814 AC input, 400 mil M leads) straddling the slot, input across the fuse through two
    # 47k VR37 (one in each leg, so one shorted resistor still limits it: 2.5 mA, 0.28 W each, and only while the
    # fuse is open). The optos sit where the live bus swings away from the slot (above K2's row, between K2 and U3,
    # between U1 and U2); the resistors sit in the open cells between the fuse rows and their sense tracks pass under
    # the live bus on the bottom layer (the bus is top-only there).
    # opto(ref, y): pin 2 (input) at (S + 5.08, y), pin 1 at y + 2.54; pin 3 (E) and 4 (C) on the SELV side.
    def opto(ref, y, a, b):
        c, e = opto_out[ref]
        return ic(ref, "LTV-814AM", "Opto_AC", OPTO_W, [(1, "AC1", b), (2, "AC2", a), (3, "E", e), (4, "C", c)],
                  "fixed", at=(S + 5.08, y + 2.54), rot=180)
    sense = lambda ref, acs, ac, x, y: R(ref, "47k VR37 0.5W", acs, ac, "fixed", fp=R_SENSE, rot=0, at=(x, y))
    xg, xh = S + 16.5, S + 16.9      # sense resistors' ACS pads, 3 mm clear of the bus beside them
    P += [
        # mains present: across L (after F1) and N. A dual opto (LTV-824M, DIP-8 wide) with its two inputs in series
        # on the one 47k pair: channel 1 (pins 7 / 8) switches the MAINS LED, channel 2 (5 / 6) pulls MAINS_OK (J1
        # pin 8) to GND for the controller. Rot 180 at (S + 5.08, 17.62): pins 1-4 down the mains side from y 17.62
        # to 10.0, pins 8-5 opposite them.
        ic("U6", "LTV-824M", "Opto_AC_Dual", OPTO_W2,
           [(1, "AC1", "ACS_MN_B"), (2, "AC2", "ACS_MN_M"), (3, "AC3", "ACS_MN_M"), (4, "AC4", "ACS_MN_A"),
            (5, "E2", "GND"), (6, "C2", "MAINS_OK"), (7, "E1", opto_out["U6"][1]), (8, "C1", opto_out["U6"][0])],
           "fixed", at=(S + 5.08, 17.62), rot=180),
        sense("R9", "ACS_MN_A", "AC_N", fx + 6, 5.0),             # along the top edge, over to J2's N pin
        sense("R8", "ACS_MN_B", "AC_L", S + 6.2, 21.5),           # pad 2 on the bus, just below F1's holder
        opto("U7", 49.5, "ACS_GP_A", "ACS_GP_B"),
        opto("U8", 57.0, "ACS_SK_B", "ACS_SK_A"),
        sense("R10", "ACS_GP_A", "AC_GP_SW", xg, 52.9), sense("R11", "ACS_GP_B", "AC_GP_OUT", xg, 58.5),
        sense("R13", "ACS_SK_B", "AC_SK_OUT", xg, 64.1), sense("R12", "ACS_SK_A", "AC_SK_SW", xg, 69.7),
        opto("U9", 121.0, "ACS_H1_A", "ACS_H1_B"),
        opto("U10", 128.2, "ACS_H2_B", "ACS_H2_A"),
        sense("R14", "ACS_H1_A", "AC_H1_SW", xh, 116.7), sense("R15", "ACS_H1_B", "AC_H1_OUT", xh, 122.3),
        sense("R17", "ACS_H2_B", "AC_H2_OUT", xh, 129.2), sense("R16", "ACS_H2_A", "AC_H2_SW", xh, 134.8),
    ]
    sense_refs = {"U6": (20.6, 13.81), "U7": (20.6, 50.77), "U8": (20.6, 58.27), "U9": (20.6, 122.27),
                  "U10": (20.6, 129.47)}
    # sense resistor references just past their mains pad (below them, read with the front at the top)
    sense_refs |= {r: (x + 14.9, y) for r, x, y in (("R10", xg, 52.9), ("R11", xg, 58.5),
                   ("R13", xg, 64.1), ("R12", xg, 69.7), ("R14", xh, 116.7), ("R15", xh, 122.3), ("R17", xh, 129.2),
                   ("R16", xh, 134.8))}
    sense_refs["R9"] = (fx + 3.8, 5.0)
    sense_refs["R8"] = (S + 12.5, 24.6)   # below its body (DANGER runs up its left end)
    refs |= {k: (x, y, 1.0) for k, (x, y) in sense_refs.items()}
    H = TC[-1] + 16
    stubs = bus(S, fx, T, rows, YF)
    return dict(
        name="picklereef-mains", title="PickleReef V2 mains board (240 VAC)",
        size=(T + 14, H), parts=P,
        # Made by JLC/PCBWay: 2 layers, 2 oz copper, mask and silk. The routed slot is 1.6 mm wide.
        jlc=True, layers=2, mains_classes=True, signal_track=0.4, signal_clearance=0.3, via=(0.9, 0.45),
        slot=(S - 0.8, 4.0, S + 0.8, H - 4.0),  # x1, y1, x2, y2: 1.6 mm wide, uncut top and bottom
        gap=3.5,
        # All silk reads upright with the front panel (the x = 0 edge) at the top: every text at 90 deg, so its
        # length runs along y. "Above" a part means towards x = 0, "beside" it means along y.
        silk_angle=90, silk_angle_b=90,
        slot_label_y=26.6, slot_label_dx=3.7, slot_label_size=1.2,  # SELV / DANGER either side of the slot, below U6
        slot_label_selv=(24.5, 26.6),
        # rear holes pulled in past J2 and J4 (between the fuse and the terminal), clear of the N / PE lanes
        mounts=[(4, 4), (T - 11, 4), (4, H - 4), (T - 9.5, H - 4)],
        regions={
            "fixed": (0, 0, 0, 0),
        },
        power_nets=[],
        pad_labels=labels,
        # References clear of the bodies: the relays' and the ULN's above / below them on the SELV side, the SSRs' and
        # MOVs' below them in the lane before the fuses, the fuses' at their ends, C1 / R7 / RV1 in a column on their
        # right, J8's above the tab.
        ref_pos=refs | {
            "K2": (16.0, 40.0, 1.0), "K1": (16.0, 91.5, 1.0), "U5": (15.0, 65.65, 1.0),
            "U3": (45.0, rows["U3"], 1.0), "U1": (45.0, rows["U1"], 1.0), "U2": (45.0, rows["U2"], 1.0),
            "RV4": (45.0, rows["U3"] + 6.5, 1.0),
            "F1": (fx + 11.25, YF[0] + 6.65, 1.0), "F5": (fx + 11.25, YF[1] - 6.55, 1.0),
            # F4 / F3 on their holders' far side: the sense resistors' references sit at the near side
            "F4": (fx + 11.25, YF[2] + 6.55, 1.0), "F2": (fx + 11.25, rows["U1"] - 6.55, 1.0),
            "F3": (fx + 11.25, rows["U2"] + 6.55, 1.0),
            "C1": (65.3, rows["K1"] + 1, 1.0), "R7": (65.3, rows["K1"] + 5.65, 1.0),
            "RV1": (65.3, rows["K1"] + 9.85, 1.0),
            "J8": (66.0, PE_PAD[1] - 6.3, 1.0),
        },
        conn_labels={"J1": ("MAINS LINK", 1.2, -12.2, 0)},   # on J1's front side (U6 sits on its other side)
        # Logo up the front edge between J1 and the ULN, the title along the rear strip behind the terminals.
        logos=[dict(img="assets/picklereef-logo-silk.png", x=2.0, y=26.75, w=26, rot=90)],
        title_pos=(T + 11.6, 77.0),
        # Fuse ratings beside each holder (EN 60335-1 cl. 7: marked at the holder), in the lane between the holder
        # and the terminal letters, and L / N / E at every terminal pin.
        top_silk=[("T10A H 250V", T - 11.1, YF[0] + 0.75, 1.2)]
        + [(r, T - 11.1, y, 1.2) for r, y in
           (("T5A 250V", YF[1]), ("T2A 250V", YF[2]), ("T1A 250V", rows["U1"]), ("T1A 250V", rows["U2"]))]
        # (J4's E sits left of the rear mounting hole)
        + [(t, T - (12.9 if (t, y) == ("E", YF[4]) else 8.7), y + d, 1.5)
           for y in YF for t, d in (("E", 7.5), ("L", 0.0), ("N", -7.5))],
        # The solder side carries the 240 V copper too: warnings in the open lanes between the fuse rows.
        bottom_silk=[("DANGER 240VAC", fx + 11, y, 1.5) for y in (61.75, 125.75)] + [("DANGER 240VAC", fx + 6, 29.75, 1.5),
                     ("SELV 12V", 10, 88, 1.5)],
        # The live bus is laid by hand: the autorouter keeps a flat 4 mm everywhere and will not use the lane
        # beside the slot, where the DRC allows 2.5 mm (the slot breaks the creepage path).
        # Every 240 V track is laid on both layers (same path, joined at the THT pads at each end): with 2 oz
        # copper that is four times the copper of the old 1 oz single-sided board, for the 10 A input.
        # (stubs that name a layer -- N on top, PE on the bottom, so the two lanes share the rear strip -- stay put)
        stubs=stubs + [s + ("F",) for s in stubs if len(s) == 4 and s[0].startswith("AC_")],
    )

def bus(S, fx, T, rows, yf):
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
    bl, bn = (fx + 3, k1 + 5.65), (fx + 13.16, k1 + 5.65)       # R7 (X2 bleed) pads: L, N
    L, H, M, V = "AC_L", "AC_L_HEAT", 2.5, 0.8
    LW, SW, LX = 6.0, 5.5, T + 7.6       # rear N / PE lanes: width, stub width, centre line
    seg = lambda net, w, *pts: [(net, pts[i], pts[i + 1], w) for i in range(len(pts) - 1)]
    top = lambda segs: [s + ("F",) for s in segs]   # top layer only: the fuse-sense tracks pass under on the bottom
    acs = lambda net, *pts: seg(net, 0.8, *pts)       # opto input (mA), bottom layer
    return (
        # live bus: F1 -> K2 COM/NC -> U3 line -> K1 COM/NC. Between K2 and U3 it swings out to x = S + 10.8, clear of
        # the GP and skimmer sense optos (U7, U8) at the slot, and runs on the top layer only (SK + heaters, 4 A max).
        seg(L, M, (fx, yf[0]), com(k2), nc(k2))
        + top(seg(L, M, nc(k2), (S + 10.8, k2 + 11.55), (S + 10.8, u3 - 11.25), line(u3)))
        + seg(L, M, line(u3), movb(u3), (S + 5.16, u3 + 10), com(k1), nc(k1))
        # mains in: J2's L pin straight into F1
        + seg("AC_L_IN", M, (fx + 22.5, yf[0]), (T, yf[0]))
        # suppression tap: K1 COM -> C1 -> RV1; neutral from J3's N pin -> RV1 -> C1
        + seg(L, M, com(k1), cl, bl, rl)
        + seg("AC_N", M, (T, u1 - 7.5), (rn[0] + 3, u1 - 7.5), rn, bn, cn)
        # heater live: K1 NO -> U1 line -> U2 line. Below U1 it swings out to x = S + 11.8 round the heater sense optos
        # (U9, U10), top layer only (heater 2, 1 A).
        + seg(H, M, no(k1), (S + 15.5, k1 + 14.5), (S + 5.5, k1 + 14.5), line(u1))
        + top(seg(H, M, line(u1), (S + 2.54, u1 + 4.75), (S + 11.8, u1 + 7.75), (S + 11.8, u2 - 8.25),
                  (S + 3.2, u2 - 3.25), line(u2)))
        # switched outputs to their fuses (and the SSR MOVs)
        + seg("AC_GP_SW", M, no(k2), (fx, yf[1]))
        + seg("AC_SK_SW", M, mova(u3), outp(u3), (fx, yf[2]))
        + seg("AC_H1_SW", M, outp(u1), (fx, u1))
        + seg("AC_H2_SW", M, outp(u2), (fx, u2))
        # Neutral lane behind the terminals (between their pins and the rear edge), top layer only, with PE under it
        # on the bottom. Both are 6 mm (5.5 mm stubs): 2 oz, about 30 C rise at the 25 A earth-continuity test
        # (IEC 60335-1 27.5) and at 10 A neutral it barely warms. x = T + 7.6 keeps 3 mm from the L / N / PE pads
        # and 3 mm from the rear edge.
        + [s + ("F",) for s in seg("AC_N", LW, (LX, yf[0] - 7.5), (LX, yf[4] - 7.5))]
        + [seg("AC_N", SW, (T, y - 7.5), (LX, y - 7.5))[0] + ("F",) for y in yf]
        # PE: lane and a stub to every PE pin. J4's PE sits 4.75 mm from the edge, so its last leg is a narrower
        # 8 mm diagonal (short, between the wide lane and the pad: it stays cool at the test current).
        + [s + ("B",) for s in seg("AC_PE", LW, (LX, yf[0] + 7.5), (LX, yf[4] + 4.25))]
        + [seg("AC_PE", SW, (T, y + 7.5), (LX, y + 7.5))[0] + ("B",) for y in yf[:4]]
        + [seg("AC_PE", 3.2, (LX, yf[4] + 4.25), (T, yf[4] + 7.5))[0] + ("B",)]
        # J2's PE also feeds the front panel bond tab J8, full width
        + [s + ("B",) for s in seg("AC_PE", LW, (T, yf[0] + 7.5), (T - 7, PE_PAD[1]), PE_PAD)]
        # each fuse straight into its terminal's L pin
        + [seg(n, M, (fx + 22.5, y), (T, y))[0] for n, y in
           (("AC_GP_OUT", yf[1]), ("AC_SK_OUT", yf[2]), ("AC_H1_OUT", yf[3]), ("AC_H2_OUT", yf[4]))]
        # Fuse sense (see mains()): each resistor's mains pad to its fuse pad (doubled like all 240 V copper), its ACS
        # pad to the opto under the bus on the bottom layer. xg / xh: the resistors' ACS pads; + 12.7 the mains pads.
        # R9 to J2's N pin, under mounting hole H2 (75, 4; nylon hardware) and 3 mm clear of F1's input pad and track
        + seg("AC_N", M, (fx + 18.7, 5.0), (fx + 21.7, 8.0), (T - 6.0, 8.0), (T, yf[0] - 7.5))
        + seg(L, M, (S + 18.9, 21.5), (fx, yf[0]))
        + acs("ACS_MN_A", (fx + 6, 5.0), (S + 8.0, 5.0), (S + 5.08, 7.92), (S + 5.08, 10.0))
        + acs("ACS_MN_B", (S + 6.2, 21.5), (S + 5.08, 17.62))
        + acs("ACS_MN_M", (S + 5.08, 15.08), (S + 5.08, 12.54))   # U6's two inputs in series
        + seg("AC_GP_SW", M, (S + 29.2, 52.9), (fx + 4, 49.0), (fx, yf[1]))
        + seg("AC_GP_OUT", M, (S + 29.2, 58.5), (fx + 20, 58.5), (fx + 22.5, 56.0), (fx + 22.5, yf[1]))
        + seg("AC_SK_OUT", M, (S + 29.2, 64.1), (fx + 20, 64.1), (fx + 22.5, 66.6), (fx + 22.5, yf[2]))
        + seg("AC_SK_SW", M, (S + 29.2, 69.7), (fx + 3, 74.0), (fx, yf[2]))
        + acs("ACS_GP_A", (S + 16.5, 52.9), (S + 12.0, 49.5), (S + 5.08, 49.5))
        + acs("ACS_GP_B", (S + 16.5, 58.5), (S + 12.5, 52.04), (S + 5.08, 52.04))
        + acs("ACS_SK_B", (S + 16.5, 64.1), (S + 13.5, 62.1), (S + 10.0, 57.0), (S + 5.08, 57.0))
        + acs("ACS_SK_A", (S + 16.5, 69.7), (S + 9.0, 61.2), (S + 5.08, 59.54))
        + seg("AC_H1_SW", M, (S + 29.6, 116.7), (fx + 3, u1 + 1.25), (fx, u1))
        + seg("AC_H1_OUT", M, (S + 29.6, 122.3), (fx + 19, 122.3), (fx + 22.5, 118.8), (fx + 22.5, u1))
        + seg("AC_H2_OUT", M, (S + 29.6, 129.2), (fx + 19, 129.2), (fx + 22.5, 132.7), (fx + 22.5, u2))
        + seg("AC_H2_SW", M, (S + 29.6, 134.8), (fx + 3, 138.5), (fx, u2))
        + acs("ACS_H1_A", (S + 16.9, 116.7), (S + 13.0, 121.0), (S + 5.08, 121.0))
        + acs("ACS_H1_B", (S + 16.9, 122.3), (S + 14.5, 123.54), (S + 5.08, 123.54))
        + acs("ACS_H2_B", (S + 16.9, 129.2), (S + 15.9, 128.2), (S + 5.08, 128.2))
        + acs("ACS_H2_A", (S + 16.9, 134.8), (S + 13.0, 130.74), (S + 5.08, 130.74))
        # +12 V: K2 coil -> down the slot side -> U3, K1 coil, U1, U2 -> under U2 -> ULN COM (J1 to K2 is routed)
        + seg("+12V", V, a1(k2), (S - 2.54, k2 + 5.46), vcc(u3), (S - 2.54, k1 - 5), a1(k1),
              (S - 2.54, k1 + 5.46), vcc(u1), vcc(u2), (S - 2.54, u2 + 4), (12.12, u2 + 4), (12.12, 75.82))
    )


# ========================================================================= BRUSHLESS DRIVE BLOCKS (JLC)
# One block per motor (Gyre A, Gyre B, return pump), placed on the control board by control_board(): MCF8316D sensorless-FOC
# driver, INA226 on its supply, fuse, shunt and terminal. Every channel is sized for an 80 W pump at 24 V (3.3 A running,
# 8 A peak): the Gyres take 5-52 W, the return pump (MDP-3500 today, 28 W) can grow to an MDP-10000 class 80 W pump.
TSSOP16 = "Package_SO:TSSOP-16_4.4x5mm_P0.65mm"
TSSOP24 = "Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm"
VQFN40 = "picklereef:TI_VQFN-40-1EP_5x7mm_P0.5mm_EP3.7x5.7mm_ThermalVias"   # MCF8316D RGF, see fp_rgf40.py
# spare header J21 (2 x 8): odd pins along the bottom row, even pins along the top. Pins 13-16 are IO expander
# P10-P13 (slow I/O: 100 k pull-up inside the TCA9555, read or written over I2C)
SPARE_HDR = ["+3V3", "GND", "+5V", "GND", "SDA_X", "SCL_X", "SP_IO16", "GND", "SP_IO48", "SP_IO46", "SP_IO45", "SP_IO2",
             "EXP_P10", "EXP_P11", "EXP_P12", "EXP_P13"]
# (IO38 / IO47, once on pins 7 / 8, are the menu knob's S1 / S2 now. Pins 7 and 12 carry IO16 and IO2, freed when the
# outlet relay and the roller direction moved to the expander; one 3V3, one 5V and three GND remain.)
LED0805 = "LED_SMD:LED_0805_2012Metric"


def gyre_channel_c(s, cx, cy):
    """One motor channel, identical for the pumps A, B and P (return pump): fuse -> shunt (INA226 current monitor) ->
    MCF8316D (VQFN-40 RGF, 7 x 5 mm, 0.5 mm pitch; TI SLLSFX9A) -> 3-way motor terminal. (cx, cy) = chip centre.
    8 A peak, 95 mohm H+L. Pins 1-12 down the left side (supplies, charge pump, VM 9-11, PGND 12), the outputs along
    the bottom (OUTA 13/14, PGND 15, OUTB 16/17, PGND 18, OUTC 19/20), logic up the right side and along the top.
    PGND is the board ground: the PGND pins tie straight into the exposed pad, whose 15 vias drop into the In1 plane
    (one solid ground, datasheet 10.5.1). Parts keep the same refs per channel: A = U1 / C10.. / R10.., B = U2 /
    C30.. / R30.., P = U4 / C50.. / R50.. (the INA226s are U11 / U12 / U13)."""
    n = lambda base: f"{base}_{s}"
    i = {"A": 1, "B": 2, "P": 3}[s]
    c0 = r0 = {"A": 10, "B": 30, "P": 50}[s]
    uref = {"A": "U1", "B": "U2", "P": "U4"}[s]
    ina = {"A": "U11", "B": "U12", "P": "U13"}[s]
    scl = {"A": "I2C_SCL", "B": "SCL_B", "P": "SCL_P"}[s]        # B and P sit behind enable buffers (same default address)
    a1, a0 = {"A": ("GND", "+3V3"), "B": ("+3V3", "GND"), "P": ("GND", "GND")}[s]   # INA226 0x41 / 0x44 / 0x40
    pins = [(1, "DVDD", n("DVDD")), (2, "DGND", "GND"), (3, "FB_BK", n("BK")), (4, "GND_BK", "GND"),
            (5, "SW_BK", n("SW")), (6, "CPL", n("CPL")), (7, "CPH", n("CPH")), (8, "CP", n("CP")),
            (9, "VM", n("VM")), (10, "VM", n("VM")), (11, "VM", n("VM")), (12, "PGND", "GND"),
            (13, "OUTA", n("U")), (14, "OUTA", n("U")), (15, "PGND", "GND"), (16, "OUTB", n("V")),
            (17, "OUTB", n("V")), (18, "PGND", "GND"), (19, "OUTC", n("W")), (20, "OUTC", n("W")),
            (21, "DRVOFF", "GND"), (22, "NC", "GND"), (23, "NC", "GND"), (24, "NC", "GND"), (25, "NC", "GND"),
            (26, "AGND", "GND"), (27, "AVDD", n("AVDD")), (28, "SPEED", n("SPD")), (29, "FG", n("FG")),
            (30, "SDA", "I2C_SDA"), (31, "SCL", scl), (32, "EXT_WD", "GND"), (33, "EXT_CLK", "GND"),
            (34, "DIR", "GND"), (35, "BRAKE", "GND"), (36, "DACOUT1", None), (37, "DACOUT2", None),
            (38, "SOX", None), (39, "ALARM", None), (40, "nFAULT", n("FLT")), (41, "EP", "GND")]
    g, gp, gw = f"gy{s}", f"gy{s}_pass", f"pwr{s}"
    P = [
        ic(uref, "MCF8316DVRGFR", "MCF8316D", VQFN40, pins, g, at=(cx, cy), rot=0),
        # supply and charge pump parts (pin functions table, SLLSFX9A section 5): placed by control_board()
        Cs(f"C{c0 + 3}", "1u/16V", n("DVDD"), "GND", g, fp=C0402),
        Cs(f"C{c0 + 7}", "22u/10V", n("BK"), "GND", g, fp=C0603),
        Cs(f"C{c0 + 2}", "47n/50V", n("CPH"), n("CPL"), g, fp=C0402),      # rated >= 2 x VM
        Cs(f"C{c0 + 1}", "1u/25V", n("CP"), n("VM"), g, fp=C0402),
        # VM bypass: 100 n at the pins, two 10 u ceramics (they take the PWM ripple, ~1.7 A rms at 80 W) and a low-ESR
        # bulk can, all on the VM copper zone (control_board) with their grounds dropped straight into the plane
        Cs(f"C{c0}", "100n/50V", n("VM"), "GND", g, fp=C0402),
        Cs(f"C{c0 + 4}", "10u/50V", n("VM"), "GND", g, fp=C1210),
        Cs(f"C{c0 + 11}", "10u/50V", n("VM"), "GND", g, fp=C1210),
        CP(f"C{c0 + 5}", "220u 50V low-ESR", n("VM"), "GND", g, fp=CP10),
        Cs(f"C{c0 + 6}", "1u/16V", n("AVDD"), "GND", g, at=(cx + 6.0, cy + 1.0)),
        # buck (inductor mode, output unused: the pin still needs its L and C): 47 uH / 22 uF
        ic(f"L{i}", "47uH", "Inductor", L_SMALL, [(1, "1", n("SW")), (2, "2", n("BK"))], g),
        # unused inputs (DRVOFF, EXT_WD, EXT_CLK, DIR, BRAKE) tie straight into the exposed pad (pin functions table:
        # "connect to AGND directly"); SPEED has its own 1 Mohm pull-down, so the motor stays off until commanded.
        # Kept: the 1 k in the PWM line (no back-feed into an unpowered chip), external FG / nFAULT pull-ups (the
        # internal ones need an EEPROM bit and a power cycle), the FG filter and the fault LED.
        Rs(f"R{r0 + 5}", "4k7", n("FG"), "+3V3", gp), Rs(f"R{r0 + 6}", "1k", n("FG"), f"FG_{s}_H", gp),
        Cs(f"C{c0 + 8}", "1n", f"FG_{s}_H", "GND", gp),
        Rs(f"R{r0 + 7}", "1k", f"PWM_{s}_H", n("SPD"), gp),
        Rs(f"R{r0 + 9}", "5k1", n("FLT"), n("AVDD"), gp), Rs(f"R{r0 + 10}", "1k", n("AVDD"), n("LEDA"), gp),
        ic(f"LED{i}", f"FAULT {s}", "LED", LED0805, [(1, "K", n("FLT")), (2, "A", n("LEDA"))], gp),
        # supply row straight above the chip, current flowing right to left: +24 V enters the fuse's right-hand pad,
        # the fuse feeds the 5 mohm shunt (16 A full scale on the INA226), whose left pad (VM) drops through vias to a
        # B.Cu feed down to the VM zone. The INA226 sits at the left end, its filter / decoupling parts underneath.
        F(f"F{i + 1}", "T3.15A", "+24V", n("VF"), gw, fp=FUSE_LV, at=(cx + 16.9, cy - 13.1), rot=180),
        two(f"RS{i}", "5mR 1% 2W 2512 shunt", "R", R2512, n("VF"), n("VM"), gw, at=(cx - 8.7, cy - 13.1), rot=180),
        ic(ina, "INA226AIDGSR", "INA226", MSOP10,
           [(1, "A1", a1), (2, "A0", a0), (3, "ALERT", None), (4, "SDA", "I2C_SDA"), (5, "SCL", "I2C_SCL"),
            (6, "VS", "+3V3"), (7, "GND", "GND"), (8, "VBUS", n("INN")), (9, "IN-", n("INN")), (10, "IN+", n("INP"))], gw,
           at=(cx - 17.0, cy - 13.1), rot=0),
        Cs(f"C{c0 + 10}", "100n", "+3V3", "GND", gw, at=(cx - 18.5, cy - 9.2), rot=0),
        Cs(f"C{c0 + 9}", "100n", n("INP"), n("INN"), gw, at=(cx - 13.6, cy - 9.2), rot=0),
        Rs(f"R{r0 + 12}", "10R", n("VM"), n("INN"), gw, at=(cx - 8.7, cy - 9.2), rot=0),
        Rs(f"R{r0 + 11}", "10R", n("VF"), n("INP"), gw, at=(cx - 3.8, cy - 9.2), rot=0),
        conn(f"J{i + 2}", f"{'RETURN PUMP' if s == 'P' else 'GYRE ' + s} MOTOR U/V/W", TB.format(n=3),
             [n("U"), n("V"), n("W")], f"motor{s}", rot=0),
    ]
    return P


# Drive block layout, offsets from the chip centre (MCF8316D pads: left / right columns at x -/+2.4, pitch 0.5,
# y -2.75 .. 2.75; bottom / top rows at y +/-3.4, x -1.75 .. 1.75; exposed pad 3.7 x 5.7).
#   SW (pin 5) runs straight left, above the charge pump escapes, to the buck inductor up-left of the chip;
#   CPL / CPH / CP (pins 6-8) escape left to C112 / C111 below it (router);
#   VM pins 9-11 sit on an F.Cu VM zone that fills the area left of and below the chip and holds the 100 n, the two
#   10 u and the bulk cap; the shunt feeds it from above on B.Cu (2 mm), with four vias at each end;
#   the outputs leave the bottom row in pairs and fan out to the terminal (U left, V down, W right then down).
GYRE_ZONE = [(-2.15, 1.0), (-2.15, 3.0), (-4.2, 3.0), (-4.2, 11.0), (-18.5, 11.0), (-18.5, 1.0)]


def gyre_phase_stubs(cxs, cy, ty):
    """Hand-laid motor phase copper (datasheet 10.5.1: wide traces on the high-current outputs). Each output pair is
    necked to the pad width beside the PGND pins between them, joined, then widened to 0.9 and 1.5 mm. Terminal pads at
    y = ty, x = cx - 2.94 / + 2.14 / + 7.22."""
    out = []
    for s, cx in cxs:
        P = lambda dx, dy: (cx + dx, cy + dy)
        for net, (xa, xb) in (("U", (-1.75, -1.25)), ("V", (-0.25, 0.25)), ("W", (1.25, 1.75))):
            nn, xm = f"{net}_{s}", (xa + xb) / 2
            out += [(nn, P(xa, 3.4), P(xa, 4.05), 0.25, "F"), (nn, P(xb, 3.4), P(xb, 4.05), 0.25, "F"),
                    (nn, P(xa, 4.05), P(xb, 4.05), 0.4, "F")]
        out += [("U_" + s, P(-1.5, 4.1), P(-1.5, 4.7), 0.9, "F"), ("U_" + s, P(-1.5, 4.7), P(-2.94, 6.6), 1.2, "F"),
                ("U_" + s, P(-2.94, 6.6), (cx - 2.94, ty), 1.5, "F"),
                ("V_" + s, P(0.0, 4.1), P(0.0, 5.0), 0.9, "F"), ("V_" + s, P(0.0, 5.0), P(2.14, 7.8), 1.2, "F"),
                ("V_" + s, P(2.14, 7.8), (cx + 2.14, ty), 1.5, "F"),
                ("W_" + s, P(1.5, 4.1), P(3.6, 4.1), 0.9, "F"), ("W_" + s, P(3.6, 4.1), P(4.4, 4.9), 1.2, "F"),
                ("W_" + s, P(4.4, 4.9), P(4.4, 6.0), 1.5, "F"), ("W_" + s, P(4.4, 6.0), P(7.22, 10.0), 1.5, "F"),
                ("W_" + s, P(7.22, 10.0), (cx + 7.22, ty), 1.5, "F")]
    return out


def gyre_escape_stubs(cxs, cy):
    """Pre-laid copper round each drive chip, identical in every channel: the ground pins tied into the exposed pad,
    SW to the inductor, CP to its cap, the bypass caps' ground vias, and the shunt -> VM zone feed (F.Cu pad, four
    0.8 mm vias, 2 mm on B.Cu, four vias up into the zone). Returns (stubs, vias)."""
    stubs, vias = [], []
    for k, (s, cx) in enumerate(cxs):
        P = lambda dx, dy: (cx + dx, cy + dy)
        # ground pins into the exposed pad: DGND 2, GND_BK 4, PGND 12 (left); PGND 15 / 18 (bottom);
        # NC 22-25 and AGND 26 (right, for heat); unused inputs (DRVOFF 21, EXT_WD 32, EXT_CLK 33, DIR 34, BRAKE 35)
        stubs += [("GND", P(-2.4, y), P(-1.6, y), 0.25, "F") for y in (-2.25, -1.25, 2.75)]
        stubs += [("GND", P(x, 3.4), P(x, 2.6), 0.25, "F") for x in (-0.75, 0.75)]
        stubs += [("GND", P(2.4, y), P(1.6, y), 0.25, "F") for y in (2.25, 1.75, 1.25, 0.75, 0.25)]
        stubs += [("GND", P(x, -3.4), P(x, -2.6), 0.25, "F") for x in (0.75, 1.25, 1.75)]   # BRAKE, DIR, EXT_CLK
        stubs += [("GND", P(2.4, y), P(1.6, y), 0.25, "F") for y in (2.75, -2.75)]          # DRVOFF, EXT_WD
        # SW: straight left above the charge pump escapes, up into the inductor's SW pad
        stubs += [(f"SW_{s}", P(-2.4, -0.75), P(-7.6, -0.75), 0.3, "F"),
                  (f"SW_{s}", P(-7.6, -0.75), P(-7.6, -1.8), 0.3, "F")]
        # CP (pin 8) straight into C111's top pad
        stubs += [(f"CP_{s}", P(-2.4, 0.75), P(-4.55, 0.82), 0.25, "F")]
        # bypass cap grounds: C110 down to a via, the two 10 u caps out to two vias each
        stubs += [("GND", P(-3.5, 2.78), P(-3.5, 3.7), 0.3, "F")]
        vias += [("GND", P(-3.5, 3.7), 0.6, 0.3)]
        for y, (v1, v2) in ((4.3, (3.6, 5.0)), (7.6, (7.0, 8.3))):
            stubs += [("GND", P(-5.725, y), P(-4.5, v1), 0.5, "F"), ("GND", P(-5.725, y), P(-4.5, v2), 0.5, "F")]
            vias += [("GND", P(-4.5, v1), 0.6, 0.3), ("GND", P(-4.5, v2), 0.6, 0.3)]
        # DVDD / BK cap grounds
        stubs += [("GND", P(-3.5, -4.88), P(-3.5, -5.7), 0.3, "F"), ("GND", P(-5.0, -3.675), P(-5.0, -4.5), 0.3, "F")]
        vias += [("GND", P(-3.5, -5.7), 0.6, 0.3), ("GND", P(-5.0, -4.5), 0.6, 0.3)]
        # VM feed: shunt VM pad (-11.66, -13.1) -> vias at y -10.9 -> B.Cu down -> vias at y 2.5 in the VM zone
        vm = f"VM_{s}"
        xs = (-13.3, -12.2, -11.1, -10.0)
        stubs += [(vm, P(-11.66, -12.0), P(-11.66, -10.9), 1.2, "F"), (vm, P(xs[0], -10.9), P(xs[-1], -10.9), 1.0, "F"),
                  (vm, P(xs[0], -10.9), P(xs[-1], -10.9), 1.0, "B"), (vm, P(-11.65, -10.9), P(-11.65, 2.5), 2.0, "B"),
                  (vm, P(xs[0], 2.5), P(xs[-1], 2.5), 1.0, "B")]
        vias += [(vm, P(x, y), 0.8, 0.4) for x in xs for y in (-10.9, 2.5)]
        # supply: fuse VF pads (x -1.32, y -11.4 / -14.8) -> 2 mm F.Cu -> shunt VF pad (-5.74, -13.1)
        vf = f"VF_{s}"
        stubs += [(vf, P(-1.32, -14.8), P(-1.32, -11.4), 2.0, "F"), (vf, P(-1.32, -13.1), P(-5.74, -13.1), 2.0, "F")]
        # Kelvin sense: each INA226 filter resistor taps its shunt pad directly, never the supply copper beyond it
        # (R121 VF pad at (-4.71, -8.4), R122 VM pad at (-7.79, -9.2); both leave the pads' inner halves)
        stubs += [(vf, P(-6.0, -11.7), P(-6.0, -10.6), 0.25, "F"), (vf, P(-6.0, -10.6), P(-4.71, -10.6), 0.25, "F"),
                  (vf, P(-4.71, -10.6), P(-4.71, -8.4), 0.25, "F"),
                  (vm, P(-11.3, -12.0), P(-9.2, -12.0), 0.25, "F"), (vm, P(-9.2, -12.0), P(-7.79, -10.6), 0.25, "F"),
                  (vm, P(-7.79, -10.6), P(-7.79, -9.2), 0.25, "F")]
    return stubs, vias


def gyre_zones(cxs, cy):
    """The VM copper zone of each channel (F.Cu, above the GND pour): (net, layer, outline, priority)."""
    return [(f"VM_{s}", "F", [(cx + x, cy + y) for x, y in GYRE_ZONE], 2) for s, cx in cxs]


def trunk_24v(cxs, cy):
    """Hand-laid 24 V input trunk. Three 80 W drives (3.3 A each) and the bucks (~1.6 A) put up to ~11.6 A through
    J1 -> F1 -> Q1, far too much for the router's 1.2 mm power class. Laid twice: on B.Cu (outer, 1 oz) and again on
    In2.Cu. Every segment ends on a through-hole pad (J1, F1, Q1, the drive fuse holders) or on the other copy's
    junctions, so the two copies share the current with no extra vias. Positions follow the 24 V block (J1 + (pin 2) at
    (131.82, 8.78), F1 pads at x 121.9 / 131.82, Q1 G / D / S at x 130 / 127.46 / 124.92, y 28) and the drive fuses
    (+24V pad at (cx + 8.6, cy - 14.8)). The bucks' feeds are left to the router."""
    sy = 63.5                                   # strip between the Inputs box and the drive boxes (no THT pads)
    fy = cy - 14.8                              # drive fuse +24V pad row
    fx = [round(cx + 8.6, 2) for _, cx in cxs]  # drive fuse +24V pads: 36.0, 80.46, 124.92
    qs = 124.92                                 # Q1 source pin
    segs = [
        ("VIN_RAW", (131.82, 8.78), (131.82, 18.5), 3.5),                  # J1 + (pin 2) straight down into F1
        ("VIN_F1", (121.9, 21.9), (121.9, 24.0), 3.5),                     # F1 -> Q1 drain, clear of the source pin
        ("VIN_F1", (121.9, 24.0), (127.46, 24.0), 3.5),
        ("VIN_F1", (127.46, 24.0), (127.46, 28.0), 1.6),                   # neck between the 2.54 mm pitch pins
        ("+24V", (qs, 28.0), (qs, 31.0), 1.6),                             # Q1 source: neck, then the full trunk
        ("+24V", (qs, 31.0), (qs, sy), 3.5),
        ("+24V", (qs, sy), (fx[0], sy), 3.0),                              # left: Gyre A + Gyre B (6.6 A)
        ("+24V", (qs, sy), (fx[2], sy), 2.5),                              # right: return pump (3.3 A)
    ] + [("+24V", (x, sy), (x, fy), 2.5) for x in fx]                      # a drop into each 7.5 A drive fuse
    segs = [q for q in segs if q[1] != q[2]]       # the pump's feed can sit straight under the source: no zero-length stub
    return [(*q, "B") for q in segs] + [(*q, "2") for q in segs]


# ========================================================================= CONTROL BOARD WITH THE DRIVES (JLC)
# The control board plus the three identical motor channels (Gyre A, Gyre B, return pump) of the drive board, in a strip
# along the bottom edge. The 24 V chain is the control board's own (moved next to the strip); there is no ribbon: the ESP32
# pins go straight to the channels (nets renamed to the control board's spare-pin names). Refs: channel parts +100
# (U1 -> U101, C10 -> C110, F2 -> F102, J3 -> J103 ...).
# I2C: a TCA9546A switch (U103, 0x70) gives every block its own bus: channel 0 = Gyre A, 1 = Gyre B, 2 = return pump,
# 3 = spare header. Each block's MCF8315C and INA226 sit alone on their channel, so all three blocks are identical
# (MCF8315C at its default address, INA226 at 0x40) and a driver that hangs its bus only takes its own channel down.
def control_board():
    mb = control_base(with_pump=False, link=False)
    W, H = 210, 106
    cy = H - 23.3                  # chip centre row; motor terminal pads at H - 8.27
    BX, BY = -4.2, -2.8 + 19.0     # buck blocks: left so their right edges meet the 24 V input box's; 19 mm down towards
                                   # the rear strip, leaving the front-right corner (behind the display) to the panel loom
    BY5 = BY - 1.0                 # 5 V block 1 mm higher still: 1.5 mm gaps to the 12 V box and the return pump box
    # Gyre A at the left; B and the pump closed up to an even 44.46 mm pitch (~3 mm between the boxes, ~5.5 mm between
    # the parts for routing), the pump's fuse feed straight under Q1's source (x 124.92). That opens a gap between the
    # pump plug and the roller / ATO plug, which sits beside the sensor block (one sump loom)
    cxs = [("A", 27.4), ("B", 71.86), ("P", 116.32)]
    netmap = {"PWM_A_H": "SP_IO9", "PWM_B_H": "SP_IO11", "FG_A_H": "SP_IO44", "FG_B_H": "SP_IO8",
              "PWM_P_H": "PUMP_PWM", "FG_P_H": "PUMP_TACH"}
    # IO3 drives the switch's active-low RESET (10 k pull-up). IO3 is only a strapping pin once the JTAG-select eFuse
    # is burnt, and a pull-up there is harmless anyway.
    # Slow local inputs (floats, buttons) and the three drive fault lines go to a TCA9555 I2C expander (U9, 0x20)
    # whose open-drain INT reaches IO7: any change, a drive fault included, interrupts the ESP32 at once, and one read
    # of the expander says which input changed. The pins this frees (IO38, IO46, IO47, IO48) go to the spare header (IO38 / IO47 later to the menu knob).
    # IO0 is now only the BOOT button.
    esp_remap = {"ATO_MAX": "EXP_INT", "ATO_MIN": "SP_IO47", "FLOAT_ROLLER": "SP_IO48", "BTN_TOPUP": "SP_IO38",
                 "BTN_FILTER": "BOOT"}
    parts = []
    for p in mb["parts"]:
        if p.ref == "J21":  # the pins now used on the board are not on the header any more; it lies flat under the
            sw = {"I2C_SDA": "SDA_X", "I2C_SCL": "SCL_X"}           # USB section; its I2C is the switch's channel 3
            # power, the switch's spare I2C channel, the ESP32 pins left free and four expander pins: a 2 x 8 header
            p.footprint = HDR2.format(n=8)
            p.value = "SPARE I/O (IO2/16/48; IO45 low at reset; IO46 low while BOOT is held; P10-P13 expander)"
            p.pins = [(str(i + 1), str(i + 1), net) for i, net in enumerate(SPARE_HDR)]
            p.symbol = f"Conn_{len(SPARE_HDR)}"
            p.rot = 90
            p.at = (31.32 - 8.89, 28.0)   # centred across the USB box, midway between the parts above and the box title
        p.pins = [(n, nm, {"SP_IO3": "MUX_RST"}.get(net, net)) for n, nm, net in p.pins]
        if p.ref == "U1":
            p.pins = [(n, nm, esp_remap.get(net, net)) for n, nm, net in p.pins]
        elif p.ref in ("SW2", "R50"):   # BOOT button and its pull-up stay on IO0; the filter button moves off it
            p.pins = [(n, nm, "BOOT" if net == "BTN_FILTER" else net) for n, nm, net in p.pins]
        # the two bucks move to the free top-right corner, stacked (12 V above 5 V), their boxes' right edges in line
        # with the 24 V input box and the 12 V box at the top edge margin
        # 24 V input in the top middle (swapped with the roller / ATO drivers, which went to the rear edge by their
        # sockets): J1 on the top edge, main fuse F1 under it (its VIN_RAW pad straight under J1's), the
        # reverse-polarity FET under the fuse with its tab and bolt-on heatsink facing down, bulk cap beside J1,
        # gate zener / pull-down beside the fuse, TVS beside the FET
        # J1 is an SMKDS 2,5/2-5,08 (45 deg entry, 14.25 mm deep): pins front to back (rot 270) so it fits between the
        # top edge and F1, wires entering from the left (the GX16 lead comes from the rear-left). Pin 2 is + so
        # the lower pin sits straight over F1's VIN_RAW pad (pin 1, GND, above it); the bulk cap moves right of it
        in24 = {"J1": (131.82, 3.7, 270), "F1": (121.9, 18.5, 0), "Q1": (130.0, 28.0, 180),
                "C1": (143.4, 9.5, 0), "ZD1": (139.0, 20.5, 0), "R1": (144.5, 20.5, 0), "D1": (135.0, 28.5, 0)}
        # every 24 V fuse is a mini blade (ATM, 32 V DC) in a Keystone 3568 PCB holder
        if p.symbol == "Fuse":
            p.footprint = FUSE_BLADE
        if p.ref in in24:
            *xy, p.rot = in24[p.ref]
            p.at, p.group = tuple(xy), "input"
        elif p.ref == "F3":   # the 12 V buck's fuse sits in its own buck block, under the regulator
            p.at, p.rot = (181.0 + BX, 25.5 + BY), 0
        elif p.group == "power":
            _shift(p, 136.3 + BX, -60.8 + BY)
        elif p.group == "bucks":
            _shift(p, 52.25 + BX, -28.8 + BY5)
            # the 5 V buck gets its own fuse (F4) too: its input leaves the 24 V rail through it
            p.pins = [(n, nm, "BUCK5_IN" if net == "+24V" else net) for n, nm, net in p.pins]
        parts.append(p)
    for p in parts:   # bulk input caps 0.8 mm closer to the regulator tab (0.5 mm courtyard gap)
        if p.ref in ("C20", "C21"):
            p.at = (p.at[0] - 0.8, p.at[1])
    parts.append(F("F4", "2A mini blade", "+24V", "BUCK5_IN", "bucks", fp=FUSE_BLADE, at=(181.0 + BX, 57.5 + BY5), rot=0))
    fuse_val = {"F1": "15A mini blade", "F3": "2A mini blade", "F4": "2A mini blade"}
    for p in parts:
        if p.ref in fuse_val:
            p.value = fuse_val[p.ref]
    # skimmer overflow float: a backstop mounted at the level where the skimmer would overflow; open (or unplugged)
    # cuts the skimmer. Same input as the other floats (1 k series + 100 n at the expander side, its 100 k pull-up)
    parts += [conn("J22", "FLOAT skimmer overflow", XH.format(n=2), ["FLOAT_SKIM_EXT", "GND"], "bank"),
              Rs("R27", "1k", "FLOAT_SKIM_EXT", "FLOAT_SKIM", "inputs"), Cs("C19", "100n", "FLOAT_SKIM", "GND", "inputs")]
    # front-panel USB: a 4-pin lead to a panel-mount USB-C breakout (V, D-, D+, G) on the case front. In parallel with
    # J20 on the connector side, so it shares the ESD array, the 22 R series resistors and the D12 power OR-ing (USB 2.0
    # full speed only: the short stub to the unused connector does not matter). Beside J20, on the front edge.
    parts.append(conn("J23", "USB PANEL (V D- D+ G)", HDR.format(n=4), ["VBUS", "USB_DM_C", "USB_DP_C", "GND"],
                      "usb_c", at=(34.6, 6.3), rot=90))
    # front-panel loom: the display (here) and the menu knob (J12, left of it) on the front edge in the right-hand
    # corner, straight behind the display, so both leads are short and leave by the front edge together. A 2.42" 128 x 64
    # SSD1309 OLED, 4-pin I2C version, in its header's pin order (GND VCC SCL SDA) so a straight 4-way lead fits. 3V3
    # suits both the 3.3 V-only modules and the 3.3-5 V ones (own regulator), and keeps the bus at 3.3 V. Mux channel 3,
    # as J21's SDA_X / SCL_X.
    parts.append(conn("J24", "OLED (GND 3V3 SCL SDA)", XH.format(n=4), ["GND", "+3V3", "SCL_X", "SDA_X"], "panel",
                      at=(173.0, 6.0), rot=0))
    for s_, cx_ in cxs:
        # the block's own bus: every I2C net of the channel (chip and INA226) goes to the switch channel SDA_s / SCL_s
        chmap = dict(netmap, I2C_SDA=f"SDA_{s_}", I2C_SCL=f"SCL_{s_}", SCL_B=f"SCL_{s_}", SCL_P=f"SCL_{s_}")
        for p in gyre_channel_c(s_, cx_, cy):
            if p.symbol == "INA226":     # alone on its channel: same address (0x40) in every block
                p.pins = [(n, nm, "GND" if nm in ("A0", "A1") else net) for n, nm, net in p.pins]
            parts.append(_renum(p, 100, chmap))
    parts += [
        ic("U103", "TCA9546APWR", "TCA9546A", TSSOP16,
           [(1, "A0", "GND"), (2, "A1", "GND"), (3, "RESET", "MUX_RST"), (4, "SD0", "SDA_A"), (5, "SC0", "SCL_A"),
            (6, "SD1", "SDA_B"), (7, "SC1", "SCL_B"), (8, "GND", "GND"), (9, "SD2", "SDA_P"), (10, "SC2", "SCL_P"),
            (11, "SD3", "SDA_X"), (12, "SC3", "SCL_X"), (13, "A2", "GND"), (14, "SCL", "I2C_SCL"),
            (15, "SDA", "I2C_SDA"), (16, "VCC", "+3V3")], "gylogic"),
        Cs("C102", "100n", "+3V3", "GND", "gylogic"),
        Rs("R102", "10k", "MUX_RST", "+3V3", "gylogic"),
        # IO expander (TI TCA9555, TSSOP-24, pinout from SCPS200): every port powers up as an input with a 100 k
        # pull-up, which the floats and buttons use; the drive nFAULT lines keep their own pull-ups to the chip AVDD, so
        # a drive without 24 V reads as faulted. INT is open-drain (10 k pull-up), cleared by reading the input port.
        ic("U9", "TCA9555PWR", "TCA9555", TSSOP24,
           [(1, "INT", "EXP_INT"), (2, "A1", "GND"), (3, "A2", "GND"),
            (4, "P00", "FLT_A"), (5, "P01", "FLT_B"), (6, "P02", "FLT_P"), (7, "P03", "ATO_MAX"),
            (8, "P04", "ATO_MIN"), (9, "P05", "FLOAT_ROLLER"), (10, "P06", "FLOAT_SKIM"), (11, "P07", "BTN_TOPUP"),
            (12, "GND", "GND"), (13, "P10", "BTN_FILTER"), (14, "P11", None), (15, "P12", None), (16, "P13", None),
            (17, "P14", None), (18, "P15", None), (19, "P16", None), (20, "P17", None),
            (21, "A0", "GND"), (22, "SCL", "I2C_SCL"), (23, "SDA", "I2C_SDA"), (24, "VCC", "+3V3")],
           "gylogic"),
        Cs("C103", "100n", "+3V3", "GND", "gylogic"),
        Rs("R103", "10k", "EXP_INT", "+3V3", "gylogic"),
    ] + [Rs(f"R{170 + k}", "4k7", net, "+3V3", "gylogic")      # each channel needs its own pull-ups (datasheet)
         for k, net in enumerate(f"{d}_{c}" for c in "ABPX" for d in ("SDA", "SCL"))]
    # front-panel menu knob: one push-button rotary encoder module (round EC11 breakout, header GND / S1 / S2 / Key /
    # "5V", with its own 10 k pull-ups to that "5V" pin and small caps on S1 / S2). J12 takes the module's pin order,
    # so a straight 5-way lead fits, and feeds its "5V" pin from +3V3: the pull-ups then hold S1 / S2 / Key at 3.3 V,
    # safe for the ESP32. S1 / S2 go to IO38 / IO47 (taken off the spare header) for the ESP32's pulse counter, through
    # 1 k / 10 n (a 10 us filter: fast enough for a spun knob); the push switch goes to expander P07 with the 1 k /
    # 100 n the old UP button had. Expander P10-P13 go to the spare header (J21 pins 13-16).
    # Two slow outputs moved off the ESP32 to expander P14 / P15, freeing IO2 / IO16 (full-speed pins) for the spare
    # header: the general-purpose outlet relay command (GP_CMD) and the roller motor direction (ROLLER_DIR, which does
    # nothing unless ROLLER_PWM, still on IO15, drives the motor). Neither is safety-critical if it sticks: the heaters,
    # skimmer, ATO and mux reset stay on native pins, which a watchdog restart turns off even with the I2C bus dead.
    # The expander powers up with its ports as inputs (100 k pull-up), so each output has a 10 k pull-down (R104 /
    # R105) to read off until the firmware sets it; the DRV8871's own pull-down is too weak to beat the 100 k.
    # P16 reads MAINS_OK from the mains board (J17 pin 8, low = mains present there): the mains board's opto U6 is
    # open-collector to pin 5 GND, so a 10 k pull-up (R106; the expander's own 100 k is weak for a 0.5 m lead) and
    # 1 u (C104, 10 ms) hold it: the AC opto lets go for about 1 ms at each zero crossing, a 0.3 V blip with 1 u; an unplugged lead reads high, "no mains", which fails safe. P17 stays unconnected.
    knob = {"BTN_TOPUP": "MENU_SW", "BTN_TOPUP_EXT": "MENU_SW_EXT", "BTN_FILTER": "MENU_A", "BTN_FILTER_EXT": "MENU_A_EXT"}
    for p in parts:
        if p.ref == "U9":
            p.pins = [(n, nm, f"EXP_{nm}" if nm in ("P10", "P11", "P12", "P13") else
                       {"P14": "GP_CMD", "P15": "ROLLER_DIR", "P16": "MAINS_OK"}.get(nm, net)) for n, nm, net in p.pins]
        elif p.ref == "U1":
            p.pins = [(n, nm, {"SP_IO38": "MENU_A", "SP_IO47": "MENU_B", "GP_CMD": "SP_IO2",
                               "ROLLER_DIR": "SP_IO16"}.get(net, net)) for n, nm, net in p.pins]
        p.pins = [(n, nm, knob.get(net, net)) for n, nm, net in p.pins]
        if p.ref == "J12":
            p.value = "MENU KNOB (GND S1 S2 KEY 3V3)"
            p.group, p.at, p.rot = "panel", (156.0, 6.0), 0   # left of the display connector (J24), towards the knob: one loom
            p.footprint = XH.format(n=5)
            p.pins = [(str(i + 1), str(i + 1), net)
                      for i, net in enumerate(["GND", "MENU_A_EXT", "MENU_B_EXT", "MENU_SW_EXT", "+3V3"])]
        elif p.ref == "C9":
            p.value = "10n/50V"
    # The mains board's 12 V (relay coils, SSR inputs, under 0.3 A) rides in the Micro-Fit mains link (J17) with the
    # commands, so +12V crosses the board from the 12 V buck to the left edge (one lead to the mains board, not two)
    parts += [Rs("R28", "1k", "MENU_B_EXT", "MENU_B", "gylogic"), Cs("C26", "10n/50V", "MENU_B", "GND", "gylogic"),
              Rs("R104", "10k", "GP_CMD", "GND", "gylogic"), Rs("R105", "10k", "ROLLER_DIR", "GND", "gylogic"),
              Rs("R106", "10k", "MAINS_OK", "+3V3", "gylogic"), Cs("C104", "1u", "MAINS_OK", "GND", "gylogic")]
    # ESP32 RESET (SW1) and BOOT (SW2): side-push tact switches on the front edge, plungers facing the front panel
    # (turned 180 deg; plunger tips 0.2 mm in from the edge), between J23 and the top-middle mounting hole, clear of
    # the module's antenna end. The case presses them through a 4 mm slot in the front panel: a TPU cover in the slot
    # pushes two PETG pins that slide in a printed guide block behind the panel (the board edge is 22 mm back).
    for p in parts:
        if p.ref in ("SW1", "SW2"):
            p.footprint = TACT_SIDE
            p.at, p.rot = ({"SW1": 76.0, "SW2": 84.0}[p.ref], 2.1), 180
    # input conditioning: 27 parts in two rows of 14 under the ESP32 (4.6 mm pitch, tighter than the packer's 4.95, so
    # they fit the module's width). Slots and pad direction chosen to minimise wiring to the ESP32 pins above and the
    # connectors / pull-up partners (half-perimeter wire length 1416 -> 1240 mm, swap / flip search)
    cond_at = {
        "R12": (51.725, 32.5, 0), "R17": (56.325, 32.5, 0), "R21": (60.925, 32.5, 0), "C6": (65.525, 32.5, 0),
        "R5": (70.125, 32.5, 0), "R4": (74.725, 32.5, 0), "R2": (79.325, 32.5, 0), "R16": (83.925, 32.5, 0),
        "R6": (88.525, 32.5, 0), "C19": (93.125, 32.5, 0), "R41": (97.725, 32.5, 0), "R42": (102.325, 32.5, 180),
        "C13": (106.925, 32.5, 0), "R26": (111.525, 32.5, 180), "R13": (51.725, 36.5, 0), "R24": (56.325, 36.5, 0),
        "R15": (60.925, 36.5, 180), "R25": (65.525, 36.5, 0), "C10": (70.125, 36.5, 0), "R22": (74.725, 36.5, 0),
        "R3": (79.325, 36.5, 0), "R23": (83.925, 36.5, 0), "C7": (88.525, 36.5, 0), "R27": (93.125, 36.5, 0),
        "R40": (97.725, 36.5, 0), "C9": (102.325, 36.5, 0), "C8": (111.525, 36.5, 0)}
    for p in parts:
        if p.ref in cond_at:
            *xy, p.rot = cond_at[p.ref]
            p.at = tuple(xy)
    # roller / ATO drivers: one column under each terminal. Each DRV8871 turned so its output pins (OUT2, PGND, OUT1,
    # VM) face the terminal straight above; 100 n VM cap and ILIM resistor beside the VM / ILIM pins, the ATO's
    # overfill cut-off (Q6, R56) under its IN1 pin, bulk caps at the bottom of each column.
    rc, ac, dy = 125.6, 138.3, 19.0   # chips 3.5 mm below the terminals: room for the terminal names between
    mot_at = {"U7": (rc, dy, 90), "C22": (rc + 4.6, dy - 2.0, 90), "R45": (rc + 4.6, dy + 2.0, 90),
              "C23": (rc - 1.75, dy + 13.5, 0),
              "U8": (ac, dy, 90), "C24": (ac + 4.6, dy - 2.0, 90), "R46": (ac + 4.6, dy + 2.0, 90),
              "Q6": (ac - 2.0, dy + 6.5, 0), "R56": (ac + 2.5, dy + 6.5, 0), "C25": (ac - 1.75, dy + 13.5, 0)}
    # labels of the cap / resistor pair beside each chip: above the cap and below the resistor; Q6's to its left
    mot_lbl = {"C22": (rc + 4.6, dy - 4.4, 0.6), "R45": (rc + 4.6, dy + 4.4, 0.6),
               "C24": (ac + 4.6, dy - 4.4, 0.6), "R46": (ac + 4.6, dy + 4.4, 0.6), "Q6": (ac - 4.9, dy + 6.5, 0.7),
               "R56": (ac + 5.9, dy + 6.5, 0.7)}   # R56: beside it once the column is turned
    # The columns above are drawn with the terminal on the top edge. They now sit on the rear (bottom) edge by their
    # sockets, in the corner the 24 V input left: each column turned 180 deg about its own centre, terminal pads in
    # line with the drive terminals (H - 8.27)
    new_c, y0 = {"roller": 161.0, "ato": 173.0}, (H - 8.27) + 5.39   # right of the box title

    def turn(x, y, col):
        oc, nc = (rc, new_c["roller"]) if col == "roller" else (ac, new_c["ato"])
        return nc + (oc - x), y0 - y
    col_of = lambda r: "roller" if r in ("U7", "C22", "R45", "C23", "J4") else "ato"
    mot_at = {r: (*turn(x, y, col_of(r)), (rot + 180) % 360) for r, (x, y, rot) in mot_at.items()}
    mot_lbl = {r: (*turn(x, y, col_of(r)), s) for r, (x, y, s) in mot_lbl.items()}
    # each cap / resistor pair labelled on its left (the free side), the bulk can labels under the cans' left halves
    # (the ATO's clear of Q6)
    for col, x0 in (("roller", 154.6), ("ato", 166.6)):
        c_, r_ = ("C22", "R45") if col == "roller" else ("C24", "R46")
        mot_lbl.update({c_: (x0, 86.12, 0.6), r_: (x0, 82.12, 0.6)})
    mot_lbl.update({"C23": (158.8, 75.7, 0.8), "C25": (170.8, 75.7, 0.8)})
    for p in parts:
        if p.ref in mot_at:
            *xy, p.rot = mot_at[p.ref]
            p.at = tuple(xy)
    # I2C chips stacked in the right-hand column of the Inputs box (IO expander above the mux); every resistor and
    # cap of both in one 2 x 6 bank to their left. Each chip's decoupling cap and RESET / INT pull-up take the bank's
    # right-hand end, nearest that chip: the expander's on the top row, the mux's on the bottom row
    IX = -41.5                                # Inputs box moved left, where the motor drivers were
    bx = [76.0 + IX + 4.9 * k for k in range(6)]   # right end 2 mm from the chips
    mux_at = {r: (bx[k], 55.05, 0) for k, r in enumerate(["R176", "R177", "R170", "R171", "R103", "C103"])}
    mux_at.update({r: (bx[k], 58.55, 0) for k, r in enumerate(["R174", "R175", "R172", "R173", "R102", "C102"])})
    mux_at.update({"U9": (108.2 + IX, 48.0, 0), "U103": (108.2 + IX, 57.1, 0)})
    mux_at.update({"R28": (bx[0] - 4.9, 55.05, 0), "C26": (bx[0] - 4.9, 58.55, 0)})   # ENTER: one column left of the bank
    # the expander outputs' pull-downs (outlet relay, roller direction): the next column left
    mux_at.update({"R104": (bx[0] - 9.8, 55.05, 0), "R105": (bx[0] - 9.8, 58.55, 0)})
    # MAINS_OK's pull-up and filter cap (expander P16): the column left of those
    mux_at.update({"R106": (bx[0] - 14.7, 55.05, 0), "C104": (bx[0] - 14.7, 58.55, 0)})
    for p in parts:
        if p.ref in mux_at:
            *xy, p.rot = mux_at[p.ref]
            p.at = tuple(xy)
    # drive blocks: the speed / tach / fault / tie-off grid right of the chip, the supply cap column and the INA226
    # filter row, placed by the same search over all three blocks at once (they stay identical); offsets from the chip
    # centre, keyed by Gyre A's refs (B: +20, P: +40, LED101 / 102 / 103). The INA226 decoupling cap C120 sits next
    # to the INA226.
    blk_at = {
        "C120": (-18.5, -9.2, 180), "C119": (-13.6, -9.2, 180), "R122": (-8.7, -9.2, 180), "R121": (-3.8, -8.4, 0),
        # pass-through parts in a 2 x 4 block hard against the chip's right side (speed, tach, fault, AVDD)
        "R119": (6.0, -7.4, 0), "R115": (6.0, -5.1, 0), "R117": (6.0, -2.8, 0), "C116": (6.0, -0.5, 0),
        "R120": (13.2, -7.4, 0), "LED101": (13.2, -5.1, 0), "R116": (13.2, -2.8, 0), "C118": (13.2, -0.5, 0),
        # MCF8316D supply parts (see the layout note over gyre_phase_stubs): DVDD and BK caps up-left of the chip, the
        # inductor (SW pad down, BK pad up) beyond them, the charge pump caps under the SW run, the VM caps on the zone
        "C113": (-3.5, -4.4, 90), "C117": (-5.0, -2.9, 90), "L101": (-9.8, -4.6, 90),
        "C112": (-6.2, 0.35, 90), "C111": (-4.55, 1.3, 270), "C110": (-3.5, 2.3, 270),
        "C114": (-7.2, 4.3, 0), "C121": (-7.2, 7.6, 0), "C115": (-17.4, 4.6, 0),   # bulk can up out of the rear strip, clear of C114 / C121
        # mini blade fuse, right edge in line with the grid's right edge, +24 V pad on the right, VF pad towards the shunt
        "F102": (8.6, -11.4, 180)}
    # silkscreen: cap column labelled on its left (2.2 mm pitch is too tight above each cap), shunt above itself,
    # inductor under itself, the VM cap above itself, the fault LED's label smaller (offsets from the chip centre)
    # (dx, dy, size[, angle]); the small charge pump / DVDD caps all at 0.5, everything else in the block at 0.6
    blk_lbl = {"C113": (-3.5, -6.5, 0.5), "C117": (-5.1, -5.3, 0.5), "C112": (-7.7, 0.35, 0.5),
               "C111": (-5.9, 1.9, 0.5), "C110": (-3.5, 4.45, 0.5), "RS101": (-8.7, -15.7),
               # INA226 cap and filter row: in the gap between the row and the INA226 / shunt above it
               "C120": (-18.5, -10.65, 0.6), "C119": (-13.6, -10.65, 0.6), "R122": (-8.7, -10.65, 0.6),
               # VM cap pair: read upwards beside the pair (left of them is the VM can, right the phase run)
               "C114": (-10.2, 4.4, 0.6, 90), "C121": (-10.2, 7.4, 0.6, 90),
               "L101": (-13.9, -4.6, 0.6), "C115": (-17.4, -1.2, 0.7), "LED101": (16.4, -5.1, 0.6),
               "R121": (-0.5, -8.4, 0.6),   # right of the resistor, clear of its pad
               # the pass-through block: each label to the right of its part
               **{r: (x + 2.75, y, 0.6) for x, rs in ((6.0, ("R119", "R115", "R117", "C116")),
                                                     (13.2, ("R120", "LED101", "R116", "C118")))
                  for r, y in zip(rs, (-7.4, -5.1, -2.8, -0.5)) if r != "LED101"},
               "F102": (15.6, -13.1, 0.9)}   # fuse label (with its rating) in the free space left of the holder
    # buck blocks: fuse labels in the gap left of the holder, output cap label beside its can, inductor and diode
    # labels above their parts (clear of the regulator pins)
    ref_pos = {r: (x + BX, y + (BY if r in ("F3", "C2", "L1", "D2") else BY5), 1.0)
               for r, (x, y) in {"F3": (172.0, 26.0), "C2": (168.6, 30.8), "L1": (163.8, 7.6), "D2": (172.0, 11.8),
                                 "F4": (172.0, 58.0), "C3": (168.6, 62.8), "L2": (163.8, 39.6),
                                 "D3": (172.0, 43.8)}.items()}
    ref_pos["Q1"] = (120.2, 28.0, 1.0)    # left of the FET: the heatsink covers its own label spot
    ref_pos.update(mot_lbl)
    import re as _re

    def chan_ref(ra, k):  # Gyre A ref -> the same part in channel k (0 A, 1 B, 2 P)
        pfx, num = _re.match(r"([A-Z]+)(\d+)$", ra).groups()
        return f"{pfx}{int(num) + k}" if pfx in ("LED", "L", "RS", "F", "NT") else f"{pfx}{int(num) + 20 * k}"
    for s_, cx_ in cxs:
        k = {"A": 0, "B": 1, "P": 2}[s_]
        for ra, (dx, dy, rot) in blk_at.items():
            pfx, num = _re.match(r"([A-Z]+)(\d+)$", ra).groups()
            p = next(q for q in parts if q.ref == chan_ref(ra, k))
            p.at, p.rot = (cx_ + dx, cy + dy), rot
        for ra, (dx, dy, *sz) in blk_lbl.items():
            ref_pos[chan_ref(ra, k)] = (cx_ + dx, cy + dy, *(sz or [0.8]))
        fz = next(q for q in parts if q.ref == chan_ref("F102", k))
        fz.footprint, fz.value = FUSE_BLADE, "7.5A mini blade"   # fast blade: 2.3 x the 3.3 A of an 80 W pump
    regions = dict(mb["regions"])
    regions["inputs"] = (50, 31.5, 64, 9.5)   # input conditioning: two rows under the ESP32, same width
    regions["bank"] = (20, 43.5, 86, 17, "ordered")   # narrower: the top row ends at the skimmer float input, FLOW wraps
    regions["panel"] = (0, 0, 0, 0)   # J24 + J12, fixed positions, no box (MAINS LINK above, GYRE A below)
    regions.update({"gylogic": (66 - 41.5, 51.0, 36, 11), "input": (0, 0, 0, 0), "spare": (20, 27.0, 22, 6.4),
                    "edge_bottom": (188.5, H - 14, 13, 12, "ordered"),
                    "esp_sup": (74, 7.5, 40, 24.5)})   # 1.5 mm lower: room for the top-middle mounting hole
    for s_, cx_ in cxs:
        regions.update({f"gy{s_}": (0, 0, 0, 0), f"pwr{s_}": (0, 0, 0, 0),
                        f"gy{s_}_pass": (cx_ + 11, cy - 7.3, 15, 20), f"motor{s_}": (cx_ - 6, H - 14, 22, 12, "ordered")})
    names = {"A": "GYRE A", "B": "GYRE B", "P": "RETURN PUMP"}
    pad_labels = list(mb["pad_labels"]) + [(j, str(k + 1), ch, 0, -6.8) for j in ("J103", "J104", "J105")
                                           for k, ch in enumerate("UVW")]
    # spare header pin names: even pins (top row) above, odd pins (bottom row) below
    pad_labels += [("J21", str(i + 1), nm, 0, -1.9 if i % 2 else 1.9, 0.65)
                   for i, nm in enumerate(["3V3", "GND", "5V", "GND", "SDA", "SCL", "IO16", "GND", "IO48", "IO46",
                                           "IO45", "IO2", "P10", "P11", "P12", "P13"])]
    # J1 now on the top edge, J4 / J5 on the bottom edge: their names and +/- marks go on the board side
    # (J1's + / - left of its body, its name under it)
    j1 = {"+": (-10.6, 0.5), "-": (-10.6, 0.5)}   # J1 (pins front to back): marks left of the body, on the pin rows
    # J5's + / - spread 0.8 mm outwards, clear of the "ATO" name between them
    pad_labels = [(j, n, t, *(j1[t] if j == "J1" else ({"+": -0.8, "-": 0.8}.get(t, 0), -6.8))) if j in ("J1", "J5")
                  else (j, n, t, *rest)
                  for j, n, t, *rest in pad_labels]
    labels = dict(mb["conn_labels"])
    labels.update({"J1": ("24V IN", 1.3, 0, 0), "J4": ("ROLLER", 1.3, 0, -2.2), "J5": ("ATO", 1.3, 0, -2.2)})
    labels["J21"] = ("SPARE I/O", 0.9)   # centred above the header's pin names (position: ref_pos)
    labels["J24"] = ("DISPLAY", 1.0)
    labels.pop("J17")   # the MAINS LINK section title names it
    ref_pos["J1"] = (127.0, 12.75, 1.3)   # under J1's body, above F1
    ref_pos["J24"] = (176.75, 12.6, 1.0)  # below the connector (front-right corner, behind the display)
    ref_pos["J12"] = (161.0, 12.6, 1.0)   # below the connector
    ref_pos["J21"] = (31.32, 21.9, 0.9)   # centred above the header, inside the USB box
    labels["U103"] = ("I2C MUX", 0.8)
    labels["U9"] = ("IO EXP", 0.8)
    labels["J22"] = ("SKIMMER FLT", 1.0)
    labels["J23"] = ("USB PANEL", 0.8)
    ref_pos["J23"] = (38.41, 9.3, 0.8)
    pad_labels += [("J23", str(i + 1), nm, 0, -2.2, 0.65) for i, nm in enumerate(["V", "D-", "D+", "G"])]
    labels.update({"SW1": ("RST", 0.8), "SW2": ("BOOT", 0.8)})   # ESP32 EN and IO0 buttons
    ref_pos.update({"SW1": (71.3, 2.1, 0.8), "SW2": (89.1, 2.1, 0.8)})   # outside the pair, on the switches' row
    # fuse ratings on the silk: reference + rating, so the right blade goes back in
    labels.update({f: (f"{f} {a}", 0.9) for f, a in [("F1", "15A"), ("F3", "2A"), ("F4", "2A"), ("F102", "7.5A"),
                                                    ("F103", "7.5A"), ("F104", "7.5A")]})
    # ---- rear-edge connector strip: every external lead plugs in at the rear panel. Plug faces in line, 4.5 mm past
    # the board edge, through the 2.5 mm rear wall (its slots) and flush with its outside face: everything REAR_PASS
    # (2.77 mm) further back than the old 1.7 mm overhang (MSTBA pads at H - 8.27 + REAR_PASS, MC pads and the MCD
    # front row at H - 6.27 + REAR_PASS). Left to right: Gyre A,
    # Gyre B, return pump, roller + ATO motors (MC), then the MCD block: temperature probes (12-way), floats (8-way),
    # roller encoder + flow (8-way). The sump leads (motors, floats, flow, encoder) sit together at the right so they loom
    # together. 24 V comes in on a GX16 in the rear wall (left end, nearest the UPS) and a lead to J1, the screw terminal
    # on the top edge of the 24 V block. One plug per sensor. The MCD headers are 22 mm deep, so they clip together in
    # one block at the right-hand end (nothing tall within 22 mm of the edge there).
    gone = {"J5", "J9", "J10", "J14", "J15", "J16", "J22"}
    parts = [p for p in parts if p.ref not in gone]
    ym, yc = H - 8.27 + REAR_PASS, H - 6.27 + REAR_PASS
    yu = yc - 12.7                      # MCD upper-level (back) pin row
    strip = {   # ref: (footprint, value, nets, pad 1 x, pad 1 y)
        "J11": (MCD.format(n=4), "FLOATS: upper ATO max, ATO min; lower roller, skimmer (MCD 1,5/4-G1-3,81)",
                ["ATO_MAX_EXT", "GND", "ATO_MIN_EXT", "GND", "FLOAT_ROLLER_EXT", "GND", "FLOAT_SKIM_EXT", "GND"], 178.15, yu),
        "J13": (MCD.format(n=4), "upper ROLLER ENC, lower FLOW (MCD 1,5/4-G1-3,81)",
                ["+5V", "GND", "ENC_A", "ENC_B", "+5V", "GND", "FLOW_EXT", None], 194.78, yu),
        "J4": (MC35.format(n=4), "ROLLER + ATO MOTORS (MC 1,5/4-G-3,5)", ["ROLLER_M1", "ROLLER_M2", "ATO_M1", "ATO_M2"],
               137.6, yc),   # between the pump plug and the MCD block: the sump leads together
        # MCD block: bodies butted (12-way 151.3-175.55, 8-ways to 192.18 and 208.81), J1's courtyard ends at 151.26
        "J8": (MCD.format(n=6), "TEMP PROBES: upper H1, H2; lower AMB (MCD 1,5/6-G1-3,81)",
               ["+3V3", "OW1", "GND", "+3V3", "OW2", "GND", "+3V3", "OW3", "GND", None, None, None], 153.9, yu)}
    for p in parts:
        if p.ref in strip:
            p.footprint, p.value, nets, x, y = strip[p.ref]
            p.pins = [(str(i + 1), str(i + 1), n) for i, n in enumerate(nets)]
            p.symbol = f"Conn_{len(nets)}"
            p.at, p.rot = (x, y), 0
            p.group = {"J4": p.group}.get(p.ref, "bank")   # schematic sheets as before
        elif p.ref in ("J103", "J104", "J105"):
            p.footprint = MSTBA.format(n=3)
            p.value = p.value + " (MSTBA 2,5/3-G-5,08)"
            p.at = (dict(cxs)[{"J103": "A", "J104": "B", "J105": "P"}[p.ref]] - 2.94, ym)   # pads under the phase stubs
    # one name over each plug's pins: on the MCD headers two lines behind the header, the upper level's names on the
    # line further from the edge (pad, dx, name, label y)
    up, lo = 83.9 + REAR_PASS, 84.9 + REAR_PASS
    grp = {"J11": [(1, 1.905, "ATO MAX", up), (3, 1.905, "ATO MIN", up), (5, 1.905, "ROLLER", lo), (7, 1.905, "SKIMMER", lo)],
           "J13": [(2, 1.905, "ROLLER ENC", up), (6, 0, "FLOW", lo)],
           "J8": [(2, 0, "HEATER 1", up), (5, 0, "HEATER 2", up), (8, 0, "AMBIENT", lo)],
           "J4": [(1, 1.75, "ROLLER", 96.3 + REAR_PASS), (3, 1.75, "ATO", 96.3 + REAR_PASS)]}
    npl = {"J11": 4, "J13": 4, "J8": 6}
    pady = lambda j, pn: yc if j == "J4" else (yu if pn <= npl[j] else yc)
    pad_labels = [t for t in pad_labels if t[0] not in gone | {"J4"}]
    pad_labels += [(j, str(pn), txt, dx, ly - pady(j, pn), 0.7) for j, gs in grp.items() for pn, dx, txt, ly in gs]
    labels = {k: v for k, v in labels.items() if k not in gone | {"J4", "J8", "J11", "J13"}}
    # roller / ATO drivers: moved into the free area above Gyre A and Gyre B (where the sensor connectors were), right
    # above their plug (J4) in the gap between the two drive blocks. Two channels side by side, each: ILIM resistor and
    # VM cap, chip, bulk can beside it; the ATO's overfill cut-off (Q6 / R56) above its chip
    # now under the 24 V block, right above their plug (J4): roller channel left, ATO channel right, with a 5.6 mm gap
    # between them for the 24 V trunk's drop from Q1's source (x 124.92) to the drive feed strip
    mot_new = {"R45": (19.9, 52.1, 270), "C22": (19.9, 56.1, 270), "U7": (24.5, 54.1, 270), "C23": (34.75, 54.1, 180),
               "R46": (40.9, 52.1, 270), "C24": (40.9, 56.1, 270), "U8": (45.5, 54.1, 270), "C25": (55.75, 54.1, 180),
               "Q6": (47.5, 47.6, 180), "R56": (43.0, 47.6, 180)}
    mot_dx = lambda r: 83.0 if r in ("R45", "C22", "U7", "C23") else 88.0
    mot_new = {r: (x + mot_dx(r), y, a) for r, (x, y, a) in mot_new.items()}
    for p in parts:
        if p.ref in mot_new:
            *xy, p.rot = mot_new[p.ref]
            p.at = tuple(xy)
    ref_pos.update({"R45": (19.9, 49.6, 0.6), "C22": (19.9, 58.6, 0.6), "R46": (40.9, 49.6, 0.6),
                    "C24": (40.9, 58.6, 0.6), "C23": (33.0, 59.4, 0.8), "C25": (54.0, 59.4, 0.8),
                    "Q6": (51.2, 47.6, 0.7), "R56": (43.0, 45.5, 0.7)})
    ref_pos.update({r: (ref_pos[r][0] + mot_dx(r), *ref_pos[r][1:]) for r in mot_new if r in ref_pos})
    # the drive boxes carry their titles top-left now: each INA226 label goes upright in the gap right of its chip
    ref_pos.update({u: (cx_ - 12.9, cy - 13.1, 0.6, 90) for u, (_, cx_) in zip(("U111", "U112", "U113"), cxs)})
    bd = dict(mb)
    bd.update(
        size=(W, H), parts=placed(parts, {r: i for i, r in enumerate(["J17", "J20", "J4", "J5", "J2", "J1",
                                                                      "J10", "J8", "J9", "J11", "J15", "J16", "J22", "J14", "J13", "J12"])}, {"J4": 120.0}),
        section_boxes={"USB": (18.5, 2.5, 44.1, 36.1),
                       "24V IN": (117.0, 2.5, 149.5, 41.8),   # J1 (screw terminal) on the top edge, lead from the GX16
   # fixed outline: the spare header sits centred inside it
                       "INPUT CONDITIONING": (48.7, 30.0, 115.0, 40.5),   # same width as the ESP32 box above
                       "INPUTS": (18.5, 42.0, 73.5, 62.6),   # only the expander / mux now, above Gyre A / B
                       # rear-edge corner: top in line with the drive boxes, right edge with the bucks above
                       "MOTOR DRIVERS": (100.5, 42.0, 148.0, 62.6),   # under the 24 V block, above the pump and the motor plug
                       # drive blocks: 3.5 mm wider on the right than their parts, so the pass-through labels and the
                       # fuse rating sit inside the box
                       **{names[s_]: (max(cx_ - 21.7, 2.5), 64.5, cx_ + 20.0, 92.6) for s_, cx_ in cxs}},
        hide_refs=["J103", "J104", "J105", "J4", "J8", "J11", "J13", "J17"],
        top_titles=["GYRE A", "GYRE B", "RETURN PUMP"],   # the bottom corners hold the strip labels   # motor terminals: the U V W marks and the block name say it all
        silk_edge_margin=2.5,  # section boxes stay 2.5 mm in from the board edge (looks)
        heatsinks=["Q1"],      # 15 x 20 x 10 mm bolt-on TO-220 heatsink on the reverse-polarity FET
        # logo centred in the open space under the motor drivers (between the Inputs and 5 V buck boxes), the board
        # name and version centred under it; both smaller since the Inputs box took the IO expander
        logos=[dict(img="assets/picklereef-logo-silk.png", x=87.0 - 12.0, y=47.5, w=24)],   # between Inputs and the drivers
        title_pos=(87.0, 55.6), title_size=0.8,
        ref_pos=ref_pos,
        upright_refs=[p.ref for p in parts if p.rot == 180 and p.footprint in (R0805, C0805, LED0805)],
        # M3 holes: four corners plus mid top/bottom edge (top one between the LDO and status LED)
        mounts=[(4, 4), (103, 3.5), (206, 4), (3.5, 102), (86.4, 88.5), (206, 80.0)],   # mid rear one in the free corner of Gyre B (right of its phase run), right rear one up, clear of the MCD block   # right rear one up, clear of the MCD header block
        regions=regions, pad_labels=pad_labels, conn_labels=labels,
        stubs=gyre_phase_stubs(cxs, cy, H - 8.27 + REAR_PASS) + gyre_escape_stubs(cxs, cy)[0] + trunk_24v(cxs, cy),
        stub_vias=gyre_escape_stubs(cxs, cy)[1],
        copper_zones=gyre_zones(cxs, cy),
        solid_gnd=[r for r in mb["solid_gnd"] if r not in gone] + ["J20", "J24", "U101", "U102", "U104", "C115", "C135", "C155"],
        power_nets=list(mb["power_nets"]) + ["VM_?", "VF_?", "U_?", "V_?", "W_?", "SW_?", "BUCK5_IN"],
        sections=[(t[0], t[1] + {"INPUTS": ["gylogic", "panel"], "USB": ["spare"]}.get(t[0], []))
                  for t in mb["sections"] if t[0] not in ("POWER 12V / 5V", "SPARE I/O")] + [("12V BUCK", ["power"]), ("5V BUCK", ["bucks"])]
        + [(names[s_], [f"gy{s_}", f"gy{s_}_pass", f"pwr{s_}", f"motor{s_}"]) for s_, _ in cxs],
    )
    return bd


# ========================================================================= HELPERS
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
