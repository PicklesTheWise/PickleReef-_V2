# PickleReef V2 mains board

This is a separate 240 V switching board, controlled from the control board over a 10-way ribbon (J_MAINS, pinout in `../docs/io-budget.md`).

It carries no MCU. Its SELV strip holds the ULN2803A that drives the relay coils and SSR inputs, so the ribbon carries only 3.3 V logic. Everything on the control board stays SELV.

## Channels
| Channel | Switch | Load | Fuse | Output |
|---|---|---|---|---|
| Heater master | Relay, 12 V coil, 10 A (Finder 40.31.7.012.0000) | Feeds L to both heater SSRs | (behind T10A in) | – |
| Heater 1 | G3MB-202P DC12 (zero-cross, 2 A) | 150 W, 0.63 A | T1A | 3-pin PE/L/N |
| Heater 2 | G3MB-202P DC12 | 150 W, 0.63 A | T1A | 3-pin PE/L/N |
| Skimmer | G3MB-202P DC12 | **MEASURE**, < 2 A | T2A | 3-pin PE/L/N |
| General purpose | Relay, 12 V coil, 10 A / 250 VAC (Finder 40.31.7.012.0000). **Decided.** | up to 5 A (fuse-limited) | T5A | 3-pin PE/L/N |

There is no mains-sense circuit: the UPS sits on the same mains distribution and reports power loss itself.

Why there is still a master relay: SSRs usually fail **shorted**. The mechanical master relay ahead of the heater SSRs is what lets the firmware cut a runaway heater. The firmware opens it whenever probe readings disagree, exceed limits, or a probe drops out (see `Pickle_Heat/RELAY_LOGIC.md`).

## Parts
| Qty | Part | Notes |
|---|---|---|
| 1 | 2×5 shrouded box header, 2.54 mm | J_MAINS (the SELV side) |
| 1 | ULN2803A + DIP-18 socket | Coil and SSR driver. COM to +12 V clamps the relay coils. |
| 3 | G3MB-202P **DC12** | Heater 1, heater 2, skimmer |
| 2 | Relay 12 V coil, 10 A 250 VAC, Finder 40.31 (coil pins at one end, contacts at the other, reinforced insulation; G5LE rejected because its COM pin sits between the coil pins) | Heater master, GP |
| 5 | 5×20 PCB fuse holder Schurter OGN 0031.8201 + snap-on cover (fit the covers, it is mains) | T10A H (ceramic, 1500 A breaking) in; T1A, T1A, T2A, T5A out |
| 4 | MOV S10K275 | One on input L–N, one across each SSR, line to output (or an RC snubber, 47 Ω + 10 nF X2) |
| 1 | X2 capacitor 100 nF 275 VAC, **10 mm pitch**, 13 × 5 mm body | Input L–N |
| 1 | Vishay VR25 1 MΩ high-voltage resistor (1.6 kV, 0.25 W, 10.16 mm pitch) | R7, X2 bleed across C1: inlet pins below 34 V within about 0.3 s of unplugging (EN 60335-1 cl. 22.5), 53 mW |
| 5 | 3-pin terminal block, 7.5 mm pitch, 300 V / 15 A (MetzConnect Type175 RT02703HBLC) | Mains in + 4 outputs, on the rear edge: pin 1 PE, pin 2 L, pin 3 N |
| 1 | Neutrik powerCON NAC3MPA-1 (blue) | Mains in (back wall) |
| 4 | Neutrik powerCON NAC3MPB-1 (grey) | GP, skimmer, heater 1, heater 2 (back wall) |
| 1 | 2-pin screw terminal, 5.08 mm | 12 V in from control board J18 |
| 5 + 1 | 3 mm LED (5 red, 1 green) + 4k7 1/4 W mini resistor (DIN0204) | D1–D5: one per channel, lit when the controller commands it. D6: 12 V present. |
| 1 | 6.3 mm (250 series) vertical PCB quick-connect tab, two solder legs, TE 63849-1 (63824-1 on tape) | J8, the front panel's bond lead (crimped insulated receptacle, see `bom-case.md`) |
| 4 | M3 nylon standoffs | |

Notes on the G3MB-202P:
- It is SIP-4, through-hole, with a built-in zero-cross switch and an input LED.
- Its input-to-output isolation is 2.5 kV rms.
- Leakage when off is about 1 mA. This is fine for heaters and a skimmer, but it can make a very small LED load glow.

## Layout (as generated: 100 × 154 mm, 2 layers, 2 oz copper)
- **Terminals line up with the powerCONs.** All five 3-pin terminals sit on the rear edge at 32 mm pitch (board y = 10, 42, 74, 106, 138 mm), so each one is straight in front of its powerCON on the case's back wall, about 27 mm from its solder tabs (wire entry to tab). Order along the wall, from the low-voltage divider: mains in (J2), GP (J6), skimmer (J5), heater 1 (J3), heater 2 (J4).
- Each channel's fuse runs straight into its terminal's L pin. The switches sit beside the fuses, as before.
- **SELV strip** on the left, x < 28 mm:
  - J1 is the logic ribbon from the controller (see J_MAINS in docs/io-budget.md). Pins 1, 2, 3, 5 and 7 are all GND, tied together on the board, so each signal has a ground return in the ribbon. It sits on the edge next to the case's divider wall, running front to back like the control board's J17, pin 1 at the front and the odd row away from the wall. A plain straight-through ribbon (both sockets crimped on the same face, stripe to pin 1) then arches over the wall with no twist. J1 sits 11 mm forward of J17 (the board was moved forward to free wire room at the rear), so the ribbon crosses the wall notch on a slight diagonal; the 30 mm notch takes it.
  - The ULN's outputs run up to K2 and U3 and down to K1, U1 and U2. Each SSR's input pins and each relay's coil face this strip.
  - J7 is the 12 V screw terminal from control board J18, on the same divider-wall edge with its wire entry facing the wall like J18's. 12 V goes to K2's coil, then down the slot side to every coil and SSR, then under U2 to ULN COM, which gives the relay coils their flyback clamp.
  - Indicator LEDs D1–D6 sit below the ULN, labelled GP, SKM, MST, HT1, HT2 and 12V. Each channel LED is across its coil or SSR input (anode through 4k7 to +12 V, cathode on the ULN output), about 2 mA.
- **Isolation slot:** 1.6 mm wide, routed by the fab at x = 28 mm from y = 4 to y = 150. It runs under the bodies of K1, K2 and the three SSRs, which are the only parts that bridge it.
  - Mains to SELV: ≥ 4 mm clearance and ≥ 8 mm creepage. The exception is right at the slot, where 2.5 mm is allowed because the slot breaks the surface path.
- **Flow, top to bottom:**
  - Mains comes in at J2 (L/N, top of the rear edge) and passes through F1 (T10A).
  - The live bus then runs down beside the slot: K2 (GP relay) COM, then the skimmer SSR's line pin, then K1 (heater master) COM.
  - K1's NO output becomes the heater live, which feeds both heater SSRs.
  - Each relay's unused NC contact is tied to its COM, so the bus can run straight through it.
- **Channels are stacked as one block**, top to bottom: GP (K2), skimmer (U3), heater master (K1), heater 1 (U1), heater 2 (U2).
- **Outputs:** every channel goes straight across, switch → its own fuse → its 3-pin output terminal on the right edge.
  - The fuse sits after the switch. It's the same protection, because a fuse anywhere in the series path protects that load.
- **Input suppression:** K1 has no fuse of its own, so its fuse slot holds the X2 capacitor C1 and the input MOV RV1, across L (tapped off K1's COM, after F1) and N. R7 (1 MΩ, VR25) sits between them across the same nodes and bleeds C1 when the unit is unplugged. One 1.6 kV-rated part is used, not two in series, because the 3.6 mm gap only takes one; if it ever shorted, F1 would blow.
- **Neutral** runs down the edge side of the output terminals on the **top layer only**, 6 mm wide (5.5 mm stubs). A branch from J3's N pin comes in to RV1 and C1.
- **Protective earth (PE) is on the board.** Each terminal's pin 1 takes its powerCON's earth. A 6 mm PE bus runs on the **bottom layer** under the neutral lane (x = 93.6 mm, 3 mm from the pads and from the rear edge), with a 5.5 mm stub to every PE pin; J4's PE, 4.75 mm from the edge, comes in on a short 3.2 mm diagonal. From J2's PE a 6 mm track runs forward to J8, a 6.3 mm quick-connect tab for the front panel's bond lead, halfway between the F1 and F5 holders (board 66, 29.75), turned 90° so its legs run parallel to the terminal column and its flat faces the front panel. That is as far forward as PE gets without crossing the live bus, which is on both layers.
  - Sized for the earth-continuity test (25 A for 1 min, ≤ 0.1 Ω, IEC 60335-1 cl. 27.5): about 13 mΩ from J2 to J4 and roughly a 30 °C rise at 25 A. It also survives far more than a 13 A plug fuse lets through in a fault.
  - The net is `AC_PE`, so the DRC holds it to the mains rules: 3 mm from L and N (basic insulation needs about 2.5 mm at 230 V), 4 mm / 8 mm from SELV, 3 mm from the board edge.
  - The panel lead is crimped onto the tab with an insulated receptacle, not soldered: the earth never relies on solder alone.
  - The rear-right mounting hole moved in to board (76.5, 150), between F3 and J4, so the PE bus can reach J4.
- **Hand-laid copper:** the live bus, the switch-to-fuse hops, the suppression tap, the heater 1 output, the 12 V feed and the ribbon-to-ULN fan are laid as fixed tracks (`bus()` in hardware/gen/boards.py). Every 240 V track is laid on **both layers** along the same path, joined at the through-hole pads at each end.
  - The autorouter keeps a flat 4 mm everywhere and won't use the lanes beside the slot. The DRC checks them at the real rules.
- **Tracks:** AC tracks are 2.5 mm wide on both layers (the rear neutral and PE lanes: 6 mm on one layer each), ≥ 3 mm apart between mains nets, with no copper pour. With 2 oz copper that is four times the copper of a 1 oz single layer: the live bus carries about 15 A for a 10 °C rise (IPC-2221, external), so the 10 A input runs well inside that. SELV tracks are 0.4 mm with 0.3 mm gaps; 3 vias.
- **MOVs** (RV2–RV4) sit directly under their SSRs, across line and output.
- **Finish:** conformal coat or lacquer after testing.
- **Mounting:** on nylon standoffs, separated from the control board. The only links to it are the ribbon cable and the 12 V pair.
- **Mains inlet:** Neutrik powerCON NAC3MPA-1 (blue, power in). **Outlets:** 4 × NAC3MPB-1 (grey, power out). Keep Neutrik's colour keying: a blue chassis part used as a live outlet would accept a standard blue supply cord and make its mains-plug pins live. **Not GX16.**
- **Models:** the SSRs (G3MB-202P) and the Metz terminals (the 3-way is the 2-way stand-in plus one pitch) use stand-in STEP models in `kicad/lib/3d/` (body size and pin positions right, no detail).

## Manufacture
Made by JLC or PCBWay: 2 layers, **2 oz copper** (pick it on the order form), 1.6 mm FR4, solder mask and silkscreen on both sides, HASL or lead-free HASL. Through-hole only, hand soldered, so no assembly order.

- Run `hardware/gen/fab.py picklereef-mains` (KiCad's Python). It writes the Gerbers and drill files to `out/jlc/mains/` and zips them as `picklereef-mains-gerbers.zip` for upload.
- Renders: `out/renders/mains top render.png`, `mains bottom render.png`, `mains-iso.png`.
- **Silkscreen:** each fuse's rating beside its holder (T10A H 250V for F1, T5A / T2A / T1A / T1A 250V for the outputs), L / N / E at every terminal pin, PE at J8, DANGER 240VAC on the mains side and SELV 12V on the logic side, on the top and (mirrored, so it reads from below) on the bottom, where the 240 V copper is.
- **DRC:** `kicad/picklereef-mains/picklereef-mains.kicad_dru` holds the fab limits and the 240 V rules (≥ 3 mm between mains nets, mains to SELV ≥ 4 mm clearance / 8 mm creepage, 2.5 mm across the slot). Clean as generated: 0 violations, 0 unconnected. (The schematic-parity check lists U5's six unused pins; harmless.)
- **Case:** after re-exporting `out/picklereef-mains.step` (or the control board's), run `python hardware/gen/case_update.py [control] [mains]` to swap the STEPs into `case/picklereef-1u-mockup.sc` at their places (J1 11 mm forward of the control board's J17) and check where they landed. Close the design in SolidCraft first.
- **Checks:** `hardware/gen/report.py picklereef-mains bom|holes|tracks|conn J1 J7` (KiCad's Python) prints the parts, drill sizes, copper per net and connector positions.
- **Quote:** `hardware/gen/pcbway_quote.py <board>` (KiCad's Python) builds the PCBWay plug-in's upload bundle in `out/pcbway/` and uploads it for a quote link; `--no-upload` stops before the upload.
- The earlier home-milling route (`gen/mill.py`, `out/mill/`) is superseded and kept for reference only; mill.py refuses to run on the 2-layer board.

## Bring-up (before any mains is connected)
1. Power J7 from a 12 V bench supply, with the ULN2803 fitted. Pull each ribbon signal pin (J1 pins 4, 6, 8, 9, 10) to 3.3 V in turn through 1 k from a bench supply or the control board's 3V3, with J1 pin 1 to the bench ground. Check that the matching relay clicks or SSR input LED lights, and that nothing switches with the ribbon unplugged.
2. Insulation check between J1 + J7 and the L/N pins, and between L/N and PE: a 500 V megger, or at least the multimeter's highest MΩ range.
3. Earth continuity, with every lead fitted and the case closed: from the inlet's PE pin to each outlet's PE contact and to the front panel, ≤ 0.1 Ω. A PAT tester does it; or push 10 A from a bench supply and read the drop (≤ 1 V).
4. First mains power-up: through an RCD, with lamps as the loads and the case closed.
