"""Generate a wired, hierarchical KiCad schematic for a board in boards.py.

    python hardware/gen/schematic.py picklereef-control        (writes the .kicad_sch files only, never the PCB)

Root sheet: one sheet symbol per function block, its sheet pins joined by net labels.
Sub-sheets: every chip and connector with its pins wired out:
  - a series part (a resistor in line) is drawn in the wire, and the wire carries on to the far net;
  - a part from the net to a supply or ground hangs off the wire (pull-ups up, pull-downs and filter caps down)
    and ends in a power symbol;
  - a net that goes anywhere else ends in a label: a hierarchical label if it leaves the sheet.
Anything left over (decoupling and bulk caps, supply-path parts) is drawn in a grid below, ends labelled.
Real KiCad symbols for R, C, D, LED, L, fuses, net ties and switches; generated box symbols for chips and connectors.

Connectivity is the netlist in boards.py, exactly: check with  python hardware/gen/schematic.py --check <board>.
"""
import io
import math
import re
import subprocess
import sys
import uuid
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import boards  # noqa: E402

HERE = Path(__file__).resolve().parent
KICAD_DIR = HERE.parent / "kicad"
KLIB = Path("C:/Program Files/KiCad/10.0/share/kicad/symbols")
KCLI = Path("C:/Program Files/KiCad/10.0/bin/kicad-cli.exe")
DATE, REV = "2026-12-18", "0.1"
G = 2.54

POWER_SYMS = {"GND", "+3V3", "+5V", "+12V", "+24V"}
RAIL_PREFIX = ("PGND", "AVDD", "DVDD", "VM_", "VBUS", "VCP", "VIN_")
TWO_PIN_LIB = {"R": "Device:R", "C": "Device:C", "CP": "Device:C_Polarized", "D": "Device:D", "LED": "Device:LED",
               "Fuse": "Device:Fuse", "L": "Device:L", "Inductor": "Device:L", "NetTie": "Device:NetTie_2",
               "SW": "Switch:SW_Push"}
# control board: board sections (silkscreen boxes) merged into sheets
SHEET_MAP = {
    "picklereef-control": [
        ("power", "Power in, 12 V and 5 V", ["24V IN", "12V BUCK", "5V BUCK"]),
        ("mcu", "ESP32, 3.3 V and USB", ["ESP32", "USB"]),
        ("inputs", "Inputs, IO expander, I2C switch", ["INPUTS", "INPUT CONDITIONING"]),
        ("motors", "Roller, ATO, mains link", ["MOTOR DRIVERS", "MAINS LINK"]),
        ("gyre_a", "Gyre A drive", ["GYRE A"]),
        ("gyre_b", "Gyre B drive", ["GYRE B"]),
        ("pump", "Return pump drive", ["RETURN PUMP"]),
    ]}


def uid(*key):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "picklereef/" + "/".join(map(str, key))))


def q(s):
    return '"' + str(s).replace("\\", "\\\\").replace('"', '\\"') + '"'


def f(v):
    v = round(v, 4)
    return f"{v:.4f}".rstrip("0").rstrip(".") if v != int(v) else str(int(v))


def snap(v, g=1.27):
    return round(round(v / g) * g, 4)


def is_power(n):
    return n in POWER_SYMS


def is_rail(n):
    return n is not None and (is_power(n) or n.startswith(RAIL_PREFIX))


def is_gnd(n):
    return n == "GND" or n.startswith("PGND")


# ================================================================ KiCad library symbols
def _sexpr_block(text, start):
    """The balanced s-expression starting at text[start] == '('."""
    depth, i, instr = 0, start, False
    while True:
        c = text[i]
        if instr:
            if c == "\\":
                i += 1
            elif c == '"':
                instr = False
        elif c == '"':
            instr = True
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
        i += 1


_LIBTXT = {}


def lib_symbol(lib_id):
    """-> (s-expression renamed to lib_id, {pin number: (x, y)} in library coordinates, y up)."""
    lib, name = lib_id.split(":")
    if lib not in _LIBTXT:
        _LIBTXT[lib] = (KLIB / f"{lib}.kicad_sym").read_text(encoding="utf-8")
    t = _LIBTXT[lib]
    m = re.search(r'^\t\(symbol "' + re.escape(name) + r'"\s*$', t, re.M)
    blk = _sexpr_block(t, m.start() + 1)
    pins = {}
    for pm in re.finditer(r'\(pin\s+\S+\s+\S+\s+\(at\s+([-\d.]+)\s+([-\d.]+)', blk):
        nm = re.search(r'\(number\s+"([^"]*)"', blk[pm.end():])
        pins[nm.group(1)] = (float(pm.group(1)), float(pm.group(2)))
    blk = blk.replace(f'(symbol "{name}"', f'(symbol "{lib_id}"', 1)
    return blk, pins


def pin_offset(px, py, rot):
    """Library pin (y up) -> schematic offset (y down) for a symbol rotated rot degrees."""
    a = math.radians(rot)
    x, y = px * math.cos(a) - py * math.sin(a), px * math.sin(a) + py * math.cos(a)
    return round(x, 4), round(-y, 4)


# ================================================================ sheet drawing
def global_label(name, at, ang, u):
    just = {0: "left", 90: "left", 180: "right", 270: "right"}[ang]
    return (f'(global_label {q(name)} (shape passive) (at {f(at[0])} {f(at[1])} {ang}) (fields_autoplaced yes) '
            f'(effects (font (size 1.27 1.27)) (justify {just})) (uuid {q(u)}) '
            f'(property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {f(at[0])} {f(at[1])} 0) '
            f'(effects (font (size 1.27 1.27)) (hide yes))))')


class Sheet:
    def __init__(self, key, title, board_name, root_uuid):
        self.key, self.title = key, title
        self.uuid = uid(board_name, "sheet", key)            # the sheet symbol in the root
        self.file_uuid = uid(board_name, "sheetfile", key)
        self.path = f"/{root_uuid}/{self.uuid}"
        self.board = board_name
        self.items, self.libs = [], {}
        self.hier = set()                                      # hierarchical label names used
        self.points = defaultdict(int)                          # connection point -> endpoints (for junctions)

    def wire(self, a, b):
        if a == b:
            return
        self.items.append(f'(wire (pts (xy {f(a[0])} {f(a[1])}) (xy {f(b[0])} {f(b[1])})) '
                          f'(stroke (width 0) (type default)) (uuid {q(uid(self.board, self.key, "w", a, b))}))')
        self.points[a] += 1
        self.points[b] += 1

    def label(self, name, at, ang, hier):
        """ang: direction the label points away from its wire end (0 right, 90 up, 180 left, 270 down)."""
        just = {0: "left", 90: "left", 180: "right", 270: "right"}[ang]
        if hier:
            self.hier.add(name)
            self.items.append(f'(hierarchical_label {q(name)} (shape bidirectional) (at {f(at[0])} {f(at[1])} {ang}) '
                              f'(effects (font (size 1.27 1.27)) (justify {just})) '
                              f'(uuid {q(uid(self.board, self.key, "hl", name, at))}))')
        else:
            # global, not local: KiCad names a net after a global label as it is ("ENC_A"), where a local label
            # would give "/<sheet>/ENC_A"; the PCB's nets carry boards.py's plain names, so these must match them
            self.items.append(global_label(name, at, ang, uid(self.board, self.key, "l", name, at)))

    def junction(self, at):
        self.items.append(f'(junction (at {f(at[0])} {f(at[1])}) (diameter 0) (color 0 0 0 0) '
                          f'(uuid {q(uid(self.board, self.key, "j", at))}))')

    def noconnect(self, at):
        self.items.append(f'(no_connect (at {f(at[0])} {f(at[1])}) (uuid {q(uid(self.board, self.key, "nc", at))}))')

    def symbol(self, lib_id, at, rot, ref, value, footprint, pins, props_at=None, hide_ref=False, lib_text=None,
               in_bom=True):
        if lib_id not in self.libs:
            self.libs[lib_id] = lib_text if lib_text is not None else lib_symbol(lib_id)[0]
        su = uid(self.board, "sym", ref)
        (rx, ry, ra, rj), (vx, vy, va, vj) = props_at or ((at[0] + 2.54, at[1] - 1.27, 0, "left"),
                                                          (at[0] + 2.54, at[1] + 1.27, 0, "left"))
        hid = " (hide yes)" if hide_ref else ""
        jr = "" if rj == "center" else f" (justify {rj})"
        jv = "" if vj == "center" else f" (justify {vj})"
        props = (f'(property "Reference" {q(ref)} (at {f(rx)} {f(ry)} {ra}) (effects (font (size 1.27 1.27)){jr}{hid}))'
                 f'(property "Value" {q(value)} (at {f(vx)} {f(vy)} {va}) (effects (font (size 1.27 1.27)){jv}))'
                 f'(property "Footprint" {q(footprint or "")} (at {f(at[0])} {f(at[1])} 0) (effects (font (size 1.27 1.27)) (hide yes)))'
                 f'(property "Datasheet" "~" (at {f(at[0])} {f(at[1])} 0) (effects (font (size 1.27 1.27)) (hide yes)))')
        pn = "".join(f'(pin {q(p)} (uuid {q(uid(self.board, ref, "pin", p))}))' for p in pins)
        self.items.append(f'(symbol (lib_id {q(lib_id)}) (at {f(at[0])} {f(at[1])} {rot}) (unit 1) '
                          f'(exclude_from_sim no) (in_bom {"no" if ref.startswith("#") or not in_bom else "yes"}) '
                          f'(on_board {"no" if ref.startswith("#") else "yes"}) (dnp no) (uuid {q(su)}) {props} {pn} '
                          f'(instances (project {q(self.board)} (path {q(self.path)} (reference {q(ref)}) (unit 1)))))')

    def text(self, s, at, size=2.0, bold=True):
        b = " bold" if bold else ""
        self.items.append(f'(text {q(s)} (exclude_from_sim no) (at {f(at[0])} {f(at[1])} 0) '
                          f'(effects (font (size {size} {size}){b}) (justify left bottom)) (uuid {q(uid(self.board, self.key, "t", s, at))}))')


PWR_COUNT = [0]


def power_symbol(sh, net, at):
    PWR_COUNT[0] += 1
    ref = f"#PWR{PWR_COUNT[0]:03d}"
    sh.symbol(f"power:{net}", at, 0, ref, net, "", ["1"], hide_ref=True,
              props_at=((at[0], at[1] + (3.5 if is_gnd(net) else -3.5), 0, "left"),
                        (at[0], at[1] + (3.8 if is_gnd(net) else -3.8), 0, "left")))
    # (power symbols' own Value text sits by their glyph; positions above are only hints)


def place_two_pin(sh, part, pin_a, at_a, direction):
    """Place a 2-pin part with its pin `pin_a` on point at_a and its other pin `direction` (dx, dy) of it.
    Returns (other pin's point, the other pin number)."""
    lib_id = TWO_PIN_LIB[part.symbol]
    _, lp = lib_symbol(lib_id)
    nums = [str(n) for n, _, _ in part.pins]
    pin_b = nums[1] if nums[0] == pin_a else nums[0]
    for rot in (0, 90, 180, 270):
        oa, ob = pin_offset(*lp[pin_a], rot), pin_offset(*lp[pin_b], rot)
        dx, dy = ob[0] - oa[0], ob[1] - oa[1]
        L = math.hypot(dx, dy)
        if abs(dx / L - direction[0]) < 1e-6 and abs(dy / L - direction[1]) < 1e-6:
            centre = (round(at_a[0] - oa[0], 4), round(at_a[1] - oa[1], 4))
            break
    else:
        raise RuntimeError(f"cannot orient {part.ref}")
    # field angles are stored in the symbol's frame: a symbol turned 90 / 270 needs 90 to read horizontally
    fa = 90 if rot in (90, 270) else 0
    if direction[0] == 0:   # vertical: text to the right
        props = ((centre[0] + 2.0, centre[1] - 0.8, fa, "left"), (centre[0] + 2.0, centre[1] + 1.6, fa, "left"))
    else:                   # horizontal: reference above, value below
        props = ((centre[0], centre[1] - 2.6, fa, "center"), (centre[0], centre[1] + 3.2, fa, "center"))
    if (rot + fa) % 360 == 180:
        props = tuple((x_, y_, a_, {"left": "right", "right": "left"}.get(j_, j_)) for x_, y_, a_, j_ in props)
    # a net tie is copper, not a part to buy: out of the BOM, as its footprint is
    sh.symbol(lib_id, centre, rot, part.ref, part.value, part.footprint, nums, props_at=props,
              in_bom=part.symbol != "NetTie")
    sh.points[at_a] += 1
    end = (round(at_a[0] + direction[0] * L, 4), round(at_a[1] + direction[1] * L, 4))
    sh.points[end] += 1
    return end, pin_b, L


# ================================================================ the board model
class Model:
    def __init__(self, bd):
        self.bd = bd
        self.parts = {p.ref: p for p in bd["parts"]}
        self.on_net = defaultdict(list)
        for p in bd["parts"]:
            for n, nm, net in p.pins:
                if net:
                    self.on_net[net].append((p.ref, str(n)))
        sections = bd.get("sections") or []
        sec_of = {g: lab for lab, gs in sections for g in gs}
        smap = (SHEET_MAP.get(bd["name"])
                or [(lab.lower().replace(" ", "_"), lab.title(), [lab]) for lab, _ in sections]
                or [("board", bd["title"], [None])])          # no sections: the whole board on one sheet
        self.sheet_of = {}
        for p in bd["parts"]:
            sec = sec_of.get(p.group)
            key = next((k for k, _, secs in smap if sec in secs), "misc")
            self.sheet_of[p.ref] = key
        self.sheet_list = [(k, t) for k, t, _ in smap] + ([("misc", "Other")] if "misc" in self.sheet_of.values() else [])
        # each power net's PWR_FLAG goes on the power sheet if it is used there, else on the first sheet using it
        self.flag_sheet = {}
        order = [k for k, _ in self.sheet_list]
        for n in POWER_SYMS:
            users = {self.sheet_of[r] for r, _ in self.on_net.get(n, [])}
            pick = [k for k in order if k in users]
            if pick:
                self.flag_sheet[n] = "power" if "power" in users else pick[0]
        self.net_sheets = defaultdict(set)
        for net, conns in self.on_net.items():
            for r, _ in conns:
                self.net_sheets[net].add(self.sheet_of[r])

    def two_pin(self, ref):
        return self.parts[ref].symbol in TWO_PIN_LIB and len(self.parts[ref].pins) == 2

    def other(self, ref, pin):
        for n, _, net in self.parts[ref].pins:
            if str(n) != pin:
                return str(n), net
        return None, None

    def leaves_sheet(self, net, key):
        return len(self.net_sheets[net] - {key}) > 0


# ---------------------------------------------------------------- chains
def build_chain(m, key, net, entry, claimed, anchor_group):
    """Walk from an anchor pin through series 2-pin parts on this sheet. -> list of nodes:
    {net, entry, hangs: [(ref, pin, other_pin, other_net)], series: (ref, pin, other_pin, other_net) | None}"""
    nodes, seen = [], {net}
    while True:
        hangs, series = [], None
        for r, pn in m.on_net[net]:
            if (r, pn) == entry or m.sheet_of[r] != key or r in claimed or not m.two_pin(r):
                continue
            o_pin, o_net = m.other(r, pn)
            if o_net is None or o_net == net:
                continue
            if is_rail(o_net):
                # a supply pin of a chip collects its decoupling caps (up to 4); ground pins and connectors collect none
                if is_rail(net) and (is_gnd(net) or not anchor_group or m.parts[r].symbol not in ("C", "CP")
                                     or len(hangs) >= 4):
                    continue
                hangs.append((r, pn, o_pin, o_net))
                claimed.add(r)
            elif series is None and not is_rail(net) and o_net not in seen:
                series = (r, pn, o_pin, o_net)
                claimed.add(r)
        drawn = {entry} | {(h[0], h[1]) for h in hangs} | ({(series[0], series[1])} if series else set())
        others = [c for c in m.on_net[net] if c not in drawn]
        nodes.append({"net": net, "entry": entry, "hangs": hangs, "series": series, "label": bool(others)})
        if not series:
            return nodes
        entry = (series[0], series[2])
        net = series[3]
        seen.add(net)


def text_w(*strs):
    """Rough width in mm of 1.27 mm text."""
    return max(len(x) for x in strs) * 1.25


def part_len(part):
    lp = lib_symbol(TWO_PIN_LIB[part.symbol])[1]
    (x1, y1), (x2, y2) = list(lp.values())[:2]
    return math.hypot(x2 - x1, y2 - y1)


def gsnap(v):
    """Round a distance up to the 2.54 grid."""
    return math.ceil(round(v / G, 6)) * G


PWR_H = 6.0          # room a power symbol needs (glyph and its name)


def hang_up(net):
    return not is_gnd(net)


def chain_extent(m, nodes):
    return layout_chain(None, m, None, nodes, (0.0, 0.0), 1)


def draw_chain(sh, m, key, nodes, start, d):
    layout_chain(sh, m, key, nodes, start, d)


def layout_chain(sh, m, key, nodes, start, d):
    """Lay out (and with a sheet, draw) one pin's chain from point `start`, going d = -1 (left) or +1 (right).
    Returns (length along the wire, extent above, extent below)."""
    x, y = start
    seg = start
    up, down = 0.0, 0.0
    prev_text = 0.0                        # width of the text hanging to the right of the last vertical part
    for i, nd in enumerate(nodes):
        last = i == len(nodes) - 1
        net = nd["net"]
        hier = sh is not None and m.leaves_sheet(net, key)
        if not last and not is_power(net):
            x += d * max(2 * G, gsnap(prev_text + 1.5) if d > 0 else 0)
            if sh:
                sh.wire(seg, (x, y)); seg = (x, y)
                sh.wire((x, y), (x, y - 2 * G))
                sh.label(net, (x, y - 2 * G), 90, hier)
            up = max(up, 2 * G + text_w(net) + 2)
            prev_text = 0.0
        for r, pn, op, on in nd["hangs"]:
            part = m.parts[r]
            tw = text_w(r, part.value) + 2.5
            x += d * max(3 * G, gsnap((prev_text if d > 0 else tw) + 1.5))
            L = part_len(part)
            goes_up = hang_up(on)
            tail = PWR_H if is_power(on) else G + text_w(on) + 1.5
            if goes_up:
                up = max(up, L + tail)
            else:
                down = max(down, L + tail)
            if sh:
                sh.wire(seg, (x, y)); seg = (x, y)
                end, _, _ = place_two_pin(sh, part, pn, (x, y), (0, -1) if goes_up else (0, 1))
                if is_power(on):
                    power_symbol(sh, on, end)
                    sh.points[end] += 1
                else:
                    t = (end[0], end[1] + (-G if goes_up else G))
                    sh.wire(end, t)
                    sh.label(on, t, 90 if goes_up else 270, m.leaves_sheet(on, key))
            prev_text = tw
        if nd["series"]:
            part = m.parts[nd["series"][0]]
            L = part_len(part)
            pad = gsnap(max(0.0, (text_w(part.ref, part.value) - L) / 2))
            x += d * (max(2 * G, gsnap(prev_text + 1.5) if d > 0 else 0) + pad)
            up, down = max(up, 4.0), max(down, 4.5)
            if sh:
                sh.wire(seg, (x, y))
                end, _, _ = place_two_pin(sh, part, nd["series"][1], (x, y), (d, 0))
                seg = end
            x += d * L
            if sh is None:
                seg = (x, y)
            if pad:
                x += d * pad
                if sh:
                    sh.wire(seg, (x, y)); seg = (x, y)
            prev_text = 0.0
        elif last:
            if is_power(net):
                x += d * max(2 * G, gsnap(prev_text + 1.5) if d > 0 else 0)
                if sh:
                    sh.wire(seg, (x, y))
                    power_symbol(sh, net, (x, y))
                    sh.points[(x, y)] += 1
                if is_gnd(net):
                    down = max(down, PWR_H)
                else:
                    up = max(up, PWR_H)
            else:
                x += d * max(2 * G, gsnap(prev_text + 1.5) if d > 0 else 0)
                if sh:
                    sh.wire(seg, (x, y))
                    sh.label(net, (x, y), 0 if d > 0 else 180, hier)
                x += d * (text_w(net) + 6)
                up, down = max(up, 2.0), max(down, 1.5)
    return abs(x - start[0]), up, down


# ---------------------------------------------------------------- anchors (chips and connectors)
def anchor_symbol_text(lib_id, rows_left, rows_right, half, top, bottom, ref_prefix, value):
    """Box symbol. rows: [(pin number, name, schematic dy)]."""
    name = lib_id.split(":")[1]
    s = [f'(symbol {q(lib_id)} (pin_names (offset 0.508)) (exclude_from_sim no) (in_bom yes) (on_board yes)',
         f'(property "Reference" {q(ref_prefix)} (at 0 {f(-top + 1.27)} 0) (effects (font (size 1.27 1.27))))',
         f'(property "Value" {q(value)} (at 0 {f(-bottom - 1.27)} 0) (effects (font (size 1.27 1.27))))',
         '(property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))',
         '(property "Datasheet" "" (at 0 0 0) (effects (font (size 1.27 1.27)) (hide yes)))',
         f'(symbol {q(name + "_0_1")} (rectangle (start {f(-half)} {f(-top)}) (end {f(half)} {f(-bottom)}) '
         f'(stroke (width 0.254) (type default)) (fill (type background))))',
         f'(symbol {q(name + "_1_1")}']
    for num, nm, dy in rows_left:
        s.append(f'(pin passive line (at {f(-half - G)} {f(-dy)} 0) (length 2.54) (name {q(nm)} (effects (font (size 1.27 1.27)))) '
                 f'(number {q(num)} (effects (font (size 1.27 1.27)))))')
    for num, nm, dy in rows_right:
        s.append(f'(pin passive line (at {f(half + G)} {f(-dy)} 180) (length 2.54) (name {q(nm)} (effects (font (size 1.27 1.27)))) '
                 f'(number {q(num)} (effects (font (size 1.27 1.27)))))')
    s.append("))")
    return "".join(s)


def plan_anchor(m, key, ref, claimed):
    """Build every pin's chain (claiming parts) and the symbol's pin layout. -> dict with geometry."""
    p = m.parts[ref]
    pins = [(str(n), nm if nm not in ("~",) else str(n), net) for n, nm, net in p.pins]
    if p.symbol.startswith("Conn") or p.symbol == "USB_C":
        left, right = pins, []
    else:
        nl = math.ceil(len(pins) / 2)
        left, right = pins[:nl], pins[nl:]
    sides = []
    for side, d in ((left, -1), (right, 1)):
        rows, y, prev_down, maxlen = [], 0.0, 0.0, 0.0
        for num, nm, net in side:
            if net is None:
                nodes, ext = None, (0, 0, 0)
            else:
                nodes = build_chain(m, key, net, (ref, num), claimed,
                                    None if p.symbol.startswith("Conn") or p.symbol == "USB_C" else p.group)
                ext = chain_extent(m, nodes)
            length, up, down = ext
            if rows:
                y += max(G, math.ceil((prev_down + up + 1.0) / G) * G)
            rows.append((num, nm, y, nodes))
            prev_down = down
            maxlen = max(maxlen, length)
        sides.append((rows, d, maxlen))
    longest = max([len(nm) for _, nm, _ in pins] + [4])
    half = max(5.08, math.ceil((longest * 1.27 * 0.75 + 2.0) / G) * G) * (1 if right else 0.5) + (G if not right else 0)
    half = math.ceil(half / G) * G
    hl = sides[0][0][-1][2] if sides[0][0] else 0
    hr = sides[1][0][-1][2] if sides[1][0] else 0
    height = max(hl, hr)
    return {"ref": ref, "part": p, "sides": sides, "half": half, "height": height,
            "left_len": sides[0][2] + 4, "right_len": sides[1][2] + 4 if right else 0}


def draw_anchor(sh, m, key, a, origin):
    ox, oy = origin
    p = a["part"]
    half = a["half"]
    top, bottom = -2 * G, a["height"] + 2 * G
    rows_l = [(n, nm, dy) for n, nm, dy, _ in a["sides"][0][0]]
    rows_r = [(n, nm, dy) for n, nm, dy, _ in a["sides"][1][0]]
    lib_id = f"picklereef_sch:{p.ref}"
    text = anchor_symbol_text(lib_id, rows_l, rows_r, half, top, bottom, re.sub(r"\d+$", "", p.ref), p.value)
    sh.symbol(lib_id, (ox, oy), 0, p.ref, p.value, p.footprint, [str(n) for n, _, _ in p.pins], lib_text=text,
              props_at=((ox - half, oy + top - 1.27, 0, "left"), (ox - half, oy + bottom + 1.27, 0, "left")))
    for (rows, d, _), x in ((a["sides"][0], ox - half - G), (a["sides"][1], ox + half + G)):
        for num, nm, dy, nodes in rows:
            at = (round(x, 4), round(oy + dy, 4))
            sh.points[at] += 1
            if nodes is None:
                sh.noconnect(at)
            else:
                draw_chain(sh, m, key, nodes, at, d)


# ---------------------------------------------------------------- leftover parts
def draw_leftover(sh, m, key, ref, at):
    p = m.parts[ref]
    pins = [(str(n), net) for n, _, net in p.pins]
    (pa, na), (pb, nb) = pins
    # the more positive net on top: a supply above, ground below
    def rank(n):
        return 0 if n is None else (2 if is_gnd(n) else (0 if is_rail(n) else 1))
    if rank(na) > rank(nb):
        (pa, na), (pb, nb) = (pb, nb), (pa, na)
    end, _, L = place_two_pin(sh, p, pa, at, (0, 1))
    for pt, net, up in ((at, na, True), (end, nb, False)):
        if net is None:
            sh.noconnect(pt)
        elif is_power(net) and is_gnd(net) != up:   # a supply on top or a ground below: its power symbol
            power_symbol(sh, net, pt)
            sh.points[pt] += 1
        else:                                         # (a ground on top gets a label: its symbol would hit the part)
            tail = (pt[0], pt[1] + (-G if up else G))
            sh.wire(pt, tail)
            sh.label(net, tail, 90 if up else 270, m.leaves_sheet(net, key))


# ---------------------------------------------------------------- one sheet
def build_sheet(m, key, title, root_uuid):
    sh = Sheet(key, title, m.bd["name"], root_uuid)
    refs = [r for r in m.parts if m.sheet_of[r] == key]
    anchors = [r for r in refs if not m.two_pin(r)]
    anchors.sort(key=lambda r: -len(m.parts[r].pins))
    # two-pin parts with no chip on the sheet (a switch or LED on its own) are drawn as leftovers
    claimed = set()
    plans = [plan_anchor(m, key, r, claimed) for r in anchors]
    # shelf-pack the anchors
    margin, gap = 20.0, 12.0
    cells = []
    for a in plans:
        w = a["left_len"] + 2 * a["half"] + a["right_len"]
        h = a["height"] + 4 * G
        up = max([0] + [ext_up(m, nodes) for rows, _, _ in a["sides"] for _, _, _, nodes in rows[:1] if nodes])
        cells.append((a, w, h + 30))
    width = max(380.0, max([w for _, w, _ in cells] + [0]) + 2 * margin)
    x, y, rowh = margin, 40.0, 0.0
    for a, w, h in cells:
        if x + w > width - margin and x > margin:
            x, y, rowh = margin, y + rowh + gap, 0.0
        origin = (snap(x + a["left_len"] + a["half"], G), snap(y + 20, G))
        draw_anchor(sh, m, key, a, origin)
        x += w + gap
        rowh = max(rowh, h)
    y += rowh + gap
    left = [r for r in refs if r not in claimed and m.two_pin(r)]
    left.sort(key=lambda r: (m.parts[r].group, r))
    if left:
        sh.text("Supply, decoupling and other parts", (margin, y + 4), 2.0)
        x, y = margin + 5, y + 20
        for r in left:
            if x > width - margin - 10:
                x, y = margin + 5, y + 32
            draw_leftover(sh, m, key, r, (snap(x, G), snap(y, G)))
            x += 15.24
        y += 32
    flags = [n for n in sorted(POWER_SYMS) if m.flag_sheet.get(n) == key]
    if flags:
        y += 8
        sh.text("Power flags (tell ERC these nets are driven)", (margin, y), 1.5, bold=False)
        for i, n in enumerate(flags):
            at0 = (snap(margin + 10 + i * 25.4, G), snap(y + 12.7, G))
            at = (round(at0[0] + 2 * G, 4), at0[1])
            power_symbol(sh, n, at0)
            sh.wire(at0, at)
            PWR_COUNT[0] += 1
            sh.symbol("power:PWR_FLAG", at, 0, f"#FLG{PWR_COUNT[0]:03d}", "PWR_FLAG", "", ["1"], hide_ref=True,
                      props_at=((at[0], at[1] - 5, 0, "left"), (at[0], at[1] + (5 if is_gnd(n) else -5), 0, "left")))
            sh.points[at] += 1
        y += 25
    sh.text(title, (margin, 25), 3.0)
    # junctions where three or more ends meet
    for pt, n in sh.points.items():
        if n >= 3:
            sh.junction(pt)
    sh.size = (math.ceil(width), math.ceil(max(y + 20, 200)))
    return sh


def ext_up(m, nodes):
    return chain_extent(m, nodes)[1]


# ---------------------------------------------------------------- files
def lib_symbols_text(libs):
    return "(lib_symbols " + " ".join(libs.values()) + ")"


def sheet_file_text(sh, m):
    W, H = sh.size
    return "\n".join([
        f'(kicad_sch (version 20231120) (generator "picklereef_gen") (generator_version "1.0") (uuid {q(sh.file_uuid)})',
        f'(paper "User" {W} {H})',
        f'(title_block (title {q(m.bd["title"] + ": " + sh.title)}) (date {q(DATE)}) (rev {q(REV)}) '
        f'(comment 1 "GENERATED by hardware/gen/schematic.py from boards.py - edit the data, not this file"))',
        lib_symbols_text(sh.libs)] + sh.items + [")"]) + "\n"


ROOT_ROWS = {"picklereef-control": (["power", "inputs", "mcu", "motors"], ["gyre_a", "gyre_b", "pump"])}


def root_file_text(m, sheets, root_uuid):
    """Sheets in two rows with a wiring channel between them: upper-row sheets have their pins on the bottom edge,
    lower-row sheets on the top edge, and every net between sheets is a real wire through its own channel track.
    Upper-row pins sit on a 5.08 mm pitch, lower-row pins half a pitch off, so no two nets ever share an x."""
    name = m.bd["name"]
    by_key = {sh.key: sh for sh in sheets}
    upper, lower = ROOT_ROWS.get(name, ([sh.key for sh in sheets[: (len(sheets) + 1) // 2]],
                                        [sh.key for sh in sheets[(len(sheets) + 1) // 2:]]))
    P = 2 * G
    items = []

    def add_wire(a, b, tag):
        items.append(f'(wire (pts (xy {f(a[0])} {f(a[1])}) (xy {f(b[0])} {f(b[1])})) (stroke (width 0) (type default)) '
                     f'(uuid {q(uid(name, "rootwire", tag, a, b))}))')

    geo = {}

    def size(sh):
        n = len(sh.hier)
        longest = max([len(x) for x in sh.hier] + [len(sh.title) // 2])
        w = max(50.8, gsnap((n + 1) * P + (G if sh.key in lower else 0)))
        h = max(25.4, gsnap(longest * 1.3 + 10))
        return w, h

    # place the rows (x origins on the 5.08 grid)
    x0, y_up = 30.48, 50.8
    x = x0
    for k in upper:
        w, h = size(by_key[k])
        geo[k] = [x, y_up, w, h]
        x += math.ceil((w + 30) / P) * P
    up_bottom = max(geo[k][1] + geo[k][3] for k in upper)
    # nets crossing between sheets
    nets = sorted({n for sh in sheets for n in sh.hier})
    chan0 = up_bottom + 3 * G
    y_low = chan0 + len(nets) * G + 3 * G
    x = x0
    for k in lower:
        w, h = size(by_key[k])
        geo[k] = [x, y_low, w, h]
        x += math.ceil((w + 30) / P) * P
    # pin order along each edge: by where the net's other sheets are, so the wires cross as little as possible
    centre = {k: g[0] + g[2] / 2 for k, g in geo.items()}
    pin_x = {}
    for k, g in geo.items():
        sh = by_key[k]
        def where(n):
            others = [centre[o.key] for o in sheets if n in o.hier and o.key != k]
            return sum(others) / len(others) if others else centre[k]
        off = G if k in lower else 0.0
        for i, n in enumerate(sorted(sh.hier, key=lambda n: (where(n), n))):
            pin_x[(k, n)] = round(g[0] + off + (i + 1) * P, 4)
    # channel tracks: nets between top-row blocks nearest the top (short spans first), nets down to the bottom row
    # nearest the bottom (long spans first), so a drop crosses as few tracks as it can
    def track_key(n):
        xs = [pin_x[(sh.key, n)] for sh in sheets if n in sh.hier]
        span = max(xs) - min(xs)
        low = any(n in by_key[k].hier for k in lower)
        return (low, -span if low else span, n)
    chan = {n: chan0 + i * G for i, n in enumerate(sorted(nets, key=track_key))}
    sheet_items = []
    for idx, sh in enumerate(sheets):
        x, y, w, h = geo[sh.key]
        lowrow = sh.key in lower
        edge_y = y if lowrow else y + h
        pins = []
        for n in sorted(sh.hier):
            px = pin_x[(sh.key, n)]
            pins.append(f'(pin {q(n)} bidirectional (at {f(px)} {f(edge_y)} {90 if lowrow else 270}) '
                        f'(effects (font (size 1.27 1.27)) (justify right)) (uuid {q(uid(name, "sheetpin", sh.key, n))}))')
        sheet_items.append(
            f'(sheet (at {f(x)} {f(y)}) (size {f(w)} {f(h)}) (fields_autoplaced yes) (stroke (width 0.1524) (type solid)) '
            f'(fill (color 255 255 225 1.0000)) (uuid {q(sh.uuid)}) '
            f'(property "Sheetname" {q(sh.title)} (at {f(x)} {f(y - 0.7)} 0) (effects (font (size 1.8 1.8) bold) (justify left bottom))) '
            f'(property "Sheetfile" {q(name + "_" + sh.key + ".kicad_sch")} (at {f(x)} {f(y + h + 0.6)} 0) '
            f'(effects (font (size 1.27 1.27)) (justify left top) (hide yes))) '
            + "".join(pins) +
            f' (instances (project {q(name)} (path {q("/" + root_uuid)} (page {q(str(idx + 2))})))))')
    # wires: each pin drops to its net's channel track; the track runs between the outermost pins
    for n in nets:
        cy = round(chan[n], 4)
        xs = []
        for sh in sheets:
            if n not in sh.hier:
                continue
            x, y, w, h = geo[sh.key]
            px = pin_x[(sh.key, n)]
            edge_y = y if sh.key in lower else y + h
            add_wire((px, edge_y), (px, cy), n)
            xs.append(px)
        xs.sort()
        for a_, b_ in zip(xs, xs[1:]):
            add_wire((a_, cy), (b_, cy), n)
        for xm in xs[1:-1]:
            items.append(f'(junction (at {f(xm)} {f(cy)}) (diameter 0) (color 0 0 0 0) (uuid {q(uid(name, "rootj", n, xm))}))')
        # anchored on the track's own left end: a stub further left could end on another net's drop and short it
        items.append(global_label(n, (xs[0], cy), 180, uid(name, "rootlabel", n)))
    W = max(480, math.ceil(max(g[0] + g[2] for g in geo.values()) + 40))
    H = max(297, math.ceil(max(g[1] + g[3] for g in geo.values()) + 50))
    return "\n".join([
        f'(kicad_sch (version 20231120) (generator "picklereef_gen") (generator_version "1.0") (uuid {q(root_uuid)})',
        f'(paper "User" {W} {H})',
        f'(title_block (title {q(m.bd["title"])}) (date {q(DATE)}) (rev {q(REV)}) '
        f'(comment 1 "GENERATED by hardware/gen/schematic.py from boards.py - edit the data, not this file") '
        f'(comment 2 "Pin map: docs/io-table.md"))',
        f'(text {q(m.bd["title"] + ": block schematic. Open a block to see its wiring; power rails use power symbols on every sheet.")} '
        f'(exclude_from_sim no) (at 30.48 30.48 0) (effects (font (size 2.5 2.5) bold) (justify left bottom)) (uuid {q(uid(name, "roottext"))}))',
        "(lib_symbols)"] + sheet_items + items + ['(sheet_instances (path "/" (page "1")))', ")"]) + "\n"


def custom_lib_text(sheets):
    chunks = []
    for sh in sheets:
        for lib_id, t in sh.libs.items():
            if lib_id.startswith("picklereef_sch:"):
                chunks.append(t.replace(f'(symbol {q(lib_id)}', f'(symbol {q(lib_id.split(":")[1])}', 1))
    return '(kicad_symbol_lib (version 20231120) (generator "picklereef_gen")\n' + "\n".join(chunks) + "\n)\n"


def write(bd, proj_dir):
    m = Model(bd)
    name = bd["name"]
    root_uuid = uid(name, "root")
    sheets = [build_sheet(m, k, t, root_uuid) for k, t in m.sheet_list]
    for sh in sheets:
        (proj_dir / f"{name}_{sh.key}.kicad_sch").write_text(sheet_file_text(sh, m), encoding="utf-8")
    (proj_dir / f"{name}.kicad_sch").write_text(root_file_text(m, sheets, root_uuid), encoding="utf-8")
    (proj_dir / "picklereef_sch.kicad_sym").write_text(custom_lib_text(sheets), encoding="utf-8")
    tbl = proj_dir / "sym-lib-table"
    t = tbl.read_text() if tbl.exists() else "(sym_lib_table\n  (version 7)\n)\n"
    if "picklereef_sch" not in t:
        t = t.rstrip().rstrip(")") + ('  (lib (name "picklereef_sch")(type "KiCad")(uri "${KIPRJMOD}/picklereef_sch.kicad_sym")'
                                     '(options "")(descr "Generated per-board chip and connector symbols"))\n)\n')
        tbl.write_text(t)
    # the path each part has in this schematic, for linking the PCB's footprints
    return {r: f"/{s.uuid}/{uid(name, 'sym', r)}" for s in sheets for r in m.parts if m.sheet_of[r] == s.key}, root_uuid


# ---------------------------------------------------------------- check
def check(bd, proj_dir):
    """Export the netlist with kicad-cli and compare it, pin for pin, with boards.py."""
    out = proj_dir / "_check.net"
    subprocess.run([str(KCLI), "sch", "export", "netlist", "-o", str(out), str(proj_dir / f'{bd["name"]}.kicad_sch')],
                   check=True, capture_output=True)
    t = out.read_text(encoding="utf-8")
    out.unlink()
    got, got_name = set(), {}
    for nm in re.finditer(r'\(net\s+\(code', t):
        blk = _sexpr_block(t, nm.start())
        nodes = re.findall(r'\(node\s+\(ref\s+"([^"]+)"\)\s+\(pin\s+"([^"]+)"\)', blk)
        nodes = frozenset(n for n in nodes if not n[0].startswith("#"))
        if nodes:
            got.add(nodes)
            got_name[nodes] = re.search(r'\(name\s+"([^"]*)"', blk).group(1)
    want = defaultdict(set)
    for p in bd["parts"]:
        for n, _, net in p.pins:
            if net:
                want[net].add((p.ref, str(n)))
    want_sets = {frozenset(v) for v in want.values()}
    # kicad lists unconnected pins as one-node nets; boards.py leaves them out (net None)
    got_multi = {s for s in got if len(s) > 1}
    want_multi = {s for s in want_sets if len(s) > 1}
    missing = want_multi - got_multi
    extra = got_multi - want_multi
    names = {frozenset(v): k for k, v in want.items()}
    for s in sorted(missing, key=lambda s: names.get(s, ""))[:30]:
        print("  MISSING / SPLIT:", names.get(s, "?"), sorted(s)[:8])
    for s in list(extra)[:30]:
        print("  EXTRA / MERGED:", sorted(s)[:8])
    renamed = [(names[s_], got_name[s_]) for s_ in want_multi & got_multi if names[s_] != got_name[s_]]
    for a_, b_ in sorted(renamed)[:30]:
        print(f"  NAME: boards.py {a_!r}, schematic {b_!r}")
    print(f"netlist check: {len(want_multi)} nets in boards.py, {len(got_multi)} in the schematic, "
          f"{len(missing)} missing, {len(extra)} extra, {len(renamed)} named differently")
    return not missing and not extra and not renamed


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args:
        sys.exit("usage: schematic.py [--check] <board name>, e.g. picklereef-control")
    bds = {b["name"]: b for b in (boards.control_board(), boards.mains())}
    for name in args:
        bd = bds[name]
        proj = KICAD_DIR / name
        if "--check-only" not in sys.argv:
            write(bd, proj)
            print(f"{name}: schematic written")
        if "--check" in sys.argv or "--check-only" in sys.argv:
            if not check(bd, proj):
                sys.exit(1)


if __name__ == "__main__":
    main()
