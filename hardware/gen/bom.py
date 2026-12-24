"""Bill of materials for the JLC control board, read from the built PCB so it always matches the layout.

    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/bom.py

Writes hardware/bom-control.md (grouped, for people) and hardware/out/jlc/picklereef-control-bom.csv (JLC assembly format:
Comment, Designator, Footprint, LCSC). LCSC numbers come from the JLC table below; check stock before ordering. Through-hole parts are listed for hand soldering unless you pay for JLC THT assembly.
"""
import collections
import csv
import pathlib

import pcbnew

HW = pathlib.Path(__file__).resolve().parents[1]
PCB = HW / "kicad" / "picklereef-control" / "picklereef-control.kicad_pcb"

NOTES = {
    "ESP32-S3-WROOM-1U-N16": "External antenna version (U.FL), needs a U.FL to SMA pigtail and a 2.4 GHz antenna. Buy separately (LCSC C3013946) and hand solder: JLC only places it under Standard PCBA. Pads are bare (no paste); feed solder into the ground pad through the 0.7 mm holes from the back.",
    "DRV10987SPWPR": "Sensorless BLDC pump driver. Program its EEPROM once over I2C (analog speed mode, start-up).",
    "DRV8871DDAR ROLLER": "Roller H-bridge, current limit set by R45 22k on ILIM (about 2.9 A).",
    "DRV8871DDAR ATO": "ATO H-bridge, current limit set by R46 47k on ILIM (about 1.4 A; the pump draws 0.4 A).",
    "INA226AIDGSR": "Pump current and voltage monitor, I2C address 0x40.",
    "TCA9555PWR": "16-bit I2C IO expander (0x20): floats, buttons and the three drive fault lines; INT to IO7.",
    "220u 25V": "Low-ESR, 105 C, 8 mm radial (for example Panasonic FR or Rubycon ZLH). C2/C3 are the buck output caps.",
    "220u 50V low-ESR": "Drive VM bulk: 10 mm radial, 105 C, ripple rating 1 A or more (for example Panasonic EEU-FR1H221). Hand-soldered.",
    "MCF8316DVRGFR": "TI VQFN-40 RGF, 7 x 5 mm. 8 A peak, 80 W per channel. Same register map as the MCF8315C except the 3-bit lock modes (firmware handles it).",
    "47uH": "Bourns SRN6045TA-470M (or equal): saturation current 0.7 A or more (the drive buck current limit is 600 mA).",
    "7.5A mini blade": "Brown ATM mini blade, 32 V DC. 2.3 x the 3.3 A of an 80 W pump.",
    "100u 50V": "Low-ESR, 105 C, 8 mm radial. C20/C21 are the buck input bulk caps, C115/C135/C155 the drive blocks' VM bulk.",
    "P6KE36A": "600 W TVS, 30.8 V stand-off (clear of a 28.8 V lead-acid UPS charge), clamps about 50 V at 12 A, on the 24 V input. Band (cathode) to +24V.",
    "WS2812D-F5": "5 mm through-hole addressable RGB LED. Check the lead order on the part (DIN, VDD, GND, DOUT; VDD is the longest lead) against the silk pin-1 mark.",
    "LM2596S-12": "24 V to 12 V buck (motors, mains-board relay coils).",
    "LM2596S-5.0": "24 V to 5 V buck (logic, 3.3 V LDO).",
    "AP2114H-3.3": "3.3 V LDO for the ESP32 module.",
    "USBLC6-2SC6": "USB ESD protection.",
    "IRF4905": "Reverse-polarity protection on the 24 V input.",
}


# JLC part choices, keyed by the board value. LCSC numbers here came back from JLC's own BOM matcher
# (hardware/out/jlc/picklereef-control-bom-JLCPCB Assembly Order.xls, 2026-12-13); anything without one goes to the
# matcher with a clean comment (manufacturer part number or plain value) so it can find a match.
JLC = {
    "100n": ("100nF 50V X7R 0805", "C49678"), "100n/50V": ("100nF 50V X7R 0805", "C49678"),
    "1n": ("1nF 50V X7R 0805", "C46653"), "10n/50V": ("10nF 50V X7R 0805", "C1710"),
    "1u": ("1uF 50V X7R 0805", "C28323"), "10u": ("10uF 25V X5R 0805", "C15850"),
    "10u/10V": ("10uF 25V X5R 0805", "C15850"),
    "10u/50V": ("10uF 100V X7R 1210", "C5156756"), "10u 50V": ("10uF 100V X7R 1210", "C5156756"),
    "100k": ("100k 1% 0805", "C149504"), "4k7": ("4.7k 1% 0805", "C17673"), "10k": ("10k 1% 0805", "C17414"),
    "1k": ("1k 1% 0805", "C17513"), "2k2": ("2.2k 1% 0805", "C17520"), "20k": ("20k 1% 0805", "C4328"),
    "100R": ("100R 1% 0805", "C17408"), "22k": ("22k 1% 0805", "C17560"), "47k": ("47k 1% 0805", "C17713"), "10R": ("10R 0805", "C17415"),
    "5k1": ("5.1k 1% 0805", "C27834"), "22R": ("22R 1% 0805", "C17561"),
    "1N4148W": ("1N4148W", "C81598"), "SS54C": ("SS54C", "C16103"),
    "68uH 3A": ("68uH 3.8A 12x12 shielded", "C5123084"), "68uH 4A": ("68uH 3.8A 12x12 shielded", "C5123084"),
    "ESP32-S3-WROOM-1U-N16R8": ("ESP32-S3-WROOM-1U-N16R8", "C3013946"),
    "LM2596S-12": ("LM2596S-12", "C5349986"), "LM2596S-5.0": ("LM2596S-5.0", "C5276750"),
    "DRV10987SPWPR": ("DRV10987SPWPR", "C701770"), "INA226AIDGSR": ("INA226AIDGSR", "C49851"),
    "AMS1117-3.3": ("AMS1117-3.3", "C6186"), "USBLC6-2SC6": ("USBLC6-2SC6", "C2827654"),
    # no match yet: clean comments for the matcher
    "220u 25V": ("25TGV220M8X10.5", "C239321"), "220u 16V": ("220uF 16V 8x10 SMD electrolytic", ""),
    "100u 50V": ("RVT1H101M0810", "C970687"), "100u 25V": ("100uF 25V 8x10 SMD electrolytic", ""),
    "100u/35V": ("100uF 35V 8x10 SMD electrolytic", ""), "SMBJ28A TVS": ("SMBJ28A", "C20623778"),
    "SS54 flyback": ("SS54", "C22452"), "SS14 (USB power OR-in)": ("SS14", "C2480"),
    "USB-C (flash + serial)": ("TYPE-C-31-M-12", "C165948"), "47uH 1.15A": ("SRN6045TA-470M", "C5151734"),
    "2N7002 aux": ("2N7002", "C8545"), "2N7002 overfill cut-off": ("2N7002", "C8545"), "5mR 1% 2W 2512 shunt": ("HoJLR2512-3W-5mR-1%", "C2903482"),
    "RESET": ("SKRTLAE010", "C110292"), "BOOT": ("SKRTLAE010", "C110292"),   # side push, on the front edge
    "DRV8871DDAR ROLLER": ("DRV8871DDAR", "C75864"), "DRV8871DDAR ATO": ("DRV8871DDAR", "C75864"),
    "BZT52C15 15V": ("BZT52C15", "C19077412"),
    "WS2812B status": ("XL-5050RGBC-WS2812B", "C2843785"),
}


def kind(fp):
    attrs = fp.GetAttributes()
    if attrs & pcbnew.FP_BOARD_ONLY or fp.GetReference().startswith("H"):
        return None
    if attrs & pcbnew.FP_EXCLUDE_FROM_POS_FILES:
        return "HAND"  # SMD, but left off the JLC order (fitted by hand)
    return "SMD" if attrs & pcbnew.FP_SMD else "THT"


def main():
    board = pcbnew.LoadBoard(str(PCB))
    groups = collections.OrderedDict()
    for fp in sorted(board.GetFootprints(), key=lambda f: f.GetReference()):
        k = kind(fp)
        if k is None:
            continue
        key = (k, fp.GetValue(), fp.GetFPID().GetLibItemName().wx_str())
        groups.setdefault(key, []).append(fp.GetReference())

    def natural(r):
        head = r.rstrip("0123456789")
        return head, int(r[len(head):] or 0)

    out = HW / "out" / "jlc"
    out.mkdir(parents=True, exist_ok=True)
    with open(out / "picklereef-control-bom.csv", "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["Comment", "Designator", "Footprint", "LCSC"])
        merged = collections.OrderedDict()  # lines that resolve to the same LCSC part become one line
        for (k, value, fpn), refs in groups.items():
            if k == "SMD":
                comment, lcsc = JLC.get(value, (value, ""))
                # the table is keyed by value only: a part number for one package must not land on another size
                # (the drive blocks' 100 n are 0402, the table's 100 n is 0805), so drop it and name the real size
                pkgs = ("0402", "0603", "0805", "1206", "1210", "2512")
                said = next((p for p in pkgs if p in comment), None)
                real = next((p for p in pkgs if f"_{p}_" in fpn), None)
                if said and real and said != real:
                    comment, lcsc = f"{value} {real}", ""
                key = (lcsc, fpn) if lcsc else (comment, fpn)
                row = merged.setdefault(key, [comment, [], fpn, lcsc])
                row[1] += refs
        for comment, refs, fpn, lcsc in merged.values():
            w.writerow([comment, ",".join(sorted(refs, key=natural)), fpn, lcsc])

    lines = ["# PickleReef V2 control board: bill of materials", "",
             "Generated by `hardware/gen/bom.py` from the routed PCB; regenerate it after any board change. "
             "The mains board has its own BOM in `mains-board.md`.", "",
             "SMD parts are for JLC assembly (`out/jlc/picklereef-control-bom.csv`, with LCSC numbers; check stock "
             "before ordering). Through-hole parts are hand soldered, or JLC THT assembly at extra cost.", ""]
    for k, title in (("SMD", "SMD (JLC assembly)"), ("HAND", "SMD, hand soldered (not in the JLC order)"),
                     ("THT", "Through-hole (hand solder)")):
        lines += [f"## {title}", "", "| Qty | Value | Footprint | References | Notes |", "|---|---|---|---|---|"]
        rows = [(v, fpn, sorted(r, key=natural)) for (kk, v, fpn), r in groups.items() if kk == k]
        rows.sort(key=lambda t: natural(t[2][0]))
        for v, fpn, refs in rows:
            lines.append(f"| {len(refs)} | {v} | {fpn} | {', '.join(refs)} | {next((t for kk2, t in NOTES.items() if v.startswith(kk2)), '')} |")
        lines.append("")
    lines += ["## Off-board", "",
              "Everything else wired to the control board. The case itself (printed parts, fasteners, the earth "
              "leads) is in `bom-case.md`; the mains board's parts and powerCONs are in `mains-board.md`.", "",
              "| Qty | Part | Notes |", "|---|---|---|",
              "| 1 | 15 A mini blade fuse (ATM) | F1, 24 V input |",
              "| 2 | 2 A mini blade fuse (ATM) | F3 / F4, 12 V and 5 V buck inputs |",
              "| 3 | 7.5 A mini blade fuse (ATM) | F102-F104, Gyre A, Gyre B, return pump |",
              "| 1 | TO-220 bolt-on heatsink, 15 x 20 x 10 mm, M3 screw and nut | Q1 reverse-polarity FET |",
              "| 1 | U.FL to RP-SMA bulkhead pigtail + 2.4 GHz RP-SMA antenna | WROOM-1U antenna, through the front panel |",
              "| 1 | 2.42\" 128 x 64 OLED, SSD1309, **4-pin I2C version** (GND VCC SCL SDA), 3.3-5 V | 4-way XH lead to J24 (its own pin order; mux channel 3, address 0x3C). Avoid the 7-pin SPI/I2C modules: they need resistors moved and a reset line |",
              "| 1 | EC11 push-button rotary encoder module (round breakout) + knob | 5-way lead to J12 (GND, S1, S2, KEY, 3V3) |",
              "| 1 | USB-C panel breakout | 4-way lead to J23 (V, D-, D+, G) |",
              "| 1 | Mains link lead: 2 Molex Micro-Fit 3.0 8-way receptacles (43025-0800), 16 female crimps (43030-0007, "
              "20-24 AWG), 8 cores 0.25-0.5 mm2 | J17 to mains J1, crimped straight through (pin n to pin n) |",
              "| 6 | GX12 2-pin panel jack + plug | Roller float, ATO min, ATO max, skimmer overflow float, roller motor, ATO pump |",
              "| 4 | GX12 3-pin panel jack + plug | DS18B20 heater 1, heater 2, ambient; flow sensor |",
              "| 1 | GX12 4-pin panel jack + plug | Roller encoder |",
              "| 3 | GX16 4-pin panel jack + plug | Gyre A, Gyre B, return pump (U/V/W; pin 4 spare) |",
              "| 1 | GX16 2-pin panel jack + plug | 24 V in, lead to J1 (at least 0.75 mm2). Sellers list 5-7 A per pin: "
              "enough for the typical 4.2 A, not the 10 A worst case (see docs/power-budget.md) |",
              "| 4 | JST XH 2-pin housing + crimps | J11, J15, J16, J22 (floats) |",
              "| 4 | JST XH 3-pin housing + crimps | J8, J9, J10 (DS18B20), J14 (flow) |",
              "| 2 | JST XH 4-pin housing + crimps | J13 (roller encoder), J24 (display) |",
              "| 1 | JST XH 5-pin housing + crimps | J12 (menu knob) |",
              "| 1 | 1x4 2.54 mm socket lead | J23, USB-C panel |", "",
              "The XH housings and crimps above come from one kit: a 1350-piece JST XH kit (XH-2Y to XH-7Y housings, "
              "800 SXH-type female crimps, plus straight and right-angle headers as spares). XH is 2.50 mm pitch; "
              "kits sold as \"XH 2.54\" are the same part. Not PH (2.0 mm).", "",
              "## Tools", "",
              "| Qty | Tool | Use |", "|---|---|---|",
              "| 1 | Preciva ratchet crimper for open-barrel terminals, 0.08-1 mm2 (28-18 AWG), SN-28B type "
              "(Amazon UK B0CH37171Q) | JST XH crimps: conductor tabs in the smallest die that closes them, "
              "insulation tabs one size up |",
              "| - | Insulated-terminal ratchet crimper (already owned) | Mains leads: 6.3 mm receptacles, M4 ring, "
              "see bom-case.md |", ""]
    (HW / "bom-control.md").write_text("\n".join(lines), encoding="utf-8")
    print(f"{sum(len(r) for r in groups.values())} parts in {len(groups)} lines -> bom-control.md, out/jlc/picklereef-control-bom.csv")


if __name__ == "__main__":
    main()
