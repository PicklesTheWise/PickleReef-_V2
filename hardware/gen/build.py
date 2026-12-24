"""Generate the PickleReef V2 KiCad projects (schematic + PCB) from boards.py.

Run with KiCad's bundled Python (it needs pcbnew):
    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/build.py

WARNING: this overwrites the .kicad_sch / .kicad_pcb / .kicad_pro files of both projects.
Once you start hand-routing in KiCad, stop regenerating the PCB, or pass --sch-only.
"""
import json
import math
import os
import sys
import uuid
from pathlib import Path

import pcbnew

sys.path.insert(0, str(Path(__file__).parent))
import boards  # noqa: E402
import schematic  # noqa: E402

HERE = Path(__file__).resolve().parent
KICAD_DIR = HERE.parent / "kicad"
LIB_DIR = KICAD_DIR / "lib"
STOCK_FP = Path(os.environ.get("KICAD10_FOOTPRINT_DIR", "C:/Program Files/KiCad/10.0/share/kicad/footprints"))
ORIGIN = (20.0, 20.0)  # board top-left corner on the PCB page (mm)
DATE = "2026-12-11"
REV = "0.1"


def uid():
    return str(uuid.uuid4())


def q(s):
    return '"' + str(s).replace("\\", "\\\\").replace('"', '\\"') + '"'


def f(v):
    return f"{v:.4f}".rstrip("0").rstrip(".") if isinstance(v, float) else str(v)


# =============================================================== custom footprints
def fp_text(name, pads, body, notes=(), attr="through_hole", model=None, crt=0.5):
    """pads: (num, x, y, size, drill, shape). body: (x1, y1, x2, y2). model: STEP path, origin on the footprint's."""
    x1, y1, x2, y2 = body
    out = [f'(footprint {q(name)}', '  (version 20240108)', '  (generator "picklereef_gen")', '  (layer "F.Cu")',
           f'  (property "Reference" "REF**" (at {f(x1)} {f(y1 - 1.5)} 0) (layer "F.SilkS") '
           f'(effects (font (size 1 1) (thickness 0.15)) (justify left)))',
           f'  (property "Value" {q(name)} (at {f(x1)} {f(y2 + 1.5)} 0) (layer "F.Fab") '
           f'(effects (font (size 1 1) (thickness 0.15)) (justify left)))',
           f'  (attr {attr})']
    for lay, w, m in (("F.SilkS", 0.12, 0.0), ("F.Fab", 0.1, 0.0), ("F.CrtYd", 0.05, crt)):
        out.append(f'  (fp_rect (start {f(x1 - m)} {f(y1 - m)}) (end {f(x2 + m)} {f(y2 + m)}) '
                   f'(stroke (width {w}) (type solid)) (fill none) (layer {q(lay)}))')
    for i, (txt, tx, ty) in enumerate(notes):
        out.append(f'  (fp_text user {q(txt)} (at {f(tx)} {f(ty)} 0) (layer "F.Fab") '
                   f'(effects (font (size 0.8 0.8) (thickness 0.12)) (justify left)))')
    for num, x, y, size, drill, shape in pads:
        out.append(f'  (pad {q(num)} thru_hole {shape} (at {f(x)} {f(y)}) (size {f(size)} {f(size)}) '
                   f'(drill {f(drill)}) (layers "*.Cu" "*.Mask"))')
    for mdl, (ox, oy, oz) in ([(model, (0, 0, 0))] if isinstance(model, str) else (model or [])):
        out.append(f'  (model {q(mdl)} (offset (xyz {f(ox)} {f(oy)} {f(oz)})) (scale (xyz 1 1 1)) (rotate (xyz 0 0 0)))')
    out.append(")")
    return "\n".join(out) + "\n"


def write_custom_footprints():
    pretty = LIB_DIR / "picklereef.pretty"
    pretty.mkdir(parents=True, exist_ok=True)
    # Omron G3MB-202P (SIP-4): 1,2 = load, 3 = +, 4 = -. PITCHES MUST BE VERIFIED.
    pads = [("1", 0, 0, 2.4, 1.1, "rect"), ("2", 7.62, 0, 2.4, 1.1, "circle"),
            ("3", 12.7, 0, 2.0, 1.0, "circle"), ("4", 15.24, 0, 2.0, 1.0, "circle")]
    (pretty / "SSR_Omron_G3MB-202P.kicad_mod").write_text(fp_text(
        "SSR_Omron_G3MB-202P", pads, (-4.6, -2.65, 19.9, 2.65),
        notes=[("G3MB-202P  VERIFY pitch", -4, -1.5)], model=_OWN + "SSR_Omron_G3MB-202P.step"))
    # Phoenix MCD 1,5/n-G1-3,81: two-level pluggable header, 3.81 mm pitch, both levels' plug faces flush (from
    # Phoenix's Eagle libraries 1843091 / 1843114). Pins 1..n = upper level (back row), n+1..2n = lower level (front row,
    # 12.7 mm nearer the face). Origin on pin 1; the plug face is 20.7 mm in +y. Body 3.81 (n - 1) + 5.2 wide, 21.9 deep,
    # 22.7 mm tall. STEP: Phoenix's own model.
    for n, item in ((4, "1843091"), (6, "1843114")):
        name = f"PhoenixContact_MCD_1,5_{n}-G1-3,81_2x{n}_P3.81mm_Horizontal"
        pads = [(str(i + 1), i * 3.81, 0.0, 1.8, 1.2, "rect" if i == 0 else "circle") for i in range(n)]
        pads += [(str(n + i + 1), i * 3.81, 12.7, 1.8, 1.2, "circle") for i in range(n)]
        (pretty / f"{name}.kicad_mod").write_text(fp_text(
            name, pads, (-2.6, -1.2, 3.81 * (n - 1) + 2.6, 20.7), notes=[(f"MCD 1,5/{n}-G1-3,81 ({item})", -2, 6)],
            model=[(_OWN + f"PhoenixContact_MCD_1,5_{n}-G1-3,81_{item}.step", (-2.3, -20.7, 0))], crt=0.0))   # courtyard = body: they clip together side by side
    # Phoenix SMKDS 2,5/2-5,08 (1705469): fixed PCB screw terminal, 45 deg wire entry, 20 A, 19.6 mm tall (from
    # Phoenix's Eagle library and STEP). Origin on pin 1, pins along +x; the body (-3.1..7.61 in x) overhangs the pins 5.43 mm in -y and 8.82 mm
    # in +y, the wire-entry side (as KiCad's MKDS footprints, whose wire entry is also +y). 1.4 mm drill.
    # STEP: Phoenix's own model (its pin 1 at (2.525, 6.82), y up), re-coloured.
    name = "PhoenixContact_SMKDS_2,5_2-5,08_1x02_P5.08mm_45deg"
    (pretty / f"{name}.kicad_mod").write_text(fp_text(
        name, [("1", 0.0, 0.0, 2.6, 1.4, "rect"), ("2", 5.08, 0.0, 2.6, 1.4, "circle")], (-3.1, -5.43, 7.61, 8.82),
        notes=[("SMKDS 2,5/2-5,08 (1705469)", -2, 4)], model=[(_OWN + "PhoenixContact_SMKDS_2,5_2-5,08_1705469.step", (-2.525, -6.82, 0))]))


# =============================================================== symbols
def symbol_key(part):
    return (part.symbol, tuple((n, nm) for n, nm, _ in part.pins))


def build_symbol_table(all_parts):
    """Returns {key: symbol_name}. Parts with the same base name but different pins get a suffix."""
    table, used = {}, {}
    for p in all_parts:
        k = symbol_key(p)
        if k in table:
            continue
        base = p.symbol
        used[base] = used.get(base, 0) + 1
        table[k] = base if used[base] == 1 else f"{base}_{used[base]}"
    return table


def sym_geometry(pins):
    """Return (pin list [(num, name, x, y, angle)], rect, show_names)."""
    G = 2.54
    if len(pins) == 2:
        polar = pins[0][1] != "~"
        return ([(pins[0][0], pins[0][1], -5.08, 0.0, 0), (pins[1][0], pins[1][1], 5.08, 0.0, 180)],
                (-2.54, 1.27, 2.54, -1.27), polar)
    n = len(pins)
    nl = math.ceil(n / 2)
    left, right = pins[:nl], pins[nl:]
    longest = max(len(nm) for _, nm, *_ in pins)
    half = max(7.62, math.ceil((longest * 1.27 + 2.54) / G) * G)
    rows = max(len(left), len(right))
    top = rows * G / 2
    top = math.ceil(top / G) * G
    out = []
    for i, (num, nm, *_) in enumerate(left):
        out.append((num, nm, -(half + G), top - (i + 1) * G, 0))
    for i, (num, nm, *_) in enumerate(right):
        out.append((num, nm, half + G, top - (i + 1) * G, 180))
    return out, (-half, top, half, top - (rows + 1) * G), True


def lib_symbol_sexpr(name, pins, prefixed):
    geo, (rx1, ry1, rx2, ry2), show = sym_geometry(pins)
    full = f"picklereef:{name}" if prefixed else name
    hide_names = "" if show else " (hide yes)"
    s = [f'(symbol {q(full)} (pin_names (offset 0.508){hide_names}) (pin_numbers (hide yes)) '
         f'(exclude_from_sim no) (in_bom yes) (on_board yes)',
         f'  (property "Reference" "U" (at 0 {f(ry1 + 1.27)} 0) (effects (font (size 1.27 1.27))))',
         f'  (property "Value" {q(name)} (at 0 {f(ry2 - 1.27)} 0) (effects (font (size 1.27 1.27))))',
         '  (property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))',
         '  (property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))',
         '  (property "Description" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))',
         f'  (symbol {q(name + "_0_1")} (rectangle (start {f(rx1)} {f(ry1)}) (end {f(rx2)} {f(ry2)}) '
         f'(stroke (width 0.254) (type default)) (fill (type background))))',
         f'  (symbol {q(name + "_1_1")}']
    for num, nm, x, y, ang in geo:
        s.append(f'    (pin passive line (at {f(x)} {f(y)} {ang}) (length 2.54) '
                 f'(name {q(nm)} (effects (font (size 1.016 1.016)))) '
                 f'(number {q(num)} (effects (font (size 1.016 1.016)))))')
    s.append("  )")
    s.append(")")
    return "\n".join(s)


def write_symbol_lib(table, all_parts):
    seen, chunks = set(), []
    for p in all_parts:
        name = table[symbol_key(p)]
        if name in seen:
            continue
        seen.add(name)
        chunks.append(lib_symbol_sexpr(name, p.pins, prefixed=False))
    (LIB_DIR / "picklereef.kicad_sym").write_text(
        '(kicad_symbol_lib (version 20231120) (generator "picklereef_gen")\n' + "\n".join(chunks) + "\n)\n")


# =============================================================== schematic
# Old flat schematic (generic boxes joined by net labels), no longer called: schematic.py writes it now.
def write_schematic(bd, table, proj_dir, sym_uuids):
    root = uid()
    groups = {}
    for p in bd["parts"]:
        groups.setdefault(p.group, []).append(p)
    items, lib_needed = [], {}
    col_w, gap, max_h = 101.6, 7.62, 330.2
    x0, y0 = 25.4, 30.48
    cx, cy, colmax = x0, y0, 0.0
    max_x = max_y = 0.0
    for gname, parts in groups.items():
        if cy > y0 and cy + 20 > max_h:
            cx, cy = cx + col_w, y0
        items.append(f'(text {q(gname.upper())} (exclude_from_sim no) (at {f(cx)} {f(cy)} 0) '
                     f'(effects (font (size 2.54 2.54) bold) (justify left bottom)) (uuid {q(uid())}))')
        cy += 7.62
        for p in parts:
            name = table[symbol_key(p)]
            lib_needed[name] = p.pins
            geo, (rx1, ry1, rx2, ry2), _ = sym_geometry(p.pins)
            h = ry1 - ry2
            if cy + h > max_h:
                cx, cy = cx + col_w, y0 + 7.62
            ax = cx + 38.1
            ay = cy + ry1 + 2.54
            ay = round(ay / 1.27) * 1.27
            su = sym_uuids[p.ref]
            props = [("Reference", p.ref, ax + rx2 + 1.27, ay - ry1 - 0.5, False),
                     ("Value", p.value, ax + rx2 + 1.27, ay - ry1 + 1.5, False),
                     ("Footprint", p.footprint, ax, ay, True), ("Datasheet", "~", ax, ay, True),
                     ("Description", "", ax, ay, True)]
            pr = "".join(
                f' (property {q(k)} {q(v)} (at {f(px)} {f(py)} 0) (effects (font (size 1.27 1.27))'
                f'{" (hide yes)" if hid else " (justify left)"}))' for k, v, px, py, hid in props)
            pins = "".join(f' (pin {q(n)} (uuid {q(uid())}))' for n, *_ in p.pins)
            items.append(f'(symbol (lib_id {q("picklereef:" + name)}) (at {f(ax)} {f(ay)} 0) (unit 1) '
                         f'(exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no) (uuid {q(su)}){pr}{pins} '
                         f'(instances (project {q(bd["name"])} (path {q("/" + root)} (reference {q(p.ref)}) (unit 1)))))')
            netmap = {n: net for n, _, net in p.pins}
            for num, nm, px, py, ang in geo:
                sx, sy = ax + px, ay - py
                net = netmap[num]
                if net is None:
                    items.append(f'(no_connect (at {f(sx)} {f(sy)}) (uuid {q(uid())}))')
                else:
                    la, just = (180, "right") if ang == 0 else (0, "left")
                    items.append(f'(label {q(net)} (at {f(sx)} {f(sy)} {la}) '
                                 f'(effects (font (size 1.27 1.27)) (justify {just} bottom)) (uuid {q(uid())}))')
            max_x, max_y = max(max_x, cx + col_w), max(max_y, cy + h + 10)
            cy += h + gap
        cy += 5.08
    W, H = max(420, math.ceil(max_x + 25)), max(297, math.ceil(max_y + 40))
    libs = "\n".join(lib_symbol_sexpr(n, pins, prefixed=True) for n, pins in lib_needed.items())
    doc = [f'(kicad_sch (version 20231120) (generator "picklereef_gen") (generator_version "1.0") (uuid {q(root)})',
           f'(paper "User" {W} {H})',
           f'(title_block (title {q(bd["title"])}) (date {q(DATE)}) (rev {q(REV)}) '
           f'(comment 1 "GENERATED by hardware/gen/build.py from boards.py - edit the data, not this file") '
           f'(comment 2 "Pin map: docs/io-budget.md"))',
           "(lib_symbols", libs, ")"] + items + [
              f'(sheet_instances (path "/" (page "1")))', ")"]
    (proj_dir / f'{bd["name"]}.kicad_sch').write_text("\n".join(doc) + "\n", encoding="utf-8")
    return root


# =============================================================== PCB
def mm(v):
    return pcbnew.FromMM(v)


def V(x, y):
    return pcbnew.VECTOR2I(mm(x + ORIGIN[0]), mm(y + ORIGIN[1]))


def load_fp(fpid):
    lib, name = fpid.split(":", 1)
    path = LIB_DIR / "picklereef.pretty" if lib == "picklereef" else STOCK_FP / f"{lib}.pretty"
    fp = pcbnew.FootprintLoad(str(path), name)
    if fp is None:
        raise SystemExit(f"footprint not found: {fpid}")
    if name in MODEL_OVERRIDES:  # stock footprint whose 3D model KiCad does not ship
        models = [m for m in fp.Models()]  # the SWIG list hands out copies: rebuild it
        fp.Models().clear()
        ov = MODEL_OVERRIDES[name]
        path, off, rot = (ov, None, None) if isinstance(ov, str) else ov
        for m in models[:1] if off is not None else models:
            m.m_Filename = path
            if off is not None:  # maker's model: its own origin and axes
                m.m_Offset = pcbnew.VECTOR3D(*off)
                m.m_Rotation = pcbnew.VECTOR3D(*rot)
            fp.Add3DModel(m)
    # FootprintLoad leaves the library nickname empty; set it, or "Update PCB from Schematic" sees every
    # footprint as different from its symbol's "Lib:Name" and wants to replace it
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp


# 3D models for stock footprints that point at a file KiCad does not ship. The STEP files in lib/3d are simple
# dimensioned stand-ins built in SolidCraft from each footprint's outline and pin positions (body size, height and
# colour right; no lettering or fine detail). The HSOP-8 points at the stock model of the same package.
_OWN = "${KIPRJMOD}/../lib/3d/"
MODEL_OVERRIDES = {
    "L_12x12mm_H8mm": _OWN + "L_12x12mm_H8mm.step",
    "ESP32-S3-WROOM-1U": _OWN + "ESP32-S3-WROOM-1U.step",
    "Fuseholder_Clip-5x20mm_Littelfuse_111_Inline_P20.00x5.00mm_D1.05mm_Horizontal": _OWN + "Fuseholder_Clip-5x20mm.step",
    "USB_C_Receptacle_HRO_TYPE-C-31-M-12": _OWN + "USB_C_HRO_TYPE-C-31-M-12.step",
    "SW_Push_1P1T_XKB_TS-1187A": _OWN + "SW_TS-1187A.step",
    "SW_Push_1P1T-MP_NO_Horizontal_Alps_SKRTLAE010": _OWN + "SW_SKRTLAE010.step",   # stand-in, KiCad has none
    "TerminalBlock_MetzConnect_Type175_RT02702HBLC_1x02_P7.50mm_Horizontal":
        _OWN + "TerminalBlock_MetzConnect_Type175_RT02702HBLC.step",
    "TerminalBlock_MetzConnect_Type175_RT02703HBLC_1x03_P7.50mm_Horizontal":   # 2-way stand-in plus one pitch
        _OWN + "TerminalBlock_MetzConnect_Type175_RT02703HBLC.step",
    # Molex's own 43045-0812 model (origin at the body centre, body bottom at z -4.955, pegs on its +y side):
    # turned 180 deg and moved to the footprint's pin field centre (pin 1 at the footprint origin)
    "Molex_Micro-Fit_3.0_43045-0812_2x04_P3.00mm_Vertical":
        (_OWN + "Molex_Micro-Fit_3.0_43045-0812.step", (4.5, -1.5, 4.955), (0, 0, 180)),
    "Texas_HSOP-8-1EP_3.9x4.9mm_P1.27mm":
        "${KICAD10_3DMODEL_DIR}/Package_SO.3dshapes/HSOP-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.1mm.step",
}


# Mini blade fuses: the holder's stock model is empty, so each holder also gets a fuse in its rating's standard colour
# (2 A grey, 4 A pink, 7.5 A brown, 10 A red, 15 A blue). The fuse models share the holder's origin and sit seated in its slots.
FUSE_MODELS = {"2A": "Fuse_Mini_Blade_2A_grey.step", "4A": "Fuse_Mini_Blade_4A_pink.step",
               "7.5A": "Fuse_Mini_Blade_7.5A_brown.step", "10A": "Fuse_Mini_Blade_10A_red.step",
               "15A": "Fuse_Mini_Blade_15A_blue.step"}


def add_fuse_model(fp, part):
    if not part.footprint.endswith("Fuseholder_Blade_Mini_Keystone_3568"):
        return
    rating = part.value.split()[0]
    if rating not in FUSE_MODELS:
        raise SystemExit(f"{part.ref}: no fuse model for rating {rating!r}")
    m = pcbnew.FP_3DMODEL()
    m.m_Filename = _OWN + FUSE_MODELS[rating]
    fp.Add3DModel(m)


def add_heatsink(fp):
    """Bolt-on TO-220 heatsink (15 wide x 20 tall x 10 deep, M3 through the tab) on a TO-220 Vertical footprint:
    its 3D model, and its outline behind the tab on the silk so the space stays clear (the outline is part of the
    footprint, so the section box grows round it). Footprint frame: pin 1 at the origin, tab face at y -3.19."""
    m = pcbnew.FP_3DMODEL()
    m.m_Filename = _OWN + "Heatsink_TO220_15x20x10.step"
    fp.Add3DModel(m)
    s = pcbnew.PCB_SHAPE(fp, pcbnew.SHAPE_T_RECT)
    s.SetStart(pcbnew.VECTOR2I(mm(-4.96), mm(-10.69)))
    s.SetEnd(pcbnew.VECTOR2I(mm(10.04), mm(-3.19)))
    s.SetLayer(pcbnew.F_SilkS)
    s.SetWidth(mm(0.12))
    fp.Add(s)


def bbox_mm(fp):
    try:
        bb = fp.GetBoundingBox(False)
    except TypeError:
        bb = fp.GetBoundingBox()
    return (pcbnew.ToMM(bb.GetX()), pcbnew.ToMM(bb.GetY()), pcbnew.ToMM(bb.GetWidth()), pcbnew.ToMM(bb.GetHeight()))


DRILLS = [0.8, 1.0, 1.3, 1.5, 2.0, 2.5, 3.0, 3.2, 3.5, 4.0]


def cnc_pads(fp, mains_nets):
    """Snap drills to the CNC drill set and grow THT pads (0.5 mm annular, 0.7 mm for mains, min 1.8 mm),
    but never beyond (pin pitch - 0.5 mm) so neighbouring pads keep a milling gap."""
    pads = list(fp.Pads())
    pos = [(pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y)) for p in pads]
    for i, pad in enumerate(pads):
        if pad.GetAttribute() != pcbnew.PAD_ATTRIB_PTH:
            continue
        d = pcbnew.ToMM(pad.GetDrillSizeX())
        if pad.GetDrillSizeX() == pad.GetDrillSizeY():
            nd = next((x for x in DRILLS if x >= d - 0.05), d)
            pad.SetDrillSize(pcbnew.VECTOR2I(mm(nd), mm(nd)))
            d = nd
        s = pad.GetSize(pcbnew.F_Cu)
        sx, sy = pcbnew.ToMM(s.x), pcbnew.ToMM(s.y)
        need = max(d + (1.4 if pad.GetNetname() in mains_nets else 1.0), 1.8)
        pitch = min((math.dist(pos[i], pos[j]) for j in range(len(pads))
                     if j != i and pads[j].GetNumber() != pad.GetNumber()), default=99.0)
        need = min(need, pitch - 0.5)
        nx, ny = max(sx, need), max(sy, need)
        if (nx, ny) != (sx, sy):
            pad.SetSize(pcbnew.F_Cu, pcbnew.VECTOR2I(mm(nx), mm(ny)))


def trim_skrtlae010(fp):
    """KiCad's SKRTLAE010 land pattern puts the outer contact pads 0.10 mm and the mounting pads 0.15 mm from the
    Ø0.9 locating-peg holes, under the 0.25 mm hole-to-copper rule. Trim the copper on the side facing each peg
    (the inner edges stay put, so the leads and tabs still land on their pads): outer contacts 0.75 -> 0.57 mm wide,
    mounting pads 0.9 -> 0.78 mm tall. Works on the footprint's own (unrotated) pad positions."""
    if "SKRTLAE010" not in fp.GetFPID().GetLibItemName().wx_str():
        return
    for p in fp.Pads():
        if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            continue
        pos = p.GetFPRelativePosition()
        x, y = pcbnew.ToMM(pos.x), pcbnew.ToMM(pos.y)
        sz = p.GetSize(pcbnew.F_Cu)
        sx, sy = pcbnew.ToMM(sz.x), pcbnew.ToMM(sz.y)
        sgn = 1 if x > 0 else -1
        if p.GetNumber() == "1" and abs(sx - 0.75) < 1e-3:  # outer contacts at x ±1.225, 0.75 wide
            p.SetSize(pcbnew.F_Cu, pcbnew.VECTOR2I(mm(0.57), mm(sy)))
            p.SetFPRelativePosition(pcbnew.VECTOR2I(mm(sgn * (abs(x) - 0.09)), mm(y)))
        elif p.GetNumber() == "MP" and abs(sy - 0.9) < 1e-3:  # mounting tabs at y 1.05, 0.9 tall
            p.SetSize(pcbnew.F_Cu, pcbnew.VECTOR2I(mm(sx), mm(0.78)))
            p.SetFPRelativePosition(pcbnew.VECTOR2I(mm(x), mm(y + 0.06)))


def add_rect(board, x1, y1, x2, y2, layer, width=0.1):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_RECT)
    s.SetStart(V(x1, y1))
    s.SetEnd(V(x2, y2))
    s.SetLayer(layer)
    s.SetWidth(mm(width))
    board.Add(s)


def add_box_gapped(board, x1, y1, x2, y2, layer, width, holes, r=3.4, rects=(), rgap=0.6):
    """Silk rectangle whose edges break where they cross a mounting hole (circle radius r round each hole) or run
    through a part (rects: courtyard boxes x0, y0, x1, y1; the break leaves rgap either side)."""
    import math
    edges = [((x1, y1), (x2, y1)), ((x2, y1), (x2, y2)), ((x2, y2), (x1, y2)), ((x1, y2), (x1, y1))]
    for (ax, ay), (bx, by) in edges:
        ln = math.hypot(bx - ax, by - ay)
        cuts = []
        for rx0, ry0, rx1, ry1 in rects:  # the edges are axis-aligned
            if ay == by and ry0 < ay < ry1:
                lo, hi = sorted(((rx0 - rgap - ax) * (1 if bx > ax else -1), (rx1 + rgap - ax) * (1 if bx > ax else -1)))
            elif ax == bx and rx0 < ax < rx1:
                lo, hi = sorted(((ry0 - rgap - ay) * (1 if by > ay else -1), (ry1 + rgap - ay) * (1 if by > ay else -1)))
            else:
                continue
            if hi > 0 and lo < ln:
                cuts.append((max(lo, 0.0), min(hi, ln)))
        for hx, hy in holes:  # parametric interval of the edge inside the circle
            t0 = ((hx - ax) * (bx - ax) + (hy - ay) * (by - ay)) / ln  # distance along the edge to the foot point
            d2 = (hx - ax) ** 2 + (hy - ay) ** 2 - t0 ** 2
            if d2 < r * r:
                h = math.sqrt(r * r - d2)
                if t0 + h > 0 and t0 - h < ln:  # only holes that actually reach this edge, not its extension
                    cuts.append((max(t0 - h, 0.0), min(t0 + h, ln)))
        pos = 0.0
        for c0, c1 in sorted(cuts) + [(ln, ln)]:
            if c0 > pos + 0.05 and pos < ln:
                e = min(c0, ln)
                sg = pcbnew.PCB_SHAPE(board)
                sg.SetShape(pcbnew.SHAPE_T_SEGMENT)
                sg.SetStart(V(ax + (bx - ax) * pos / ln, ay + (by - ay) * pos / ln))
                sg.SetEnd(V(ax + (bx - ax) * e / ln, ay + (by - ay) * e / ln))
                sg.SetLayer(layer)
                sg.SetWidth(mm(width))
                board.Add(sg)
            pos = max(pos, c1)


def draw_bitmap(board, img, x, y, w, pitch=0.05, layer=pcbnew.F_SilkS, rot=0):
    """Silk artwork from a black-on-white mask image: (x, y) is the top-left corner in board coords, w the width in mm.
    rot=90 turns it a quarter turn anticlockwise (reading upwards, like 90 deg text): it then spans w along y.
    The image is sampled on a `pitch` mm grid; black runs in each row become filled rectangles, and identical runs in
    consecutive rows are merged into one taller rectangle."""
    import wx
    _app = wx.App(False)
    im = wx.Image(str(Path(__file__).parent / img))
    iw, ih = im.GetWidth(), im.GetHeight()
    cols = int(w / pitch)
    rows = int(cols * ih / iw)
    def ink(c, r):
        px, py = min(int((c + 0.5) * iw / cols), iw - 1), min(int((r + 0.5) * ih / rows), ih - 1)
        return im.GetRed(px, py) < 128
    open_runs = {}  # (c0, c1) -> start row
    def emit(c0, c1, r0, r1):
        sh = pcbnew.PCB_SHAPE(board)
        sh.SetShape(pcbnew.SHAPE_T_RECT)
        sh.SetFilled(True)
        sh.SetWidth(0)
        sh.SetLayer(layer)
        if rot == 90:
            sh.SetStart(V(x + r0 * pitch, y + w - c1 * pitch))
            sh.SetEnd(V(x + r1 * pitch, y + w - c0 * pitch))
        else:
            sh.SetStart(V(x + c0 * pitch, y + r0 * pitch))
            sh.SetEnd(V(x + c1 * pitch, y + r1 * pitch))
        board.Add(sh)
    for r in range(rows + 1):
        runs = set()
        if r < rows:
            c = 0
            while c < cols:
                if ink(c, r):
                    c0 = c
                    while c < cols and ink(c, r):
                        c += 1
                    runs.add((c0, c))
                else:
                    c += 1
        for run in list(open_runs):
            if run not in runs:
                emit(run[0], run[1], open_runs.pop(run), r)
        for run in runs:
            open_runs.setdefault(run, r)


def add_text(board, txt, x, y, layer, size=1.5, mirror=False, angle=0):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(txt)
    t.SetPosition(V(x, y))
    if angle:
        t.SetTextAngle(pcbnew.EDA_ANGLE(angle, pcbnew.DEGREES_T))
    t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(size * 0.18))
    if mirror:
        t.SetMirrored(True)
    board.Add(t)


def build_pcb(bd, proj_dir, sym_uuids, root_uuid):
    pcb_path = proj_dir / f'{bd["name"]}.kicad_pcb'
    board = pcbnew.NewBoard(str(pcb_path))
    board.SetCopperLayerCount(bd.get("layers", 2))
    nets = sorted({net for p in bd["parts"] for _, _, net in p.pins if net})
    for n in nets:
        board.Add(pcbnew.NETINFO_ITEM(board, n))
    mains_nets = {n for n in nets if n.startswith(("AC_", "ACS_"))}

    problems = []
    cursors = {}
    placed = []
    gap = bd.get("gap", 1.5)
    W, H = bd["size"]
    for p in bd["parts"]:
        fp = load_fp(p.footprint)
        fp.SetReference(p.ref)
        fp.SetValue(p.value)
        fp.SetPath(pcbnew.KIID_PATH(sym_uuids[p.ref]))   # "/<sheet>/<symbol>" from schematic.write
        add_fuse_model(fp, p)
        if p.ref in bd.get("heatsinks", []):
            add_heatsink(fp)
        pinnet = {n: net for n, _, net in p.pins}
        padnames = {pad.GetNumber() for pad in fp.Pads()}
        for n in pinnet:
            if n not in padnames:
                problems.append(f"{p.ref}: symbol pin {n} has no pad in {p.footprint} (pads: {sorted(padnames)})")
        for pad in fp.Pads():
            net = pinnet.get(pad.GetNumber())
            if net:
                pad.SetNet(board.FindNet(net))
        if not bd.get("jlc"):
            cnc_pads(fp, mains_nets)
        else:  # JLC 2-layer: no drill under 0.3 mm (the module's thermal vias are 0.2)
            for pad in fp.Pads():
                if pad.GetAttribute() == pcbnew.PAD_ATTRIB_PTH and pad.GetDrillSizeX() < mm(0.3):
                    pad.SetDrillSize(pcbnew.VECTOR2I(mm(0.3), mm(0.3)))
                    pad.SetSize(pcbnew.F_Cu, pcbnew.VECTOR2I(mm(0.6), mm(0.6)))
        fp.SetOrientationDegrees(p.rot)
        board.Add(fp)  # must be on the board before Flip(), or pcbnew segfaults
        if p.side == "bottom" and not bd.get("jlc"):  # milled boards put SMD parts on the copper side
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        if p.at is not None:
            fp.SetPosition(V(*p.at))
            continue
        fp.SetPosition(V(0, 0))
        placed.append((p, fp, bbox_mm(fp)))

    # shelf-pack each group inside its region: tallest parts first, unless the region is
    # marked "ordered" (5th element), where the boards.py order is kept (edge connectors).
    order = {id(p): i for i, p in enumerate(bd["parts"])}
    ordered = lambda g: len(bd["regions"][g]) > 4 and bd["regions"][g][4] == "ordered"
    placed.sort(key=lambda t: (t[0].group, order[id(t[0])] if ordered(t[0].group) else -round(t[2][3], 1),
                               0 if ordered(t[0].group) else -t[2][2]))
    for p, fp, (bx, by, bw, bh) in placed:
        rx, ry, rw, rh = bd["regions"][p.group][:4]
        cur = cursors.setdefault(p.group, [rx, ry, 0.0])
        bx, by = bx - ORIGIN[0], by - ORIGIN[1]
        if getattr(p, "xmin", None) is not None:  # edge connector held over its own block
            cur[0] = max(cur[0], p.xmin)
        if cur[0] + bw > rx + rw and cur[0] > rx:
            cur[0], cur[1], cur[2] = rx, cur[1] + cur[2] + gap, 0.0
        fp.SetPosition(V(cur[0] - bx, cur[1] - by))
        cur[0] += bw + gap
        cur[2] = max(cur[2], bh)
        if cur[1] + bh > ry + rh + 0.01:
            problems.append(f"placement: {p.ref} overflows region '{p.group}' (y {cur[1] + bh:.1f} > {ry + rh:.1f})")

    for i, (mx, my) in enumerate(bd["mounts"]):
        fp = load_fp(boards.MOUNT)
        fp.SetReference(f"H{i + 1}")
        fp.SetValue("M3")
        fp.Reference().SetVisible(False)  # no silk ref: it would sit on the board edge
        try:
            fp.SetBoardOnly(True)
        except AttributeError:
            pass
        fp.SetPosition(V(mx, my))
        board.Add(fp)
        kr = bd.get("mount_keepout")  # keep tracks and vias out from under the screw head / standoff
        if kr:
            za = pcbnew.ZONE(board)
            za.SetIsRuleArea(True)
            za.SetZoneName(f"MOUNT_KEEPOUT_H{i + 1}")
            za.SetDoNotAllowTracks(True)
            za.SetDoNotAllowVias(True)
            za.SetDoNotAllowZoneFills(False)
            za.SetDoNotAllowPads(False)
            za.SetDoNotAllowFootprints(False)
            ls = pcbnew.LSET()
            ls.AddLayer(pcbnew.F_Cu)
            ls.AddLayer(pcbnew.B_Cu)
            za.SetLayerSet(ls)
            ol = za.Outline()
            ol.NewOutline()
            for k in range(16):
                a = 2 * math.pi * k / 16
                ol.Append(mm(mx + kr * math.cos(a) + ORIGIN[0]), mm(my + kr * math.sin(a) + ORIGIN[1]))
            board.Add(za)

    fps = {fp.GetReference(): fp for fp in board.GetFootprints()}
    for ref in bd.get("solid_gnd", []):  # exposed-pad thermal vias: solid to the pours, not thermal spokes
        fps[ref].SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
    for fp in fps.values():
        trim_skrtlae010(fp)
    # SMD parts left off the JLC order and soldered by hand: no stencil paste (bare pads, so the module sits flat), kept
    # out of the CPL, and the exposed-pad vias opened up to 0.7 mm and left unmasked on the back so solder can be fed
    # through from underneath to reach the centre ground pad
    for ref in bd.get("hand_solder", []):
        fp = fps[ref]
        fp.SetAttributes(fp.GetAttributes() | pcbnew.FP_EXCLUDE_FROM_POS_FILES)
        for p in list(fp.Pads()):
            ls = p.GetLayerSet()
            if not any(ls.Contains(l) for l in (pcbnew.F_Cu, pcbnew.B_Cu)):  # paste-only aperture pads
                fp.Remove(p)
                continue
            ls.RemoveLayer(pcbnew.F_Paste)
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH:
                p.SetDrillSize(pcbnew.VECTOR2I(mm(0.7), mm(0.7)))
                p.SetSize(pcbnew.VECTOR2I(mm(1.1), mm(1.1)))
                ls.AddLayer(pcbnew.B_Mask)
            p.SetLayerSet(ls)
    # tracks laid before routing: (ref, padA, padB) is a 0.3 mm stub inside one part; (refA, padA, refB, padB, width)
    # is a straight power track between two parts (switching loops the autorouter would otherwise wander)
    for tie in bd.get("ties", []):
        if len(tie) == 3:
            tie = (tie[0], tie[1], tie[0], tie[2], 0.3)
        ra, a, rb, bpad, wd = tie
        pa, pb = fps[ra].FindPadByNumber(a), fps[rb].FindPadByNumber(bpad)
        assert pa.GetNetname() == pb.GetNetname(), tie
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(pa.GetPosition())
        t.SetEnd(pb.GetPosition())
        t.SetWidth(mm(wd))
        t.SetLayer(pcbnew.F_Cu)
        t.SetNet(pa.GetNet())
        board.Add(t)
    # fixed copper drawn relative to one pad of a footprint (USB-C D+/D- crossover), laid before routing
    for ref, pad, txt, dx, dy, *sz in bd.get("pad_labels", []):  # silk text next to a pad, e.g. polarity marks
        pp = fps[ref].FindPadByNumber(pad).GetPosition()                # optional 6th element: text size
        add_text(board, txt, pcbnew.ToMM(pp.x) - ORIGIN[0] + dx, pcbnew.ToMM(pp.y) - ORIGIN[1] + dy, pcbnew.F_SilkS,
                 sz[0] if sz else 1.5)
    # pin-1 / polarity dots: a filled silk dot just outside pin 1 of every polarised part (diode cathode, electrolytic +,
    # LED, IC, transistor, connector), pushed out from the pad centroid so it lands beside the pad, not on it
    pol = bd.get("polarity_dots")
    if pol:
        for ref, fp in fps.items():
            pref = "".join(ch for ch in ref if ch.isalpha())
            polarised = pref in pol["prefixes"] or (pref == "C" and "CP_" in fp.GetFPIDAsString())
            if not polarised or ref in pol.get("skip", []):
                continue
            p1 = fp.FindPadByNumber("1")
            pads = [p for p in fp.Pads() if p.GetNumber()]
            if p1 is None or len(pads) < 2:
                continue
            cx = sum(p.GetPosition().x for p in pads) / len(pads)
            cy = sum(p.GetPosition().y for p in pads) / len(pads)
            px, py = p1.GetPosition().x, p1.GetPosition().y
            vx, vy = px - cx, py - cy
            n = math.hypot(vx, vy) or 1.0
            sz = p1.GetBoundingBox()
            reach = max(sz.GetWidth(), sz.GetHeight()) / 2 + mm(0.8)
            dx, dy = px + vx / n * reach, py + vy / n * reach
            dot = pcbnew.PCB_SHAPE(board)
            dot.SetShape(pcbnew.SHAPE_T_CIRCLE)
            dot.SetFilled(True)
            dot.SetLayer(pcbnew.F_SilkS)
            dot.SetWidth(mm(0.1))
            dot.SetCenter(pcbnew.VECTOR2I(int(dx), int(dy)))
            dot.SetEnd(pcbnew.VECTOR2I(int(dx) + mm(0.35), int(dy)))
            board.Add(dot)
    # parts turned 180 deg keep their reference where an unturned one has it (above the part, upright)
    for ref in bd.get("upright_refs", []):
        f = fps[ref]
        rf = f.Reference()
        fp_, rp = f.GetPosition(), rf.GetPosition()
        rf.SetPosition(pcbnew.VECTOR2I(2 * fp_.x - rp.x, 2 * fp_.y - rp.y))
        rf.SetTextAngle(pcbnew.EDA_ANGLE(0, pcbnew.DEGREES_T))
    # hand-placed reference text: ref -> (x, y, size[, angle]), upright unless an angle is given
    for ref, (x, y, size, *ang) in bd.get("ref_pos", {}).items():
        rf = fps[ref].Reference()
        rf.SetPosition(V(x, y))
        rf.SetTextAngle(pcbnew.EDA_ANGLE(ang[0] if ang else 0, pcbnew.DEGREES_T))
        rf.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
        rf.SetTextThickness(mm(size * 0.15))
    # connector function labels: replace the reference text on the silk with a short name, in the same place and angle
    for ref, (txt, size, *off) in bd.get("conn_labels", {}).items():
        rf = fps[ref].Reference()
        t = pcbnew.PCB_TEXT(board)
        t.SetText(txt)
        ox, oy = off[:2] if off else (0, 0)
        t.SetPosition(rf.GetPosition() + pcbnew.VECTOR2I(mm(ox), mm(oy)))
        ang = rf.GetTextAngle().AsDegrees() % 360  # keep it readable: never upside down
        if 90 < ang <= 270:
            ang -= 180
        if len(off) > 2:  # optional fixed angle: (text, size, dx, dy, angle)
            ang = off[2]
        t.SetTextAngle(pcbnew.EDA_ANGLE(ang, pcbnew.DEGREES_T))
        t.SetLayer(pcbnew.F_SilkS)
        t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
        t.SetTextThickness(mm(size * 0.18))
        board.Add(t)
        rf.SetVisible(False)
    for ref in bd.get("hide_refs", []):   # parts whose silk name the board says otherwise
        fps[ref].Reference().SetVisible(False)
    for lg in bd.get("logos", []):
        draw_bitmap(board, **lg)
    for pw in bd.get("prewire", []):
        org = fps[pw["ref"]].FindPadByNumber(pw["pad"]).GetPosition()
        P0 = lambda dx, dy: pcbnew.VECTOR2I(org.x + mm(dx), org.y + mm(dy))
        nt = board.FindNet(pw["net"])
        for layer, pts in pw.get("paths", []):
            for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
                t = pcbnew.PCB_TRACK(board)
                t.SetStart(P0(x1, y1))
                t.SetEnd(P0(x2, y2))
                t.SetWidth(mm(pw.get("w", 0.2)))
                t.SetLayer(pcbnew.F_Cu if layer == "F" else pcbnew.B_Cu)
                t.SetNet(nt)
                board.Add(t)
        for x, y in pw.get("vias", []):
            v = pcbnew.PCB_VIA(board)
            v.SetPosition(P0(x, y))
            v.SetWidth(mm(0.6))
            v.SetDrill(mm(0.3))
            v.SetNet(nt)
            board.Add(v)
    add_rect(board, 0, 0, W, H, pcbnew.Edge_Cuts)
    # functional sections: a silk box (union of the part bounding boxes in its groups) with a title
    grp = {p.ref: p.group for p in bd["parts"]}
    crt = []   # part courtyards (board coords): a box edge that runs through a part breaks round it
    for fp in board.GetFootprints():
        c = fp.GetCourtyard(pcbnew.F_CrtYd)
        if c.OutlineCount():
            bb = c.BBox()
            crt.append((pcbnew.ToMM(bb.GetLeft()) - ORIGIN[0], pcbnew.ToMM(bb.GetTop()) - ORIGIN[1],
                        pcbnew.ToMM(bb.GetRight()) - ORIGIN[0], pcbnew.ToMM(bb.GetBottom()) - ORIGIN[1]))
    for title, groups in bd.get("sections", []):
        xs, ys, xe, ye = 1e9, 1e9, -1e9, -1e9
        for fp in board.GetFootprints():
            if grp.get(fp.GetReference()) in groups:
                bx, by, bw, bh = bbox_mm(fp)
                bx, by = bx - ORIGIN[0], by - ORIGIN[1]
                xs, ys, xe, ye = min(xs, bx), min(ys, by), max(xe, bx + bw), max(ye, by + bh)
        if xs < 1e8:
            em = bd.get("silk_edge_margin", 0.4)   # keep the boxes this far in from the board edge
            xs, ys, xe, ye = max(xs - 1.5, em), max(ys - 1.5, em), min(xe + 1.5, W - em), min(ye + 3.0, H - em)
            xs, ys, xe, ye = bd.get("section_boxes", {}).get(title, (xs, ys, xe, ye))   # optional fixed outline
            add_box_gapped(board, xs, ys, xe, ye, pcbnew.F_SilkS, 0.15, bd.get("mounts", []), rects=crt)
            tx0, ty = xs + 0.8, ye - 1.4   # title in the bottom-left corner, moved right past any mounting hole it would touch
            if title in bd.get("top_titles", []):   # or in the top-left corner
                ty = ys + 1.1
            for hx, hy in bd.get("mounts", []):
                if abs(hy - ty) < 3.0 and tx0 - 2.0 < hx < tx0 + len(title) * 1.1 + 2.0:
                    tx0 = hx + 2.6
            add_text(board, title, tx0 + len(title) * 0.55, ty, pcbnew.F_SilkS, 1.2)
            print(f"  section {title:20s} x {xs:6.1f}-{xe:6.1f}  y {ys:6.1f}-{ye:6.1f}")
    for kx1, ky1, kx2, ky2 in bd.get("keepouts", []):  # no tracks, vias or pours (module antenna)
        za = pcbnew.ZONE(board)
        za.SetIsRuleArea(True)
        za.SetZoneName("ANTENNA_KEEPOUT")
        za.SetDoNotAllowTracks(True)
        za.SetDoNotAllowVias(True)
        za.SetDoNotAllowZoneFills(True)
        za.SetDoNotAllowPads(False)
        za.SetDoNotAllowFootprints(False)
        ls = pcbnew.LSET()
        ls.AddLayer(pcbnew.F_Cu)
        ls.AddLayer(pcbnew.B_Cu)
        za.SetLayerSet(ls)
        ol = za.Outline()
        ol.NewOutline()
        for px, py in ((kx1, ky1), (kx2, ky1), (kx2, ky2), (kx1, ky2)):
            ol.Append(mm(px + ORIGIN[0]), mm(py + ORIGIN[1]))
        board.Add(za)
    for kx1, ky1, kx2, ky2 in bd.get("mains_keepouts", []):
        for name, layers, no_tracks in (("MAINS_KEEPOUT_INNER", (pcbnew.In1_Cu, pcbnew.In2_Cu), True),
                                        ("MAINS_KEEPOUT_OUTER", (pcbnew.F_Cu, pcbnew.B_Cu), False)):
            za = pcbnew.ZONE(board)
            za.SetIsRuleArea(True)
            za.SetZoneName(name)
            za.SetDoNotAllowTracks(no_tracks)
            za.SetDoNotAllowVias(no_tracks)
            za.SetDoNotAllowZoneFills(True)
            za.SetDoNotAllowPads(False)
            za.SetDoNotAllowFootprints(False)
            ls = pcbnew.LSET()
            for l in layers:
                ls.AddLayer(l)
            za.SetLayerSet(ls)
            ol = za.Outline()
            ol.NewOutline()
            for px, py in ((kx1, ky1), (kx2, ky1), (kx2, ky2), (kx1, ky2)):
                ol.Append(mm(px + ORIGIN[0]), mm(py + ORIGIN[1]))
            board.Add(za)
    # Isolation margins round the mains copper (low-voltage side). "mains_nofill": no GND pour or plane on any layer
    # (tracks allowed, e.g. SELV coil pins); "mains_barrier": no pours, tracks or vias at all (pads still allowed).
    for key, name, barrier in (("mains_nofill", "MAINS_MARGIN_NOFILL", False), ("mains_barrier", "MAINS_MARGIN_BARRIER", True)):
        for kx1, ky1, kx2, ky2 in bd.get(key, []):
            za = pcbnew.ZONE(board)
            za.SetIsRuleArea(True)
            za.SetZoneName(name)
            za.SetDoNotAllowTracks(barrier)
            za.SetDoNotAllowVias(barrier)
            za.SetDoNotAllowZoneFills(True)
            za.SetDoNotAllowPads(False)
            za.SetDoNotAllowFootprints(False)
            ls = pcbnew.LSET()
            for l in (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu):
                ls.AddLayer(l)
            za.SetLayerSet(ls)
            ol = za.Outline()
            ol.NewOutline()
            for px, py in ((kx1, ky1), (kx2, ky1), (kx2, ky2), (kx1, ky2)):
                ol.Append(mm(px + ORIGIN[0]), mm(py + ORIGIN[1]))
            board.Add(za)
    if bd["slot"]:
        x1, y1, x2, y2 = bd["slot"]
        add_rect(board, x1, y1, x2, y2, pcbnew.Edge_Cuts)
        ly = bd.get("slot_label_y", 3)
        add_text(board, "SELV 12V", *bd.get("slot_label_selv", (x1 - 14, bd.get("slot_label_y_selv", ly))),
                 pcbnew.F_SilkS, bd.get("slot_label_size", 1.5))
        add_text(board, "DANGER 240VAC", x2 + bd.get("slot_label_dx", 22), ly, pcbnew.F_SilkS,
                 bd.get("slot_label_size", 1.5))
    for txt, bx, by, bs in bd.get("top_silk", []):  # free text on the component side (ratings, pin letters)
        add_text(board, txt, bx, by, pcbnew.F_SilkS, bs)
    for txt, bx, by, bs in bd.get("bottom_silk", []):  # warnings on the solder side (mirrored: read from below)
        add_text(board, txt, bx, by, pcbnew.B_SilkS, bs, mirror=True)
        # Rule area SLOT_MARGIN: the DRU relaxes copper-to-edge clearance next to the internal slot
        # (the 3 mm mains edge rule is for the outer edge; the slot only adds creepage).
        za = pcbnew.ZONE(board)
        za.SetIsRuleArea(True)
        za.SetZoneName("SLOT_MARGIN")
        za.SetDoNotAllowZoneFills(False)
        za.SetDoNotAllowTracks(False)
        za.SetDoNotAllowVias(False)
        za.SetDoNotAllowPads(False)
        za.SetDoNotAllowFootprints(False)
        ls = pcbnew.LSET()
        ls.AddLayer(pcbnew.F_Cu)
        ls.AddLayer(pcbnew.B_Cu)
        za.SetLayerSet(ls)
        ol = za.Outline()
        ol.NewOutline()
        m = 6.0
        for px, py in ((x1 - m, y1 - 1), (x2 + m, y1 - 1), (x2 + m, y2 + 1), (x1 - m, y2 + 1)):
            ol.Append(mm(px + ORIGIN[0]), mm(py + ORIGIN[1]))
        board.Add(za)
    # Locked pre-routed copper: "stubs" are (net, start, end, width) segments, "rails" are (net, width, points)
    # polylines. A point is (x, y) in board mm, or ("REF", "PAD"[, dx, dy]) for a pad centre (plus an offset),
    # resolved after placement so rails can follow packed parts.
    fps = {f.GetReference(): f for f in board.GetFootprints()}

    def pt(q):
        if isinstance(q[0], str):
            pad = fps[q[0]].FindPadByNumber(q[1])
            if pad is None:
                raise SystemExit(f'{bd["name"]}: rail point {q} has no such pad')
            c = pad.GetPosition()
            dx, dy = (q[2], q[3]) if len(q) > 2 else (0.0, 0.0)
            return pcbnew.ToMM(c.x) - ORIGIN[0] + dx, pcbnew.ToMM(c.y) - ORIGIN[1] + dy
        return q

    segs = list(bd.get("stubs", []))
    for net, w, pts in bd.get("rails", []):
        segs += [(net, pts[i], pts[i + 1], w) for i in range(len(pts) - 1)]
    for seg in segs:  # (net, start, end, width[, layer]): B.Cu unless the 5th item says "F" or "2" (In2.Cu)
        net, a, b, w = seg[:4]
        (sx, sy), (ex, ey) = pt(a), pt(b)
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(V(sx, sy))
        t.SetEnd(V(ex, ey))
        t.SetWidth(mm(w))
        lay = seg[4] if len(seg) > 4 else "B"   # "F", "B" or "2" (In2.Cu)
        t.SetLayer({"F": pcbnew.F_Cu, "B": pcbnew.B_Cu, "2": pcbnew.In2_Cu}[lay])
        t.SetNet(board.FindNet(net))
        t.SetLocked(True)
        board.Add(t)
    # Copper zones of a net (a motor drive's VM): filled with the pours after routing, above them in priority. The router
    # sees each one as a plane of its net and keeps other nets out.
    for net, lay, pts, prio in bd.get("copper_zones", []):
        z = pcbnew.ZONE(board)
        z.SetLayer({"F": pcbnew.F_Cu, "B": pcbnew.B_Cu, "2": pcbnew.In2_Cu}[lay])
        z.SetNet(board.FindNet(net))
        z.SetZoneName(f"{net}_ZONE")
        z.SetAssignedPriority(prio)
        o = z.Outline()
        o.NewOutline()
        for px, py in pts:
            o.Append(mm(px + ORIGIN[0]), mm(py + ORIGIN[1]))
        z.SetLocalClearance(mm(0.25))
        z.SetMinThickness(mm(0.25))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        board.Add(z)
    for net, q, dia, drill in bd.get("stub_vias", []):  # locked through vias joining stub layers
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(V(*pt(q)))
        v.SetWidth(mm(dia))
        v.SetDrill(mm(drill))
        v.SetNet(board.FindNet(net))
        v.SetLocked(True)
        board.Add(v)
    tx, ty = bd.get("title_pos", (W / 2, H - 1.2 if not bd["slot"] else H - 2))
    add_text(board, f'{bd["title"]} r{REV}', tx, ty, pcbnew.F_SilkS, bd.get("title_size", 1.2),
             angle=bd.get("title_angle", 0))

    # One reading direction for all the silk (e.g. 90: upright with the board's x = 0 edge at the top). Positions are
    # the board's business; this only sets the angle, on board text and on footprint silk text.
    sa = bd.get("silk_angle")
    if sa is not None:
        ang = lambda a: pcbnew.EDA_ANGLE(a, pcbnew.DEGREES_T)
        for d in board.GetDrawings():
            if isinstance(d, pcbnew.PCB_TEXT) and d.GetLayer() == pcbnew.F_SilkS:
                d.SetTextAngle(ang(sa))
            elif isinstance(d, pcbnew.PCB_TEXT) and d.GetLayer() == pcbnew.B_SilkS:
                d.SetTextAngle(ang(bd.get("silk_angle_b", sa)))
        for f in board.GetFootprints():
            for t in [f.Reference()] + [g for g in f.GraphicalItems() if isinstance(g, pcbnew.PCB_TEXT)]:
                if t.GetLayer() == pcbnew.F_SilkS:
                    t.SetTextAngle(ang(sa))
    # Netclasses live in the project file; written after SaveBoard.
    pcbnew.SaveBoard(str(pcb_path), board)
    return problems


def write_project(bd, proj_dir):
    pro = proj_dir / f'{bd["name"]}.kicad_pro'
    data = json.loads(pro.read_text()) if pro.exists() else {}
    if bd.get("jlc"):  # JLCPCB 2/4-layer: 0.15 mm track/space and 0.3 mm vias are inside their capability
        vd, vh = bd.get("via", (0.6, 0.3))  # the mains board (2 oz) asks for bigger vias and gaps
        base = {"bus_width": 12, "clearance": bd.get("signal_clearance", 0.15), "diff_pair_gap": 0.25,
                "diff_pair_via_gap": 0.25,
                "diff_pair_width": 0.2, "line_style": 0, "microvia_diameter": 0.3, "microvia_drill": 0.1,
                "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)",
                "track_width": bd.get("signal_track", 0.3), "via_diameter": vd, "via_drill": vh, "wire_width": 6}
        classes = [dict(base, name="Default", priority=2147483647),
                   dict(base, name="POWER", track_width=1.2, clearance=0.15, via_diameter=0.8, via_drill=0.4,
                        priority=1)]
        patterns = [{"netclass": "POWER", "pattern": p} for p in bd["power_nets"]]
        if bd.get("mains_classes"):  # 240 V nets on a JLC board: wide tracks, big clearances, outer layers only
            classes.append(dict(base, name="MAINS", track_width=2.5, clearance=4.0, via_diameter=max(vd, 0.8),
                                via_drill=max(vh, 0.4), priority=0))
            classes.append(dict(base, name="MAINS_SIG", track_width=0.8, clearance=4.0, via_diameter=max(vd, 0.8),
                                via_drill=max(vh, 0.4), priority=1))
            patterns += [{"netclass": "MAINS_SIG", "pattern": "ACS_*"}, {"netclass": "MAINS", "pattern": "AC_*"}]
        if bd.get("dru"):
            (proj_dir / f'{bd["name"]}.kicad_dru').write_text(bd["dru"])
        ns = data.setdefault("net_settings", {})
        ns["classes"] = classes
        ns["netclass_patterns"] = patterns
        ns.setdefault("meta", {"version": 4})
        data.setdefault("board", {}).setdefault("design_settings", {}).setdefault("rules", {})["min_track_width"] = 0.15
        data["board"]["design_settings"]["rules"]["min_copper_edge_clearance"] = 0.4  # matches the router
        sev = data.setdefault("board", {}).setdefault("design_settings", {}).setdefault("rule_severities", {})
        for k in ("silk_over_copper", "silk_edge_clearance", "silk_overlap", "text_height", "text_thickness"):
            sev[k] = "ignore"
        data.setdefault("meta", {"filename": pro.name, "version": 3})
        pro.write_text(json.dumps(data, indent=2))
        return
    base = {"bus_width": 12, "clearance": 0.4, "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25,
            "diff_pair_width": 0.2, "line_style": 0, "microvia_diameter": 0.3, "microvia_drill": 0.1,
            "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)",
            "track_width": 0.5, "via_diameter": 1.8, "via_drill": 1.0, "wire_width": 6}
    classes = [dict(base, name="Default", priority=2147483647),
               dict(base, name="POWER", track_width=1.5, clearance=0.5, priority=1)]
    patterns = [{"netclass": "POWER", "pattern": p} for p in bd["power_nets"]]
    if bd["slot"]:
        classes.append(dict(base, name="MAINS", track_width=2.5, clearance=4.0, via_diameter=3.0, via_drill=1.5,
                            priority=0))  # 1.5 mm holes take 1.5 mm2 solid link wire
        classes.append(dict(base, name="MAINS_SIG", track_width=0.8, clearance=4.0, via_diameter=3.0, via_drill=1.5,
                            priority=1))  # opto input after the 47k resistors (mA)
        patterns.append({"netclass": "MAINS_SIG", "pattern": "ACS_*"})
        patterns.append({"netclass": "MAINS", "pattern": "AC_*"})
    ns = data.setdefault("net_settings", {})
    ns["classes"] = classes
    ns["netclass_patterns"] = patterns
    ns.setdefault("meta", {"version": 4})
    # No silkscreen on a CNC-milled board: silk checks are noise.
    sev = data.setdefault("board", {}).setdefault("design_settings", {}).setdefault("rule_severities", {})
    for k in ("silk_over_copper", "silk_edge_clearance", "silk_overlap", "text_height", "text_thickness"):
        sev[k] = "ignore"
    data.setdefault("meta", {"filename": pro.name, "version": 3})
    pro.write_text(json.dumps(data, indent=2))


def write_lib_tables(proj_dir):
    (proj_dir / "sym-lib-table").write_text(
        '(sym_lib_table\n  (version 7)\n  (lib (name "picklereef")(type "KiCad")'
        '(uri "${KIPRJMOD}/../lib/picklereef.kicad_sym")(options "")(descr "PickleReef generated symbols"))\n'
        '  (lib (name "picklereef_sch")(type "KiCad")(uri "${KIPRJMOD}/picklereef_sch.kicad_sym")(options "")'
        '(descr "Generated per-board chip and connector symbols"))\n)\n')
    (proj_dir / "fp-lib-table").write_text(
        '(fp_lib_table\n  (version 7)\n  (lib (name "picklereef")(type "KiCad")'
        '(uri "${KIPRJMOD}/../lib/picklereef.pretty")(options "")(descr "PickleReef custom footprints"))\n)\n')


def main():
    sch_only = "--sch-only" in sys.argv
    write_custom_footprints()
    bds = [boards.control_board(), boards.mains()]
    all_parts = [p for bd in bds for p in bd["parts"]]
    table = build_symbol_table(all_parts)
    write_symbol_lib(table, all_parts)
    only = [a for a in sys.argv[1:] if not a.startswith("--")]  # e.g. build.py picklereef-mains
    ok = True
    for bd in bds:
        if only and bd["name"] not in only:
            continue
        proj = KICAD_DIR / bd["name"]
        proj.mkdir(parents=True, exist_ok=True)
        refs = [p.ref for p in bd["parts"]]
        dup = {r for r in refs if refs.count(r) > 1}
        if dup:
            print(f'{bd["name"]}: DUPLICATE REFS {sorted(dup)}')
            ok = False
        write_lib_tables(proj)
        # the wired, hierarchical schematic (schematic.py); it returns each part's symbol path for the PCB link
        sym_uuids, root = schematic.write(bd, proj)
        if not sch_only:
            problems = build_pcb(bd, proj, sym_uuids, root)
            for pr in problems:
                print(f'{bd["name"]}: {pr}')
            ok = ok and not any("has no pad" in pr for pr in problems)
        write_project(bd, proj)
        print(f'{bd["name"]}: {len(bd["parts"])} parts, '
              f'{len({n for p in bd["parts"] for _, _, n in p.pins if n})} nets')
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
