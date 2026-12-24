# PickleReef V2 mains board: AliExpress shopping list

Parts for the mains board (`kicad/picklereef-mains`, made by JLC/PCBWay) and the case-side mains parts from `mains-board.md`. "Buy" includes spares; "Search" is the text to paste into AliExpress.

**Mains-critical parts:** relays, SSRs, fuse holders, the X2 capacitor, MOVs, the fuse-sense optos and their resistors, and the powerCON connectors carry or switch 240 V. Clones of the branded ones (Finder, Omron, Schurter, Neutrik) are common on AliExpress and are not tested to the ratings on the label. The safer split is generic parts from AliExpress and the branded mains parts from a proper distributor (RS, Farnell, Mouser, TME, Reichelt). Both sources are listed.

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
| RV1, RV4 | 2 | 10 | MOV S10K275 (10 mm disc, 7.5 mm pitch) | `10D431 varistor` or `S10K275` | 10D431 is the same part under its generic name. RV1 is the input MOV, RV4 sits across the skimmer SSR. The heater SSRs have none: their lane holds the fuse-sense optos. |
| R7 | 1 | 5 | 1 MΩ high-voltage resistor, Vishay VR25 (1.6 kV, 0.25 W) | — | **Distributor.** X2 bleed. A plain 1/4 W resistor is only rated about 250 V. |
| C1 | 1 | 5 | X2 capacitor 100 nF 275 VAC, 10 mm pitch, 13 × 5 mm body | `X2 capacitor 104 275VAC 10mm pitch` | Check the 10 mm pitch: 15 mm ones are more common. |
| J2–J6 | 5 | 5 | 3-pin PCB terminal block, 7.5 mm pitch, 300 V 15 A (MetzConnect Type175 RT02703HBLC) | `7.5mm pitch terminal block 3 pin 300V` | PE, L, N. Pitch must be 7.5 mm. KF7.5 or DG/KF8500-style blocks fit. Check the rating is 300 V / 15 A or better. |
| J1 | 1 | 2 | Molex Micro-Fit 3.0 header, 2×4, vertical, 43045-0812 | `Molex Micro-Fit 43045-0812` | Mains link from control board J17: 12 V, GND and the five commands. |
| J8 | 1 | 5 | 6.3 mm (250 series) vertical PCB quick-connect tab, TE 63849-1 | `6.3mm PCB faston tab vertical` | Front panel bond lead. |
| H1–H4 | 4 | 10 | Nylon M3 standoffs + screws | `nylon M3 standoff kit` | Board-to-case mounting. |
| D1–D6 | 6 | 20 | 3 mm bicolour LED, red/green, **common cathode**, 3 leads, diffused | `3mm bicolor LED red green common cathode 3 pin` | Front-panel indicators, left to right from the front: MAINS (D1), 12V (D2), HT1, HT2, SKM, ACC (the GP outlet, D6). Channel LEDs: green = on, red = its fuse has blown. MAINS: green = mains present, red = no mains (F1 blown or an outage). 12V is green only (its red is unused): one part for all six. **Check the pinout:** the board wants the cathode on the middle lead, red on pad 1 (the square pad) and green on pad 3. Some parts put the cathode on an outer lead, and some are common anode: neither fits. The leads are bent 90° so the LED lies flat, 3.8 mm out from the pads and 2 mm up, pointing at the front panel. |
| Q1 | 1 | 10 | 2N3904 NPN transistor, TO-92 | `2N3904 TO-92` | Lights the MAINS LED red when there's no mains. Pin order E-B-C (flat face towards you, left to right): a BC547 is C-B-E and fits only turned round, so stick to the 2N3904. |
| R19 | 1 | 20 | 10k resistor, 1/4 W mini (DIN0204) | `1/4W 10K resistor 0204` | Q1's base. |
| R1–R6, R18 | 7 | 20 | 4k7 resistor, 1/4 W **mini** (DIN0204, 3.6 mm body, 7.62 mm pitch) | `1/4W 4.7K resistor 0204` or `metal film 4K7 1/8W` | LED feed from +12 V, about 2 mA. The small-body type: full-size 1/4 W (6.3 mm body) won't sit flat at this pitch. |
| U6 | 1 | 3 | Dual AC-input optocoupler, LiteOn LTV-824 **M** (wide lead, 10.16 mm row spacing), DIP-8 | `LTV-824M` | **Distributor preferred.** Mains present: both inputs in series across L (after F1) and N. One output drives the MAINS LED, the other pulls MAINS_OK (link pin 8) low for the controller. |
| U7–U10 | 4 | 10 | AC-input optocoupler, LiteOn LTV-814 **M** (wide lead, 10.16 mm row spacing), DIP-4 | `LTV-814M` | **Distributor preferred** (it is the mains-to-SELV barrier). One across each of the F5, F4, F2 and F3 fuses. The plain LTV-814 (7.62 mm rows) won't fit, and the wide form is what gives the creepage across the slot. |
| R8–R17 | 10 | 20 | 47 kΩ high-voltage resistor, Vishay VR37 (3.5 kV, 0.5 W), 12.7 mm pitch | — | **Distributor.** Two in series with each opto, one in each leg. The fuse-sense pairs only carry current when their fuse is open. R8 and R9 (mains present) carry it all the time mains is on: about 2.4 mA and 0.27 W each, about half their rating. A standard 1/2 W resistor isn't rated for mains across it. |

## Wiring between the boards

| Need | Part | Search | Notes |
|---|---|---|---|
| 2 | Molex Micro-Fit 3.0 receptacle housing, 2×4 (43025-0800) | `Molex 43025-0800` | One per end. |
| 16 | Micro-Fit female crimp terminals, 20–24 AWG (43030-0007) | `Molex 43030 crimp` | Plus spares. |
| ~0.5 m | 8 cores, 0.25–0.5 mm² | | J17 to mains J1, crimped straight through (pin n to pin n). |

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
