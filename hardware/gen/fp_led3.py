"""3 mm right-angle bicolour LED (3 leads, 2.54 mm pitch, common cathode in the middle) for the mains board's
front-panel indicators: KiCad's LED_D3.0mm_Horizontal_O3.81mm_Z2.0mm with a third lead. The body outline moves to the
middle lead (x = 2.54), so the dome sits over pin 2. Pads: 1 = red anode, 2 = common cathode, 3 = green anode
(e.g. Kingbright L-93WEGW, legs bent 90 deg at 3.81 mm; check the part's own pinout before ordering).

3D model: lib/3d/LED_D3.0mm-3_Horizontal_O3.81mm_Z2.0mm_Bicolour.step, built in SolidCraft
(hardware/case/models/led-3mm-bicolour-ra.sc), origin on pad 1: milky diffused lens, three leads, the outer two
jogging in under the body. Run once with any Python; the footprint file is kept in hardware/kicad/lib/picklereef.pretty."""
import re
from pathlib import Path

NAME = "LED_D3.0mm-3_Horizontal_O3.81mm_Z2.0mm"
SRC = Path("C:/Program Files/KiCad/10.0/share/kicad/footprints/LED_THT.pretty/LED_D3.0mm_Horizontal_O3.81mm_Z2.0mm.kicad_mod")
OUT = Path(__file__).resolve().parents[1] / "kicad" / "lib" / "picklereef.pretty" / f"{NAME}.kicad_mod"

s = SRC.read_text()
head, pads = s.split('\t(pad "1"', 1)
# graphics (silk, fab, courtyard, text): shift right by half a pitch so the body centres on the middle lead
head = re.sub(r"\((start|end|mid|at) (-?[\d.]+) (-?[\d.]+)",
              lambda m: f"({m.group(1)} {float(m.group(2)) + 1.27:g} {m.group(3)}", head)
head = head.replace('(footprint "LED_D3.0mm_Horizontal_O3.81mm_Z2.0mm"', f'(footprint "{NAME}"')
head = head.replace('"LED_D3.0mm_Horizontal_O3.81mm_Z2.0mm"', f'"{NAME}"')
head = head.replace("2 pins", "3 pins (bicolour, common cathode in the middle)")
pad = lambda n, x, shape: (f'\t(pad "{n}" thru_hole {shape}\n\t\t(at {x} 0)\n\t\t(size 1.8 1.8)\n\t\t(drill 0.9)\n'
                           f'\t\t(layers "*.Cu" "*.Mask")\n\t\t(remove_unused_layers no)\n\t)\n')
model = ('\t(embedded_fonts no)\n'
         '\t(model "${KIPRJMOD}/../lib/3d/LED_D3.0mm-3_Horizontal_O3.81mm_Z2.0mm_Bicolour.step"\n'
         '\t\t(offset\n\t\t\t(xyz 0 0 0)\n\t\t)\n\t\t(scale\n\t\t\t(xyz 1 1 1)\n\t\t)\n'
         '\t\t(rotate\n\t\t\t(xyz 0 0 0)\n\t\t)\n\t)\n)\n')
OUT.write_text(head + pad(1, 0, "rect") + pad(2, 2.54, "circle") + pad(3, 5.08, "circle") + model)
print("wrote", OUT)
