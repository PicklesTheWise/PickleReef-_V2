# PickleReef V2 mains board

This is a separate 240 V switching board, controlled from the controller board over a 10-way ribbon (J_MAINS, pinout in `../docs/io-budget.md`).

It carries no MCU. Its SELV strip holds the ULN2803A that drives the relay coils and SSR inputs, so the ribbon carries only 3.3 V logic. Everything in the controller board stays SELV.

## Channels
| Channel | Switch | Load | Fuse | Output |
|---|---|---|---|---|
| Heater master | Relay, 12 V coil, 10 A (Finder 40.31.7.012.0000) | Feeds L to both heater SSRs | (behind T10A in) | – |
| Heater 1 | G3MB-202P DC12 (zero-cross, 2 A) | 150 W, 0.63 A | T1A | 2-pin L/N (PE to the case busbar) |
| Heater 2 | G3MB-202P DC12 | 150 W, 0.63 A | T1A | 2-pin L/N (PE to the case busbar) |
| Skimmer | G3MB-202P DC12 | **MEASURE**, < 2 A | T2A | 2-pin L/N (PE to the case busbar) |
| General purpose | Relay, 12 V coil, 10 A / 250 VAC (Finder 40.31.7.012.0000). **Decided.** | up to 5 A (fuse-limited) | T5A | 2-pin L/N (PE to the case busbar) |

There is no mains-sense circuit: the UPS sits on the same mains distribution and reports power loss itself.

Why there is still a master relay: SSRs usually fail **shorted**. The mechanical master relay ahead of the heater SSRs is what lets the firmware cut a runaway heater. The firmware opens it whenever probe readings disagree, exceed limits, or a probe drops out (see `Pickle_Heat/RELAY_LOGIC.md`).

## Parts
| Qty | Part | Notes |
|---|---|---|
| 1 | 2×5 shrouded box header, 2.54 mm | J_MAINS (the SELV side) |
| 1 | ULN2803A + DIP-18 socket | Coil and SSR driver. COM to +12 V clamps the relay coils. |
| 3 | G3MB-202P **DC12** | Heater 1, heater 2, skimmer |
| 2 | Relay 12 V coil, 10 A 250 VAC, Finder 40.31 (coil pins at one end, contacts at the other, reinforced insulation; G5LE rejected because its COM pin sits between the coil pins) | Heater master, GP |
| 5 | 5×20 PCB fuse holder Schurter OGN 0031.8201 + snap-on cover (fit the covers, it is mains) | T10A in, T1A, T1A, T2A, T5A |
| 4 | MOV S10K275 | One on input L–N, one across each SSR, line to output (or an RC snubber, 47 Ω + 10 nF X2) |
| 1 | X2 capacitor 100 nF 275 VAC, **10 mm pitch**, 13 × 5 mm body | Input L–N |
| 5 | 2-pin terminal block, 7.5 mm pitch, 300 V / 15 A (MetzConnect Type175 RT02702HBLC) | Mains in + 4 outputs, on the rear edge |
| 1 | Neutrik powerCON NAC3MPA-1 (blue) | Mains in (back wall) |
| 4 | Neutrik powerCON NAC3MPB-1 (grey) | GP, skimmer, heater 1, heater 2 (back wall) |
| 1 | 2-pin screw terminal, 5.08 mm | 12 V in from drive board J18 |
| 1 | 5-way earth block in the case (e.g. WAGO 221-615) | Every PE wire: the inlet and each outlet's powerCON |
| – | 1.5 mm² solid copper wire | Reinforcing the heater and GP L/N tracks |
| 4 | M3 nylon standoffs | |

Notes on the G3MB-202P:
- It is SIP-4, through-hole, with a built-in zero-cross switch and an input LED.
- Its input-to-output isolation is 2.5 kV rms.
- Leakage when off is about 1 mA. This is fine for heaters and a skimmer, but it can make a very small LED load glow.

## Layout (as generated: 100 × 154 mm, single-sided, no wire links)
- **Terminals line up with the powerCONs.** All five 2-pin terminals sit on the rear edge at 32 mm pitch (board y = 10, 42, 74, 106, 138 mm), so each one is straight in front of its powerCON on the case's back wall, about 15 mm from its solder tabs. Order along the wall, from the low-voltage divider: mains in (J2), GP (J6), skimmer (J5), heater 1 (J3), heater 2 (J4).
- Each channel's fuse runs straight into its terminal's L pin. The switches sit beside the fuses, as before.
- **SELV strip** on the left, x < 28 mm:
  - J1 (top left) is the logic ribbon from the controller (see J_MAINS in docs/io-budget.md). Its signals fan straight down into the ULN2803 (U5) below it.
  - The ULN's outputs run up to K2 and U3 and down to K1, U1 and U2. Each SSR's input pins and each relay's coil face this strip.
  - J7 (left edge, top) is the 12 V screw terminal from drive board J18. 12 V goes straight to K2's coil, then down the slot side to every coil and SSR, then under U2 to ULN COM, which gives the relay coils their flyback clamp.
- **Isolation slot:** 1.6 mm wide, milled at x = 28 mm from y = 4 to y = 86. It runs under the bodies of K1, K2 and the three SSRs, which are the only parts that bridge it.
  - Mains to SELV: ≥ 4 mm clearance and ≥ 8 mm creepage. The exception is right at the slot, where 2.5 mm is allowed because the slot breaks the surface path.
- **Flow, top to bottom:**
  - Mains comes in at J2 (L/N, top of the rear edge) and passes through F1 (T10A).
  - The live bus then runs down beside the slot: K2 (GP relay) COM, then the skimmer SSR's line pin, then K1 (heater master) COM.
  - K1's NO output becomes the heater live, which feeds both heater SSRs.
  - Each relay's unused NC contact is tied to its COM, so the bus can run straight through it.
- **Channels are stacked as one block**, top to bottom: GP (K2), skimmer (U3), heater master (K1), heater 1 (U1), heater 2 (U2).
- **Outputs:** every channel goes straight across, switch → its own fuse → its 2-pin output terminal on the right edge.
  - The fuse sits after the switch. It's the same protection, because a fuse anywhere in the series path protects that load.
- **Input suppression:** K1 has no fuse of its own, so its fuse slot holds the X2 capacitor C1 and the input MOV RV1, across L (tapped off K1's COM, after F1) and N.
- **Neutral** runs down the edge side of the output terminals, under their bodies. A branch from J3's N pin comes in to RV1 and C1.
- **PE is not on the board.** The case is printed plastic, so every powerCON's earth wire goes to a 5-way earth block (WAGO 221-615 or a terminal strip) mounted in the mains bay. A 3-pole L/N/PE terminal would need the N and PE buses to cross, which one copper layer can't do.
- **Hand-laid copper:** the live bus, the switch-to-fuse hops, the suppression tap, the heater 1 output, the 12 V feed and the ribbon-to-ULN fan are laid as fixed tracks (`bus()` in hardware/gen/boards.py).
  - The autorouter keeps a flat 4 mm everywhere and won't use the lanes beside the slot. The DRC checks them at the real rules.
- **Tracks:** AC tracks are 2.5 mm wide, ≥ 3 mm apart between mains nets, with no copper pour. Tin them, and reinforce the heater and GP paths with bus wire.
- **MOVs** (RV2–RV4) sit directly under their SSRs, across line and output.
- **Finish:** conformal coat or lacquer after testing.
- **Mounting:** on nylon standoffs, separated from the controller board. The only links to it are the ribbon cable and the 12 V pair.
- **Mains inlet:** Neutrik powerCON NAC3MPA-1 (blue, power in). **Outlets:** 4 × NAC3MPB-1 (grey, power out). Keep Neutrik's colour keying: a blue chassis part used as a live outlet would accept a standard blue supply cord and make its mains-plug pins live. **Not GX16.**
- **Models:** the SSRs (G3MB-202P) and the Metz terminals use stand-in STEP models in `kicad/lib/3d/` (body size and pin positions right, no detail).

## Bring-up (before any mains is connected)
1. Power J7 from a 12 V bench supply, with the ULN2803 fitted. Pull each ribbon signal pin (J1 pins 4, 6, 8, 9, 10) to 3.3 V in turn through 1 k from a bench supply or the DevKit's 3V3, with J1 pin 1 to the bench ground. Check that the matching relay clicks or SSR input LED lights, and that nothing switches with the ribbon unplugged.
2. Insulation check between J1 + J7 and the L/N pins (and the case earth): a 500 V megger, or at least the multimeter's highest MΩ range.
3. First mains power-up: through an RCD, with lamps as the loads and the case closed.
