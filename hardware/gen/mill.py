"""CNC milling outputs and bare-copper renders for the single-sided mains board.

SUPERSEDED (2026-12-22): the mains board is now made by JLC/PCBWay as a 2-layer board (fab.py picklereef-mains).
This script only fits the old single-sided layout (copper on B.Cu only) and would overwrite the fab renders, so it
refuses to run while the board has F.Cu copper. Kept for reference.

    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/mill.py

Writes to hardware/out/mill/ (feed these to the CAM tool: FlatCAM, CamCraft, Carbide Copper or similar):
  picklereef-mains-B_Cu.gbr       copper to isolation-mill, as seen from the component side (the CAM tool mirrors
                                  it for bottom-side milling; mirror the drill and outline files the same way)
  picklereef-mains-Edge_Cuts.gbr  board outline and the 1.7 mm mains/SELV isolation slot (cut both with a 1.5 mm end
                                  mill, outline with tabs; the slot is a closed outline in its own right)
  picklereef-mains.drl            every hole in one Excellon file, metric, one tool per size (no plating at home,
                                  so plated and unplated holes are drilled alike)
  picklereef-mains-drills.csv     the drill list: size, count, what they are
All three files share one origin: the board's bottom-left corner, so every coordinate is positive.

For CamCraft, which takes DXF rather than Gerber, two more files in machine coordinates: seen from the COPPER side
(already mirrored left-right, so nothing needs flipping), board centre at 0,0 (CamCraft centres the stock there):
  picklereef-mains-cam.dxf        layer COPPER: one closed outline per connected copper island (33), merged, to
                                  isolate and to clear round; OUTLINE: the board edge; SLOT: the isolation slot
  picklereef-mains-cam-holes.json hole centres grouped by drill size, same coordinates

Also re-renders hardware/out/renders/mains top/bottom render.png and mains-iso.png as the milled board will look:
bare FR4, no solder mask, no silkscreen (the warning text is marked by hand after testing, not milled).
The board file itself is never changed.
"""
import collections
import csv
import json
import pathlib
import subprocess

import pcbnew

CLI = r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"
HW = pathlib.Path(__file__).resolve().parents[1]
NAME = "picklereef-mains"
PCB = HW / "kicad" / NAME / f"{NAME}.kicad_pcb"
OUT = HW / "out" / "mill"
RENDERS = HW / "out" / "renders"
SILK = (pcbnew.F_SilkS, pcbnew.B_SilkS)
STACKUP = """\t\t(stackup
\t\t\t(layer "F.SilkS" (type "Top Silk Screen"))
\t\t\t(layer "F.Paste" (type "Top Solder Paste"))
\t\t\t(layer "F.Mask" (type "Top Solder Mask") (color "#00000000") (thickness 0.01))
\t\t\t(layer "F.Cu" (type "copper") (thickness 0.035))
\t\t\t(layer "dielectric 1" (type "core") (color "FR4 natural") (thickness 1.51) (material "FR4") (epsilon_r 4.5) (loss_tangent 0.02))
\t\t\t(layer "B.Cu" (type "copper") (thickness 0.035))
\t\t\t(layer "B.Mask" (type "Bottom Solder Mask") (color "#00000000") (thickness 0.01))
\t\t\t(layer "B.Paste" (type "Bottom Solder Paste"))
\t\t\t(layer "B.SilkS" (type "Bottom Silk Screen"))
\t\t\t(copper_finish "None")
\t\t\t(dielectric_constraints no)
\t\t)
"""


def board_origin(board):
    """Drill/aux origin at the board's bottom-left corner, set in memory only."""
    bb = board.GetBoardEdgesBoundingBox()
    origin = pcbnew.VECTOR2I(bb.GetLeft(), bb.GetBottom())
    board.GetDesignSettings().SetAuxOrigin(origin)
    return origin


def plot_gerbers(board):
    pctl = pcbnew.PLOT_CONTROLLER(board)
    popt = pctl.GetPlotOptions()
    popt.SetOutputDirectory(str(OUT))
    popt.SetPlotFrameRef(False)
    popt.SetUseAuxOrigin(True)
    popt.SetUseGerberAttributes(True)
    popt.SetUseGerberProtelExtensions(False)
    popt.SetAutoScale(False)
    popt.SetScale(1)
    popt.SetMirror(False)
    popt.SetDrillMarksType(pcbnew.DRILL_MARKS_NO_DRILL_SHAPE)
    for layer, suffix in ((pcbnew.B_Cu, "B_Cu"), (pcbnew.Edge_Cuts, "Edge_Cuts")):
        pctl.SetLayer(layer)
        pctl.OpenPlotfile(suffix, pcbnew.PLOT_FORMAT_GERBER, suffix)
        pctl.PlotLayer()
    pctl.ClosePlot()


def write_drill(board, origin):
    w = pcbnew.EXCELLON_WRITER(board)
    w.SetOptions(False, False, origin, True)        # no mirror, full header, board-corner origin, merge PTH + NPTH
    w.SetFormat(True, pcbnew.EXCELLON_WRITER.DECIMAL_FORMAT)   # metric
    w.CreateDrillandMapFilesSet(str(OUT), True, False)       # drill file, no map


def drill_list(board):
    holes = collections.defaultdict(list)
    for fp in board.GetFootprints():
        for p in fp.Pads():
            if p.GetDrillSizeX():
                d = round(pcbnew.ToMM(p.GetDrillSizeX()), 2)
                if p.GetDrillSizeX() != p.GetDrillSizeY():
                    d = f"{d} x {round(pcbnew.ToMM(p.GetDrillSizeY()), 2)} slot"
                holes[d].append(fp.GetReference())
    with open(OUT / f"{NAME}-drills.csv", "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Drill (mm)", "Holes", "Parts"])
        for d in sorted(holes, key=str):
            w.writerow([d, len(holes[d]), " ".join(sorted(set(holes[d])))])
        # not a drill: the cutter for the outline and the 1.7 mm isolation slot (a 1.5 mm end mill leaves margin)
        w.writerow(["1.5 end mill", "outline + slot", "board edge, mains/SELV isolation slot (1.7 mm wide)"])
    return holes


def cam_xy(board):
    """KiCad board coordinates (top view, Y down) -> machine coordinates seen from the copper side, mm:
    mirrored left-right, Y up, board centre at 0,0."""
    bb = board.GetBoardEdgesBoundingBox()
    cx, cy = (bb.GetLeft() + bb.GetRight()) / 2, (bb.GetTop() + bb.GetBottom()) / 2
    return lambda x, y: (round(-(x - cx) / 1e6, 4), round(-(y - cy) / 1e6, 4))


MIN_SEG = 0.02  # mm: CAM tools join chain ends closer than ~0.01 mm, which breaks an outline with shorter segments


def clean(pts):
    """Drop vertices closer than MIN_SEG to the last kept one (KiCad's arc approximation leaves some), closing gap too."""
    out = []
    for p in pts:
        if not out or abs(p[0] - out[-1][0]) + abs(p[1] - out[-1][1]) >= MIN_SEG:
            out.append(p)
    while len(out) > 3 and abs(out[0][0] - out[-1][0]) + abs(out[0][1] - out[-1][1]) < MIN_SEG:
        out.pop()
    return out


def dxf_polyline(layer, pts):
    """A closed R12 POLYLINE (every DXF reader takes these)."""
    pts = clean(pts)
    out = ["0", "POLYLINE", "8", layer, "66", "1", "70", "1", "10", "0", "20", "0", "30", "0"]
    for x, y in pts:
        out += ["0", "VERTEX", "8", layer, "10", f"{x:.4f}", "20", f"{y:.4f}", "30", "0"]
    return out + ["0", "SEQEND", "8", layer]


def write_cam(board):
    xy = cam_xy(board)
    ents = []
    copper = pcbnew.SHAPE_POLY_SET()
    board.ConvertBrdLayerToPolygonalContours(pcbnew.B_Cu, copper)
    copper.Simplify()
    loops = []
    for i in range(copper.OutlineCount()):
        chains = [copper.Outline(i)] + [copper.Hole(i, j) for j in range(copper.HoleCount(i))]
        for ch in chains:
            loops.append(clean([xy(ch.CPoint(k).x, ch.CPoint(k).y) for k in range(ch.PointCount())]))
    # separate islands must not meet within the join tolerance either, or the CAM tool fuses their chains
    for a in range(len(loops)):
        for b in range(a + 1, len(loops)):
            near = min(abs(p[0] - q[0]) + abs(p[1] - q[1]) for p in loops[a] for q in loops[b])
            if near < MIN_SEG:
                raise SystemExit(f"copper islands {a} and {b} come within {near:.4f} mm")
    for pts in loops:
        ents += dxf_polyline("COPPER", pts)
    edges = sorted((d for d in board.GetDrawings() if d.GetLayer() == pcbnew.Edge_Cuts),
                   key=lambda d: -d.GetBoundingBox().GetArea())
    for n, d in enumerate(edges):  # the biggest closed shape is the board edge, the rest are slots
        poly = d.GetCorners() if d.GetShape() == pcbnew.SHAPE_T_RECT else None
        if poly is None:
            raise SystemExit(f"Edge.Cuts shape {d.GetShapeStr()} not handled: only rectangles are")
        ents += dxf_polyline("OUTLINE" if n == 0 else "SLOT", [xy(v.x, v.y) for v in poly])
    dxf = ["0", "SECTION", "2", "HEADER", "9", "$INSUNITS", "70", "4", "0", "ENDSEC",
           "0", "SECTION", "2", "ENTITIES", *ents, "0", "ENDSEC", "0", "EOF"]
    (OUT / f"{NAME}-cam.dxf").write_text("\n".join(dxf) + "\n")
    holes = collections.defaultdict(list)
    for fp in board.GetFootprints():
        for p in fp.Pads():
            if p.GetDrillSizeX():
                pos = p.GetPosition()
                holes[f"{pcbnew.ToMM(p.GetDrillSizeX()):.2f}"].append(list(xy(pos.x, pos.y)))
    (OUT / f"{NAME}-cam-holes.json").write_text(json.dumps(dict(sorted(holes.items())), indent=1))
    return copper.OutlineCount()


def render_copy():
    """A throwaway copy for the renders: silkscreen removed, solder mask made fully transparent."""
    board = pcbnew.LoadBoard(str(PCB))
    for d in [d for d in board.GetDrawings() if d.GetLayer() in SILK]:
        board.Delete(d)
    for fp in board.GetFootprints():
        for g in [g for g in fp.GraphicalItems() if g.GetLayer() in SILK]:
            fp.Delete(g)
        for t in (fp.Reference(), fp.Value()):
            if t.GetLayer() in SILK:
                t.SetVisible(False)
    path = HW / "kicad" / NAME / f"{NAME}-render.kicad_pcb"   # beside the real board: 3D model paths use KIPRJMOD
    pcbnew.SaveBoard(str(path), board)
    # the stackup isn't reachable from Python, so write one into the copy's (setup) block: clear mask, natural FR4
    text = path.read_text(encoding="utf-8")
    if "(stackup" not in text:
        text = text.replace("\t(setup\n", "\t(setup\n" + STACKUP, 1)
        path.write_text(text, encoding="utf-8")
    return path


def render(path):
    views = (("mains top render.png", ["--side", "top"]),
             ("mains bottom render.png", ["--side", "bottom"]),
             ("mains-iso.png", ["--side", "top", "--rotate", "-50,0,-30"]))
    for out, args in views:
        subprocess.run([CLI, "pcb", "render", *args, "--use-board-stackup-colors", "--width", "1568",
                        "--height", "1176", "-o", str(RENDERS / out), str(path)], check=True, stdout=subprocess.DEVNULL)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    board = pcbnew.LoadBoard(str(PCB))
    if any(t.GetLayer() == pcbnew.F_Cu for t in board.GetTracks()):
        raise SystemExit("mill.py: the mains board has F.Cu copper (it is a fabbed 2-layer board now); nothing written")
    origin = board_origin(board)
    plot_gerbers(board)
    write_drill(board, origin)
    holes = drill_list(board)
    print("CamCraft DXF:", write_cam(board), "copper islands")
    print("drills:", ", ".join(f"{d} x{len(r)}" for d, r in sorted(holes.items(), key=lambda x: str(x[0]))))
    copy = render_copy()
    try:
        render(copy)
    finally:
        for ext in (".kicad_pcb", ".kicad_pro", ".kicad_prl"):
            copy.with_suffix(ext).unlink(missing_ok=True)
    print(f"mill files -> {OUT}; renders -> {RENDERS}")


if __name__ == "__main__":
    main()
