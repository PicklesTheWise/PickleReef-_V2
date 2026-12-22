"""Trace every signal pin of the control board's ESP32, IO expander and I2C switch to where it ends up, from the
netlist in boards.py, and draw it as docs/control-board-pin-trace.svg.

Read-only: it imports boards.py and writes only the SVG. Run:  python pin_trace.py [--text]
A pin's net is followed through series resistors (and the 2-pin net ties) to every IC, connector, switch or LED on
it. A resistor or capacitor from the net to a supply or ground is shown as a tag (pull-up, pull-down, filter).
"""
import io, sys
from collections import defaultdict
from pathlib import Path
from xml.sax.saxutils import escape

sys.path.insert(0, str(Path(__file__).parent))
import boards  # noqa: E402

GND_NETS = lambda n: n == "GND" or n.startswith("PGND")
SUPPLY = lambda n: n.startswith("+") or n.startswith("AVDD") or n in ("VBUS", "DVDD") or n.startswith("VM_")
PASSIVE = ("R", "C", "NT", "FB")

board = boards.control_board()
parts = {p.ref: p for p in board["parts"]}
on_net = defaultdict(list)                       # net -> [(ref, pin number, pin name)]
for p in board["parts"]:
    for n, nm, net in p.pins:
        if net:
            on_net[net].append((p.ref, str(n), nm))


def is_passive(ref):
    p = parts[ref]
    return ref.rstrip("0123456789") in PASSIVE and len(p.pins) == 2


def other_net(ref, pin):
    for n, _, net in parts[ref].pins:
        if str(n) != pin:
            return net


def trace(net, start, seen=None):
    """-> (tags, ends, series) for a net reached from part/pin `start`. series is a list of
    (ref, value, next_net, sub_trace) hops through series resistors."""
    seen = seen if seen is not None else {net}
    tags, ends, series = [], [], []
    for ref, pin, nm in on_net[net]:
        if (ref, pin) == start:
            continue
        p = parts[ref]
        if is_passive(ref):
            o = other_net(ref, pin)
            kind = ref.rstrip("0123456789")
            if o is None:
                continue
            if GND_NETS(o):
                tags.append((ref, p.value, "to GND" if kind == "R" else "filter to GND"))
            elif SUPPLY(o):
                tags.append((ref, p.value, f"pull-up to {o.lstrip('+')}" if kind == "R" else f"to {o}"))
            elif o in seen:
                continue
            else:
                seen.add(o)
                series.append((ref, p.value, o, trace(o, (ref, other_pin(ref, pin)), seen)))
        else:
            ends.append((ref, pin, nm))
    return tags, ends, series


def other_pin(ref, pin):
    for n, _, _ in parts[ref].pins:
        if str(n) != pin:
            return str(n)


def flatten(net, t):
    """One row: the chain of hops along the wire. Each hop = (net, tags, ends); series parts between hops."""
    tags, ends, series = t
    chain = [("net", net, tags, ends)]
    if len(series) == 1 and not ends:
        ref, val, o, sub = series[0]
        chain.append(("part", ref, val))
        chain += flatten(o, sub)
    else:
        for ref, val, o, sub in series:          # branches: show as extra hops in order
            chain.append(("part", ref, val))
            chain += flatten(o, sub)
    return chain


SKIP_NETS = {"GND", "+3V3", "+5V", "+12V", "+24V"}


def chip_rows(ref):
    rows = []
    for n, nm, net in parts[ref].pins:
        if not net or net in SKIP_NETS or GND_NETS(net):
            continue
        rows.append((str(n), nm, net, flatten(net, trace(net, (ref, str(n)), {net}))))
    return rows


def endname(ref, pin, nm):
    p = parts[ref]
    pn = nm if nm not in ("~", str(pin)) else ""
    return f"{ref} {p.value}", (f"{pn} (pin {pin})" if pn else f"pin {pin}"), p.group


def merged(ends):
    """Endpoints grouped by part: one label per part, its pins joined (USB-C D- is on A7 and B7)."""
    by = {}
    for ref, pin, nm in ends:
        by.setdefault(ref, []).append((pin, nm))
    res = []
    for ref, pins in by.items():
        p = parts[ref]
        names = sorted({nm for _, nm in pins if nm not in ("~",) and nm != _})
        nums = ", ".join(pn for pn, _ in pins)
        b = (f"{' / '.join(names)}  (pin {nums})" if names else f"pin {nums}")
        res.append((f"{ref}  {p.value}", b, p.group))
    return res


# ------------------------------------------------------------------ text dump
def text():
    for chip in CHIPS:
        print(f"\n=== {chip} {parts[chip].value}")
        for n, nm, net, chain in chip_rows(chip):
            s = []
            for h in chain:
                if h[0] == "part":
                    s.append(f"[{h[1]} {h[2]}]")
                else:
                    _, hn, tags, ends = h
                    bit = hn
                    if tags:
                        bit += " {" + ", ".join(f"{r} {v} {k}" for r, v, k in tags) + "}"
                    if ends:
                        bit += " -> " + ", ".join(f"{r}.{nmn}/{pn}" for r, pn, nmn in ends)
                    s.append(bit)
            print(f"{n:>3} {nm:<8} " + "  ".join(s))


CHIPS = ["U1", "U9", "U103"]

# ------------------------------------------------------------------ drawing
SECTIONS = board["sections"]                     # [(silkscreen box label, [part groups])], board order
SEC_OF = {g: lab for lab, gs in SECTIONS for g in gs}
SEC_ORDER = ["ESP32", "USB", "INPUTS", "INPUT CONDITIONING", "MOTOR DRIVERS", "MAINS LINK",
             "GYRE A", "GYRE B", "RETURN PUMP", "24V IN", "12V BUCK", "5V BUCK"]
SEC_COL = {"ESP32": "#1e8449", "USB": "#7f8c8d", "INPUTS": "#2c6fbb", "INPUT CONDITIONING": "#2874a6",
           "MOTOR DRIVERS": "#b9770e", "MAINS LINK": "#7d3c98", "GYRE A": "#c0392b", "GYRE B": "#d35400",
           "RETURN PUMP": "#16a085", "24V IN": "#922b21", "12V BUCK": "#a04000", "5V BUCK": "#a04000"}
# U1 and U9 functions come from docs/io-table.md (its Net -> Function columns); the switch's are named here
MUX_FN = {"_A": "Gyre A drive + INA226", "_B": "Gyre B drive + INA226", "_P": "Return pump drive + INA226",
          "_X": "Spare header J21 (front-panel LCD)"}


def io_functions():
    fn = {}
    doc = Path(__file__).resolve().parents[2] / "docs" / "io-table.md"
    for line in io.open(doc, encoding="utf-8"):
        c = [x.strip() for x in line.strip().strip("|").split("|")]
        if len(c) >= 4:
            for k, cell in enumerate(c):
                if cell.startswith("`") and cell.endswith("`") and k + 1 < len(c):
                    fn.setdefault(cell.strip("`"), c[k + 1])
                    break
    return fn


FUNC = io_functions()


def function(chip, net):
    if chip == "U103" and net[-2:] in MUX_FN:
        return ("Data: " if net.startswith("SDA") else "Clock: ") + MUX_FN[net[-2:]]
    return FUNC.get(net, "")


def row_section(chain, chip):
    """The section a pin belongs to: the board section of the connector it reaches, else of its first endpoint
    off the three traced chips, else of its first endpoint."""
    ends = [ref for h in chain if h[0] == "net" for ref, _, _ in h[3]]
    pick = ([r for r in ends if r.startswith("J")] or [r for r in ends if r not in CHIPS] or ends or [None])[0]
    return SEC_OF.get(parts[pick].group, "ESP32") if pick else "ESP32"


def tw(s, size=12):
    return len(s) * size * 0.56


def svg():
    body = []
    add = body.append
    ROW, HEAD = 46, 26
    X0, CHIPW = 30, 470
    PX = X0 + CHIPW
    y, maxx = 112, 0
    for chip in CHIPS:
        p = parts[chip]
        rows = [(row_section(ch, chip), n, nm, net, ch) for n, nm, net, ch in chip_rows(chip)]
        rows.sort(key=lambda r: (SEC_ORDER.index(r[0]) if r[0] in SEC_ORDER else 99, int(r[1])))
        nsec = len({r[0] for r in rows})
        h = len(rows) * ROW + nsec * HEAD + 16
        add(f'<text x="{X0}" y="{y}" font-size="18" font-weight="700" fill="#1e8449">{escape(chip)}  {escape(p.value)}</text>')
        top = y + 12
        add(f'<rect x="{X0}" y="{top}" width="{CHIPW}" height="{h}" rx="8" fill="#e6f5ec" stroke="#1e8449" stroke-width="2"/>')
        ry, cur, k = top + 8, None, 0
        for sec, n, nm, net, chain in rows:
            if sec != cur:
                cur, k = sec, 0
                c = SEC_COL.get(sec, "#555")
                add(f'<rect x="{X0 + 2}" y="{ry + 4}" width="2200" height="{HEAD - 6}" fill="{c}" opacity="0.10"/>')
                add(f'<text x="{PX + 10}" y="{ry + 19}" font-size="12" font-weight="700" fill="{c}" letter-spacing="1">{escape(sec)}</text>')
                ry += HEAD
            if k % 2:
                add(f'<rect x="{PX}" y="{ry}" width="2200" height="{ROW}" fill="#f6f8fa"/>')
            k += 1
            cy = ry + ROW / 2
            fn = function(chip, net)
            if len(fn) > 62:
                fn = fn[:60].rsplit(" ", 1)[0] + "..."
            add(f'<text x="{X0 + 12}" y="{cy + 4}" font-size="12" fill="#555">{escape(fn)}</text>')
            add(f'<text x="{PX - 10}" y="{cy + 4}" font-size="13" text-anchor="end" fill="#222"><tspan font-weight="700">{escape(nm)}</tspan>  <tspan fill="#888">{escape(n)}</tspan></text>')
            x = PX
            for h_ in chain:
                if h_[0] == "part":
                    _, ref, val = h_
                    label = f"{ref} {val}"
                    w = tw(label, 11) + 12
                    add(f'<rect x="{x}" y="{cy - 9}" width="{w}" height="18" rx="3" fill="#fff" stroke="#444"/>')
                    add(f'<text x="{x + w / 2}" y="{cy + 4}" font-size="11" text-anchor="middle">{escape(label)}</text>')
                    x += w
                    continue
                _, hn, tags, ends = h_
                tag_txt = ", ".join(f"{r} {v} {kk}" for r, v, kk in tags)
                seg = max(tw(hn, 11) + 24, 110, tw(tag_txt, 10) + 16 if tag_txt else 0)
                add(f'<line x1="{x}" y1="{cy}" x2="{x + seg}" y2="{cy}" stroke="#555" stroke-width="1.6"/>')
                add(f'<text x="{x + 8}" y="{cy - 5}" font-size="11" fill="#2c6fbb" font-weight="600">{escape(hn)}</text>')
                if tag_txt:
                    add(f'<text x="{x + 8}" y="{cy + 15}" font-size="10" fill="#b9770e">{escape(tag_txt)}</text>')
                x += seg
                for a, b, g in merged(ends):
                    c = SEC_COL.get(SEC_OF.get(g, ""), "#555")
                    w = max(tw(a, 11) * 1.1, tw(b, 11)) + 16
                    add(f'<rect x="{x}" y="{cy - 17}" width="{w}" height="34" rx="6" fill="{c}14" stroke="{c}" stroke-width="1.4"/>')
                    add(f'<text x="{x + 8}" y="{cy - 3}" font-size="11" font-weight="700" fill="{c}">{escape(a)}</text>')
                    add(f'<text x="{x + 8}" y="{cy + 11}" font-size="11" fill="#222">{escape(b)}</text>')
                    x += w + 8
            add(f'<circle cx="{PX}" cy="{cy}" r="3" fill="#1e8449"/>')
            maxx = max(maxx, x)
            ry += ROW
        y = top + h + 60
    W, H = int(maxx + 40), int(y)
    body = [b.replace('width="2200"', f'width="{W - PX - 10}"') if 'width="2200"' in b and 'x="' + str(X0 + 2) + '"' not in b
            else b.replace('width="2200"', f'width="{W - X0 - 14}"') for b in body]
    head = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="Segoe UI, Helvetica, Arial, sans-serif">',
            f'<rect width="{W}" height="{H}" fill="#fff"/>',
            '<text x="30" y="38" font-size="24" font-weight="700" fill="#222">PickleReef V2: control board pin trace</text>',
            '<text x="30" y="58" font-size="13" fill="#666">Generated from the netlist in hardware/gen/boards.py by hardware/gen/pin_trace.py.</text>',
            '<text x="30" y="76" font-size="13" fill="#666">Each row follows one pin: net (blue), series parts (boxed), pull-ups and filters (amber), '
            'and every part pin the net ends on, coloured by its silkscreen section.</text>']
    return "\n".join(head + body + ["</svg>"])


if __name__ == "__main__":
    if "--text" in sys.argv:
        text()
    else:
        dst = Path(__file__).resolve().parents[2] / "docs" / "control-board-pin-trace.svg"
        io.open(dst, "w", encoding="utf-8", newline="\n").write(svg())
        print(dst)
