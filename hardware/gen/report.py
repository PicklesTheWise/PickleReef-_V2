"""Quick text reports on a board, for checking a build without opening KiCad.

    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/report.py <board> <report> [refs...]

board: picklereef-control | picklereef-mains. report:
    bom     parts grouped by value + footprint, with their references
    holes   drilled holes grouped by size (ref, footprint, smallest pad, PTH/NPTH)
    tracks  copper per layer and net, vias, zones, net/footprint count, board size
    conn    position (from the board's top-left corner), rotation and pads of the refs given,
            e.g. "conn J1 J7" (used to line the mains connectors up with the control board's)
"""
import collections
import pathlib
import sys

import pcbnew

ROOT = pathlib.Path(__file__).resolve().parents[2]
mm = pcbnew.ToMM


def bom(b, _):
    g = collections.defaultdict(list)
    for fp in b.GetFootprints():
        g[(fp.GetValue(), str(fp.GetFPID().GetLibItemName()))].append(fp.GetReference())
    for (v, f), refs in sorted(g.items(), key=lambda x: sorted(x[1])[0]):
        print(f"{len(refs):3d}  {v:30s} {f:60s} {','.join(sorted(refs))}")


def holes(b, _):
    g = collections.defaultdict(collections.Counter)
    for fp in b.GetFootprints():
        for p in fp.Pads():
            d = p.GetDrillSize()
            if d.x == 0:
                continue
            try:
                sz = p.GetSize(pcbnew.B_Cu)
            except TypeError:
                sz = p.GetSize()
            attr = "NPTH" if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH else "PTH"
            g[round(mm(d.x), 2)][(fp.GetReference(), str(fp.GetFPID().GetLibItemName()),
                                  round(mm(min(sz.x, sz.y)), 2), attr)] += 1
    for dx in sorted(g):
        print(f"== {dx} mm ({sum(g[dx].values())})")
        for (ref, lib, w, attr), n in sorted(g[dx].items()):
            print(f"   {ref:6s} {lib:45s} pad {w:5.2f} {attr} x{n}")


def tracks(b, _):
    lay = collections.defaultdict(collections.Counter)
    width = collections.defaultdict(list)
    via_nets = collections.Counter()
    for t in b.GetTracks():
        if t.Type() == pcbnew.PCB_VIA_T:
            via_nets[t.GetNetname()] += 1
            continue
        lay[b.GetLayerName(t.GetLayer())][t.GetNetname()] += mm(t.GetLength())
        width[t.GetNetname()].append(mm(t.GetWidth()))
    print("copper layers", b.GetCopperLayerCount())
    for name, c in lay.items():
        print(f"== {name}: {sum(c.values()):.0f} mm over {len(c)} nets; longest:",
              ", ".join(f"{n}={v:.0f}" for n, v in c.most_common(8)))
    print("== widths")
    for n, ws in sorted(width.items()):
        print(f"  {n:30s} {len(ws):4d} segments  {min(ws):.2f}-{max(ws):.2f} mm")
    print("vias", sum(via_nets.values()), via_nets.most_common(10))
    print("== zones")
    for z in b.Zones():
        lays = ",".join(b.GetLayerName(l) for l in z.GetLayerSet().Seq())
        kind = "rule area " + z.GetZoneName() if z.GetIsRuleArea() else z.GetNetname()
        print(f"  {kind:24s} {lays:30s} prio={z.GetAssignedPriority()} area={z.Outline().Area() / 1e12:.0f} mm2")
    bb = b.GetBoardEdgesBoundingBox()
    print("nets", b.GetNetCount(), "footprints", len(b.GetFootprints()),
          "size", mm(bb.GetWidth()), "x", mm(bb.GetHeight()),
          "thickness", mm(b.GetDesignSettings().GetBoardThickness()))


def conn(b, refs):
    bb = b.GetBoardEdgesBoundingBox()
    ox, oy = mm(bb.GetLeft()), mm(bb.GetTop())
    for fp in b.GetFootprints():
        if fp.GetReference() not in refs:
            continue
        p = fp.GetPosition()
        print(fp.GetReference(), "at", round(mm(p.x) - ox, 2), round(mm(p.y) - oy, 2),
              "rot", fp.GetOrientationDegrees())
        for pad in fp.Pads():
            q = pad.GetPosition()
            print("   pad", pad.GetNumber(), pad.GetNetname(), round(mm(q.x) - ox, 2), round(mm(q.y) - oy, 2))


if __name__ == "__main__":
    if len(sys.argv) < 3 or sys.argv[2] not in ("bom", "holes", "tracks", "conn"):
        raise SystemExit(__doc__)
    name = sys.argv[1]
    board = pcbnew.LoadBoard(str(ROOT / "hardware" / "kicad" / name / f"{name}.kicad_pcb"))
    globals()[sys.argv[2]](board, sys.argv[3:])
