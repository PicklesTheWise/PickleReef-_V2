"""JLCPCB fabrication (+ assembly) outputs for a routed board.

    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/fab.py [picklereef-control | picklereef-mains]

The control board (default) writes to hardware/out/jlc/ as below. The mains board (2 layers, through-hole only, hand
soldered) writes only Gerbers + drill to hardware/out/jlc/mains/ (picklereef-mains-gerbers.zip). Order it with 2 oz
copper; its bottom silk carries the 240 V warnings.

Writes to hardware/out/jlc/: Gerbers + Excellon drill (zipped as picklereef-control-gerbers.zip) and the pick-and-place
file picklereef-control-cpl.csv (Designator, Mid X, Mid Y, Layer, Rotation; SMD parts only). The BOM CSV comes from
bom.py. Check JLC's placement preview after upload: their part orientations sometimes differ from KiCad's, mostly on
diodes, electrolytics and ICs, and the preview is where to fix rotations.
"""
import csv
import pathlib
import shutil
import subprocess
import sys
import zipfile

import pcbnew

CLI = r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"
HW = pathlib.Path(__file__).resolve().parents[1]
NAME = sys.argv[1] if len(sys.argv) > 1 else "picklereef-control"
PCB = HW / "kicad" / NAME / f"{NAME}.kicad_pcb"
OUT = HW / "out" / "jlc" / ("mains" if NAME == "picklereef-mains" else "")
LAYERS = {"picklereef-control": "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,F.Mask,B.Mask,Edge.Cuts",  # no bottom silk (user)
          "picklereef-mains": "F.Cu,B.Cu,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts"}[NAME]


def run(*args):
    subprocess.run([CLI, *args], check=True, stdout=subprocess.DEVNULL)


def set_origin():
    """Drill/aux origin at the board's bottom-left corner, so Gerber, drill and CPL coordinates are all positive."""
    board = pcbnew.LoadBoard(str(PCB))
    bb = board.GetBoardEdgesBoundingBox()
    board.GetDesignSettings().SetAuxOrigin(pcbnew.VECTOR2I(bb.GetLeft(), bb.GetBottom()))
    board.Save(str(PCB))
    PCB.write_bytes(PCB.read_bytes().replace(b"\r\n", b"\n"))  # pcbnew's Save writes CRLF on Windows; keep LF


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    set_origin()
    g = OUT / "gerbers"
    shutil.rmtree(g, ignore_errors=True)
    g.mkdir()
    run("pcb", "export", "gerbers", "--layers", LAYERS, "--subtract-soldermask", "--no-x2", "--use-drill-file-origin",
        "-o", str(g) + "/", str(PCB))
    run("pcb", "export", "drill", "--format", "excellon", "--excellon-separate-th", "--drill-origin", "plot",
        "--excellon-units", "mm", "-o", str(g) + "/", str(PCB))
    z = OUT / f"{NAME}-gerbers.zip"
    with zipfile.ZipFile(z, "w", zipfile.ZIP_DEFLATED) as zf:
        for f in sorted(g.iterdir()):
            zf.write(f, f.name)
    if NAME != "picklereef-control":  # through-hole only, hand soldered: no CPL
        print(f"gerbers: {len(list(g.iterdir()))} files -> {z}")
        return

    raw = OUT / "pos-raw.csv"
    run("pcb", "export", "pos", "--format", "csv", "--units", "mm", "--side", "both", "--smd-only",
        "--use-drill-file-origin", "-o", str(raw), str(PCB))
    with open(raw, newline="", encoding="utf-8") as f, \
            open(OUT / "picklereef-control-cpl.csv", "w", newline="", encoding="utf-8") as o:
        w = csv.writer(o)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        n = 0
        for r in csv.DictReader(f):
            w.writerow([r["Ref"], f'{float(r["PosX"]):.3f}mm', f'{float(r["PosY"]):.3f}mm',
                        "Top" if r["Side"] == "top" else "Bottom", f'{float(r["Rot"]):.0f}'])
            n += 1
    raw.unlink()
    print(f"gerbers: {len(list(g.iterdir()))} files -> {z.name}; cpl: {n} SMD parts")


if __name__ == "__main__":
    main()
