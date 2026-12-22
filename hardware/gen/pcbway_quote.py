"""Get a PCBWay quote link for a board, using the PCBWay KiCad plug-in without opening KiCad.

    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/pcbway_quote.py [picklereef-control] [--no-upload]

Needs the "PCBWay Plug-in for KiCad" installed through KiCad's Plugin and Content Manager. The plug-in
reads the board open in the editor, so this hands it the board file instead, writes its Gerbers,
IPC netlist, BOM and positions to hardware/out/pcbway/<board>/, zips them, uploads the zip to
PCBWay and prints the reply, which holds the online-order link (outsideid=...). The upload goes to
pcbway.com (--no-upload stops after the zip); nothing is ordered until you confirm on their site.
"""
import json
import os
import pathlib
import shutil
import sys

import pcbnew
import requests

ROOT = pathlib.Path(__file__).resolve().parents[2]
PLUGINS = pathlib.Path(os.environ.get("KICAD10_3RD_PARTY", pathlib.Path.home() / "Documents/KiCad/10.0/3rdparty"),
                       "plugins")
PLUGIN = PLUGINS / "com_github_pcbway_PCBWay-Plug-in-for-Kicad"

args = [a for a in sys.argv[1:] if not a.startswith("--")]
name = args[0] if args else "picklereef-control"
out = ROOT / "hardware" / "out" / "pcbway" / name
files = out / "files"
shutil.rmtree(out, ignore_errors=True)
files.mkdir(parents=True)

board = pcbnew.LoadBoard(str(ROOT / "hardware" / "kicad" / name / f"{name}.kicad_pcb"))
pcbnew.GetBoard = lambda: board           # the plug-in asks the editor for its board; give it ours
sys.path.insert(0, str(PLUGINS))
from importlib import import_module
process = import_module(PLUGIN.name + ".process")

p = process.PCBWayProcess()
p.get_gerber_file(str(files))
p.get_netlist_file(str(files))
p.get_components_file(str(files))
params = p.get_gerber_parameter()
(out / "params.json").write_text(json.dumps(params, indent=1))

zipped = shutil.make_archive(str(out / name), "zip", files)
if "--no-upload" in sys.argv:
    raise SystemExit(f"wrote {zipped}")
with open(zipped, "rb") as fh:
    rsp = requests.post("https://www.pcbway.com/Common/KiCadUpFile/", files={"upload[file]": fh},
                        data=params, timeout=120)
print(rsp.status_code)
print(rsp.text[:1000])
