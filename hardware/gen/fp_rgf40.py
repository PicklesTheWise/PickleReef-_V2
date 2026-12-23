"""Write the MCF8316D footprint: TI RGF0040E (VQFN-40, 5 x 7 mm body, 0.5 mm pitch, 3.7 x 5.7 mm exposed pad).

Land pattern from TI drawing 4224999/B (SLLSFX9A, "EXAMPLE BOARD LAYOUT"): pads 0.25 x 0.6, pad-centre spans 4.8 (x)
and 6.8 (y), thermal pad 3.7 x 5.7. Pins 1-12 run down the left side, 13-20 left to right along the bottom, 21-32 up
the right side and 33-40 right to left along the top. The thermal pad (41) carries a 3 x 5 grid of 0.2 mm vias into the
ground planes (the chip's heat goes out this way: 8 A FETs), with the paste split into windows between them.

KiCad ships no 5 x 7 mm VQFN-40; the 3D model is the stock WQFN-38 5 x 7 mm, 0.5 mm pitch (same body and pitch).

Run once; the footprint file is kept in hardware/kicad/lib/picklereef.pretty.
"""
from pathlib import Path

NAME = "TI_VQFN-40-1EP_5x7mm_P0.5mm_EP3.7x5.7mm_ThermalVias"
OUT = Path(__file__).resolve().parents[1] / "kicad" / "lib" / "picklereef.pretty" / f"{NAME}.kicad_mod"
MODEL = "${KICAD10_3DMODEL_DIR}/Package_DFN_QFN.3dshapes/WQFN-38-1EP_5x7mm_P0.5mm_EP3.15x5.15mm.step"

PX, PY = 2.4, 3.4          # pad-centre offsets (half the 4.8 / 6.8 spans)
PL, PW = 0.6, 0.25         # pad length (outward) and width
EPW, EPH = 3.7, 5.7        # exposed pad
BW, BH = 5.0, 7.0          # body


def f(v):
    return f"{v:.4f}".rstrip("0").rstrip(".")


def pads():
    out = []
    for k in range(1, 13):    # left, top to bottom
        out.append((k, -PX, -2.75 + (k - 1) * 0.5, PL, PW))
    for k in range(13, 21):   # bottom, left to right
        out.append((k, -1.75 + (k - 13) * 0.5, PY, PW, PL))
    for k in range(21, 33):   # right, bottom to top
        out.append((k, PX, 2.75 - (k - 21) * 0.5, PL, PW))
    for k in range(33, 41):   # top, right to left
        out.append((k, 1.75 - (k - 33) * 0.5, -PY, PW, PL))
    return out


def main():
    L = [f'(footprint "{NAME}"', '\t(version 20240108)', '\t(generator "picklereef_gen")', '\t(layer "F.Cu")',
         '\t(descr "TI RGF0040E VQFN-40 5x7mm P0.5mm, EP 3.7x5.7mm with 15 thermal vias (MCF8316D, SLLSFX9A)")',
         '\t(tags "VQFN RGF0040E MCF8316D")',
         f'\t(property "Reference" "REF**" (at 0 {f(-BH / 2 - 1.2)} 0) (layer "F.SilkS") '
         '(effects (font (size 1 1) (thickness 0.15))))',
         f'\t(property "Value" "{NAME}" (at 0 {f(BH / 2 + 1.2)} 0) (layer "F.Fab") '
         '(effects (font (size 1 1) (thickness 0.15))))',
         '\t(attr smd)']
    hx, hy = BW / 2, BH / 2
    # silk: corner ticks clear of the pads, plus a pin-1 mark
    s = 0.11
    for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
        x, y = sx * (hx + s), sy * (hy + s)
        L.append(f'\t(fp_line (start {f(x)} {f(y)}) (end {f(x - sx * 0.35)} {f(y)}) (stroke (width 0.12) (type solid)) '
                 '(layer "F.SilkS"))')
        if not (sx == -1 and sy == -1):
            L.append(f'\t(fp_line (start {f(x)} {f(y)}) (end {f(x)} {f(y - sy * 0.35)}) '
                     '(stroke (width 0.12) (type solid)) (layer "F.SilkS"))')
    L.append(f'\t(fp_circle (center {f(-hx - 0.55)} {f(-2.75)}) (end {f(-hx - 0.45)} {f(-2.75)}) '
             '(stroke (width 0.2) (type solid)) (fill yes) (layer "F.SilkS"))')
    # fab outline with chamfered pin-1 corner, courtyard round the pads
    L.append(f'\t(fp_poly (pts (xy {f(-hx + 1)} {f(-hy)}) (xy {f(hx)} {f(-hy)}) (xy {f(hx)} {f(hy)}) '
             f'(xy {f(-hx)} {f(hy)}) (xy {f(-hx)} {f(-hy + 1)})) (stroke (width 0.1) (type solid)) (fill no) '
             '(layer "F.Fab"))')
    cx, cy = PX + PL / 2 + 0.25, PY + PL / 2 + 0.25
    L.append(f'\t(fp_rect (start {f(-cx)} {f(-cy)}) (end {f(cx)} {f(cy)}) (stroke (width 0.05) (type solid)) '
             '(fill no) (layer "F.CrtYd"))')
    L.append('\t(fp_text user "${REFERENCE}" (at 0 0 90) (layer "F.Fab") (effects (font (size 0.8 0.8) (thickness 0.12))))')
    for k, x, y, w, h in pads():
        L.append(f'\t(pad "{k}" smd roundrect (at {f(x)} {f(y)}) (size {f(w)} {f(h)}) '
                 '(layers "F.Cu" "F.Mask" "F.Paste") (roundrect_rratio 0.25))')
    # thermal pad: copper + mask on top, copper on the bottom, 3 x 5 vias, paste in 2 x 4 windows between the vias
    L.append(f'\t(pad "41" smd rect (at 0 0) (size {f(EPW)} {f(EPH)}) (property pad_prop_heatsink) '
             '(layers "F.Cu" "F.Mask") (zone_connect 2))')
    L.append(f'\t(pad "41" smd rect (at 0 0) (size {f(EPW)} {f(EPH)}) (property pad_prop_heatsink) '
             '(layers "B.Cu") (zone_connect 2))')
    for vx in (-1.2, 0.0, 1.2):
        for vy in (-2.2, -1.1, 0.0, 1.1, 2.2):
            L.append(f'\t(pad "41" thru_hole circle (at {f(vx)} {f(vy)}) (size 0.5 0.5) (drill 0.2) '
                     '(property pad_prop_heatsink) (layers "*.Cu") (remove_unused_layers no))')
    for px in (-0.6, 0.6):
        for py in (-1.65, -0.55, 0.55, 1.65):
            L.append(f'\t(pad "" smd roundrect (at {f(px)} {f(py)}) (size 0.75 0.6) (layers "F.Paste") '
                     '(roundrect_rratio 0.25))')
    L.append(f'\t(model "{MODEL}" (offset (xyz 0 0 0)) (scale (xyz 1 1 1)) (rotate (xyz 0 0 0)))')
    L.append(")")
    OUT.write_text("\n".join(L) + "\n", encoding="utf-8")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
