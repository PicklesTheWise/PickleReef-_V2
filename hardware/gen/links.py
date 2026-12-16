"""Write the complete wire-link list for a routed PickleReef board.

    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/links.py <board-name>

Two kinds of link, both fitted on the component side with insulated wire:
  ROUTED  - an F.Cu track run placed by the router (ends in via holes; follow the drawn path)
  DIRECT  - a connection the router could not complete: wire it pad to pad
Output: hardware/out/<board>-links.csv and a printed summary.
"""
import csv
import json
import subprocess
import sys
from pathlib import Path

import pcbnew

HW = Path(__file__).resolve().parent.parent
CLI = "C:/Program Files/KiCad/10.0/bin/kicad-cli.exe"
OX, OY = 20.0, 20.0  # board origin used by build.py


def routed_runs(board):
    segs = [t for t in board.GetTracks() if t.GetLayer() == pcbnew.F_Cu and t.GetClass() == "PCB_TRACK"]
    key = lambda p: (round(pcbnew.ToMM(p.x), 3), round(pcbnew.ToMM(p.y), 3))
    parent = {}

    def find(a):
        while parent.setdefault(a, a) != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    for t in segs:
        parent[find(key(t.GetStart()))] = find(key(t.GetEnd()))
    runs = {}
    for t in segs:
        r = runs.setdefault(find(key(t.GetStart())), {"net": t.GetNetname(), "len": 0.0, "deg": {}})
        r["len"] += pcbnew.ToMM(t.GetLength())
        for p in (key(t.GetStart()), key(t.GetEnd())):
            r["deg"][p] = r["deg"].get(p, 0) + 1
    out = []
    for r in runs.values():
        ends = [p for p, d in r["deg"].items() if d == 1] or list(r["deg"])[:2]
        out.append(("ROUTED", r["net"], f"({ends[0][0] - OX:.1f}, {ends[0][1] - OY:.1f})",
                    f"({ends[-1][0] - OX:.1f}, {ends[-1][1] - OY:.1f})", round(r["len"], 1)))
    return out


def direct_links(pcb):
    rpt = HW / "out" / (pcb.stem + "-drc.json")
    subprocess.run([CLI, "pcb", "drc", "--format", "json", "--severity-error", "-o", str(rpt), str(pcb)],
                   check=True, capture_output=True)
    data = json.loads(rpt.read_text())
    out = []
    for u in data.get("unconnected_items", []):
        items = u.get("items", [])
        if len(items) < 2:
            continue
        a, b = items[0], items[1]
        desc = lambda it: f'{it["description"]} @({it["pos"]["x"] - OX:.1f}, {it["pos"]["y"] - OY:.1f})'
        net = a["description"].split("[")[1].split("]")[0] if "[" in a["description"] else ""
        dist = ((a["pos"]["x"] - b["pos"]["x"]) ** 2 + (a["pos"]["y"] - b["pos"]["y"]) ** 2) ** 0.5
        out.append(("DIRECT", net, desc(a), desc(b), round(dist, 1)))
    return out


def write_vias(board, name):
    """Double-sided boards: list every via (each one is a hand-soldered wire rivet)."""
    vias = [t for t in board.GetTracks() if t.GetClass() == "PCB_VIA"]
    out = HW / "out" / f"{name}-vias.csv"
    with out.open("w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["via", "net", "x_mm", "y_mm", "drill_mm"])
        for i, v in enumerate(sorted(vias, key=lambda v: (v.GetPosition().y, v.GetPosition().x)), 1):
            w.writerow([f"V{i}", v.GetNetname(), round(pcbnew.ToMM(v.GetPosition().x) - OX, 2),
                        round(pcbnew.ToMM(v.GetPosition().y) - OY, 2), round(pcbnew.ToMM(v.GetDrillValue()), 2)])
    return len(vias), out


def main():
    name = sys.argv[1]
    pcb = HW / "kicad" / name / f"{name}.kicad_pcb"
    board = pcbnew.LoadBoard(str(pcb))
    if False:  # double-sided boards only (none now): F.Cu is copper, vias are rivets
        n, vout = write_vias(board, name)
        rows = direct_links(pcb)
        print(f"{name}: {n} vias -> {vout}")
    else:
        rows = routed_runs(board) + direct_links(pcb)
    out = HW / "out" / f"{name}-links.csv"
    with out.open("w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["link", "type", "net", "end_a", "end_b", "length_mm"])
        for i, r in enumerate(rows, 1):
            w.writerow([f"W{i}", *r])
    n_r = sum(r[0] == "ROUTED" for r in rows)
    print(f"{name}: {len(rows)} links ({n_r} routed on F.Cu, {len(rows) - n_r} direct pad-to-pad) -> {out}")


if __name__ == "__main__":
    main()
