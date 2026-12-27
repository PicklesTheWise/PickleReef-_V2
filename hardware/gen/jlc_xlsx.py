"""Excel copies of the JLC BOM and CPL, for JLC's upload page (it takes .csv, .xls or .xlsx; .xlsx is the safest).

    python hardware/gen/jlc_xlsx.py

Run with the system Python (needs openpyxl; KiCad's Python doesn't have it), after fab.py and bom.py. Reads
hardware/out/jlc/picklereef-control-{bom,cpl}.csv and writes the same rows to .xlsx beside them, every cell as text.
"""
import csv
import pathlib

from openpyxl import Workbook

OUT = pathlib.Path(__file__).resolve().parents[1] / "out" / "jlc"

for name in ("picklereef-control-bom", "picklereef-control-cpl"):
    with open(OUT / f"{name}.csv", newline="", encoding="utf-8") as f:
        rows = list(csv.reader(f))
    wb = Workbook()
    ws = wb.active
    ws.title = "BOM" if name.endswith("bom") else "CPL"
    for r in rows:
        ws.append(r)
    for col in ws.columns:
        ws.column_dimensions[col[0].column_letter].width = min(60, max(len(str(c.value or "")) for c in col) + 2)
    wb.save(OUT / f"{name}.xlsx")
    print(f"{name}.xlsx: {len(rows) - 1} rows")
