# PickleReef V2 mains board: AliExpress shopping list

Parts for the mains board (`kicad/picklereef-mains`, made by JLC/PCBWay) and the case-side mains parts from `mains-board.md`. "Buy" includes spares; "Search" is the text to paste into AliExpress.

**Mains-critical parts:** relays, SSRs, fuse holders, the X2 capacitor, MOVs and the powerCON connectors carry or switch 240 V. Clones of the branded ones (Finder, Omron, Schurter, Neutrik) are common on AliExpress and are not tested to the ratings on the label. The safer split is generic parts from AliExpress and the branded mains parts from a proper distributor (RS, Farnell, Mouser, TME, Reichelt). Both sources are listed.

## Board parts

| Ref | Need | Buy | Part | Search | Notes |
|---|---|---|---|---|---|
| U5 | 1 | 5 | ULN2803A, DIP-18 | `ULN2803APG DIP-18` | Cheap and fine from AliExpress. |
| U5 | 1 | 5 | DIP-18 IC socket, 7.62 mm (0.3") | `DIP 18 pin IC socket` | Turned-pin or stamped both fit 1.0 mm holes. |
| K1, K2 | 2 | 2 | Relay, 12 V coil, SPDT 10 A 250 VAC, Finder 40.31.7.012.0000 | `Finder 40.31 12V` | **Distributor.** Footprint is the Finder 40.31 pinout; generic "10A relays" (Songle etc.) have a different pinout and won't fit. |
| U1–U3 | 3 | 3 | Omron G3MB-202P, DC12 V input, 2 A 240 VAC SSR | `G3MB-202P DC12V` | **Distributor preferred.** Order the DC**12** coil version: the DC5 one is common on AliExpress and won't fit this board's 12 V drive. |
| F1–F5 | 5 | 5 | 5×20 mm PCB fuse holder, Schurter OGN 0031.8201 | `5x20 PCB fuse holder with cover` | Footprint is the Schurter 0031.8201 pitch (22.5 mm pins + locating pegs). Generic clips have different pitches: check the pin spacing matches before buying generic. |
| F1–F5 | 5 | 5 | Snap-on cover for the above | (with the holders) | Fit them: it's mains. |
| F1 | 1 | 5 | Fuse 5×20 **T10A**, ceramic | `5x20 ceramic fuse T10A 250V` | Mains input: ceramic (high breaking capacity), slow-blow. |
| F2, F3 | 2 | 10 | Fuse 5×20 T1A | `5x20 fuse T1A 250V` | Heaters. Slow-blow (T). |
| F4 | 1 | 5 | Fuse 5×20 T2A | `5x20 fuse T2A 250V` | Skimmer. |
| F5 | 1 | 5 | Fuse 5×20 T5A | `5x20 fuse T5A 250V` | GP outlet. |
| RV1–RV4 | 4 | 10 | MOV S10K275 (10 mm disc, 7.5 mm pitch) | `10D431 varistor` or `S10K275` | 10D431 is the same part under its generic name. |
| C1 | 1 | 5 | X2 capacitor 100 nF 275 VAC, 10 mm pitch, 13 × 5 mm body | `X2 capacitor 104 275VAC 10mm pitch` | Check the 10 mm pitch: 15 mm ones are more common. |
| J2–J6 | 5 | 5 | 2-pin PCB terminal block, 7.5 mm pitch, 300 V 15 A (MetzConnect Type175 RT02702HBLC) | `7.5mm pitch terminal block 2 pin 300V` | Pitch must be 7.5 mm. KF7.5 or DG/KF8500-style blocks fit. Check the rating is 300 V / 15 A or better. |
| J7 | 1 | 5 | 2-pin PCB terminal block, 5.08 mm pitch | `KF128 5.08mm 2 pin` | 12 V in. |
| J1 | 1 | 2 | 2×5 IDC box header, 2.54 mm, vertical | `2x5 IDC box header 2.54` | Another for the control board's J17 if it isn't in its JLC order. |
| H1–H4 | 4 | 10 | Nylon M3 standoffs + screws | `nylon M3 standoff kit` | Board-to-case mounting. |
| D1–D5 | 5 | 10 | 3 mm LED, red | `3mm red LED` | Channel indicators (lit when commanded). |
| D6 | 1 | 10 | 3 mm LED, green | `3mm green LED` | 12 V present. |
| R1–R6 | 6 | 20 | 4k7 resistor, 1/4 W **mini** (DIN0204, 3.6 mm body, 7.62 mm pitch) | `1/4W 4.7K resistor 0204` or `metal film 4K7 1/8W` | The small-body type: full-size 1/4 W (6.3 mm body) won't sit flat at this pitch. |

## Wiring between the boards

| Need | Part | Search | Notes |
|---|---|---|---|
| 1 | 10-way 1.27 mm grey ribbon cable, about 0.5 m | `10 pin flat ribbon cable 1.27mm` | |
| 2 | 2×5 IDC sockets (crimp on the ribbon) | `2x5 IDC female socket 2.54` | One per end. Buy a 10-pack. |
| ~0.5 m | Red/black 0.5–0.75 mm² wire | | 12 V pair, control J18 to mains J7. |

## Case-side mains parts

| Need | Part | Search | Notes |
|---|---|---|---|
| 1 | Neutrik powerCON NAC3MPA-1 (blue, power in) | — | **Distributor only.** AliExpress "powercon" chassis parts are clones; for a 240 V inlet, buy genuine. |
| 4 | Neutrik powerCON NAC3MPB-1 (grey, power out) | — | **Distributor only.** Keep blue for in and grey for out (see `mains-board.md`). |
| 1 + 4 | Matching cable connectors NAC3FCA (blue) / NAC3FCB (grey) | — | For the leads, if you don't already have them. |
| 1 | 5-way earth block, WAGO 221-615 | `WAGO 221-615` | AliExpress WAGO-style clones exist; genuine WAGO is cheap from distributors. |
| ~2 m | 1.5 mm² mains wire (brown, blue, green/yellow) | | Board terminals to the powerCONs and the earth block. |
| 1 pack | Ferrules for 1.5 mm², + crimp tool | `ferrule kit 1.5mm` | For the screw terminals. |

## The board itself

Not AliExpress: upload `out/jlc/mains/picklereef-mains-gerbers.zip` to JLCPCB or PCBWay.

| Setting | Value |
|---|---|
| Layers | 2 |
| Size | 100 × 154 mm |
| Thickness | 1.6 mm |
| **Outer copper weight** | **2 oz** |
| Surface finish | HASL or lead-free HASL |
| Solder mask / silkscreen | any colour (both sides have silkscreen) |
| Assembly | none (through-hole, hand soldered) |
