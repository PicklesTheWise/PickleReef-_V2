"""Put the current board STEPs into the SolidCraft case mock-up.

    python hardware/gen/case_update.py [control] [mains]      (no argument: both)

Run after the boards' STEPs in hardware/out/ are re-exported (kicad-cli pcb export step
--subst-models --force). For each board it deletes the component in
hardware/case/picklereef-1u-mockup.sc that links to its STEP (or an older "Control PCB ..." /
"Mains PCB ..." link), inserts the STEP again as a linked component at the board's place in the
case, saves the design and prints the board's bounding box against the one expected. Close the
design in the SolidCraft app first (or reload it afterwards).

Placements (matrix: KiCad's STEP origin to the case; both boards sit on the 3 mm floor):
- control: front box, not rotated; kx=0 edge at the divider side, ky=0 edge (the panel
  connectors) at the front. x 20..230, y -136..-30.
- mains: rear box, rotated -90 deg about Z, so its ky=0 edge (J1/J7) faces the divider wall and
  its kx=0 edge faces the front. x -161..-7, y -127..-27: front edge just behind the
  front pillars, leaving 45 mm behind the terminals for the powerCON leads. J1 sits at
  y -47.9..-27.5, 11 mm forward of the control board's J17, so the ribbon takes a slight dog-leg
  over the wall.
"""
import json
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
CLI = r"C:/Program Files/SolidCraft/solidcraft-cli.exe"
CASE = ROOT / "hardware" / "case" / "picklereef-1u-mockup.sc"
BOARDS = {
    "control": dict(name="Control PCB", body="picklereef-control_PCB",
                    matrix=[[1, 0, 0, 0], [0, 1, 0, -10], [0, 0, 1, 3]],
                    bbox=([20, -136, 3], [230, -30, 4.5])),
    "mains": dict(name="Mains PCB", body="picklereef-mains_PCB",
                  matrix=[[0, 1, 0, 13], [-1, 0, 0, -7], [0, 0, 1, 3]],
                  bbox=([-161, -127, 3], [-7, -27, 4.5])),
}


def run(script, save=False):
    with tempfile.TemporaryDirectory() as tmp:
        sf, out = pathlib.Path(tmp, "s.json"), pathlib.Path(tmp, "r.json")
        sf.write_text(json.dumps(script))
        cmd = [CLI, "run", str(sf), "--in", str(CASE), "--json-out", str(out), "--results", "--quiet"]
        if save:
            cmd += ["--save", str(CASE)]
        subprocess.run(cmd, check=True, capture_output=True)
        return json.loads(out.read_text())


which = sys.argv[1:] or list(BOARDS)
links = run([{"command": "component.links", "params": {}}])[0]["links"]
script = [{"command": "component.activate", "params": {"component": "root"}}]
for key in which:
    b = BOARDS[key]
    step = ROOT / "hardware" / "out" / f"picklereef-{key}.step"
    old = [l["component"] for l in links
           if pathlib.Path(l["file"]).resolve() == step.resolve() or l["name"].startswith(b["name"])]
    print(f"{key}: replacing {len(old)} old link(s)")
    script += [{"command": "component.delete", "params": {"component": c}} for c in old]
    script += [{"command": "file.insert_step",
                "params": {"path": str(step), "name": b["name"], "matrix": b["matrix"], "link": True}}]
script += [{"command": "inspect.measure", "params": {"bodies": [BOARDS[k]["body"] for k in which]}}]
res = run(script, save=True)

bodies = {x["name"]: x["bbox"] for x in res[-1]["bodies"]}
for key in which:
    b = BOARDS[key]
    bb = bodies[b["body"]]
    ok = all(abs(bb[e][i] - b["bbox"][n][i]) < 0.1 for n, e in enumerate(("min", "max")) for i in range(3))
    print(f"{key}: bbox min {bb['min']} max {bb['max']}  {'OK' if ok else 'NOT WHERE EXPECTED'}")
for l in run([{"command": "component.links", "params": {}}])[0]["links"]:
    if not l["found"]:
        print("note: link", repr(l["name"]), "is missing its file:", l["file"])
