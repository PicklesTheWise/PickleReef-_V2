# PickleReef V2 case: bill of materials

The 19" 1U case modelled in `case/picklereef-1u-mockup.sc`: a control box (242.5 mm wide) and a mains box (170 mm wide) joined by two vertical dovetails, 412.5 mm across in all, centred behind a shared metal front panel, and a lid on each box. Connectors and parts wired to the control board are in `bom-control.md`; the mains board's parts and powerCONs are in `mains-board.md`.

## Printed parts (PETG)
| Qty | Part | Notes |
|---|---|---|
| 1 | Control box | Dovetail slots (0.19 mm clearance) with a 45° seat at the bottom; vent slots low on the right wall |
| 1 | Mains box | Dovetail tails |
| 1 | Control lid | Vent slots over the drives (26) and over the bucks and Q1 (15) |
| 1 | Mains lid | |
| 2 | RST / BOOT pins | `case/rst-boot-actuator.sc`, in the centre support's bores |
| 1 set | Dovetail test kit | `case/models/dovetail-test.3mf`, optional, to check the fit first |

## Front panel (metal)
| Qty | Part | Notes |
|---|---|---|
| 1 | Front panel, 3 mm aluminium, 482.6 × 43.66 mm | 19" rack ears; display window (57.8 × 29.7 mm, centred x 186.2, z 10.6), menu knob, USB-C, antenna and RST/BOOT openings. Cut from the model's Front panel body. Everything is machined from the front face only: through cuts and the front countersinks; there are no blind pockets, and the inside face is left flat. Internal corners take the cutter's radius |
| 1 | M4 × 12 flush-head self-clinching stud (PEM FH-M4-12) | Earth stud, pressed into a Ø4.2 hole behind the mains box (x −36.75, z 13), in line with the mains board's earth tab J8 |
| 1 | M4 serrated (star) washer, M4 ring terminal for 1.5 mm², M4 nut | On the stud: washer against the panel, then the lug, then the nut |

## Fasteners
| Qty | Part | Where |
|---|---|---|
| 6 | M5 × 12 countersunk (ISO 10642) | Front panel to the box pillars |
| 6 | M5 heat-set insert, 9.5 mm long | Box front pillars |
| 1 | M3 × 8 countersunk (ISO 10642) | Centre support, through the panel above the RST/BOOT buttons (x 100, z 17) |
| 1 | M3 heat-set insert, 5.7 mm long | Centre support column, above the button bores |
| 11 | M3 × 12 pan, thread-forming for plastic | Lids (corner bosses, centre support, floor tie posts) |
| 10 | M3 × 8 pan, thread-forming for plastic | PCB standoffs |
| 10 | M3 × 12 countersunk (ISO 10642) + M3 nut | powerCONs on the back wall |
| 2 | M2 × 6 pan head, A2 stainless (ISO 7045 / 1207) | USB-C chassis connector: from inside, through the connector flange's Ø2 holes into M2 tapped through holes in the front panel (Ø1.6 tap drill, x ±7.245 from the connector centre). Flange 3.04 + panel 3 mm, so a 6 mm screw ends about 0.04 mm short of the front face. No nuts. If the screw binds in the ABS flange, open the flange holes to Ø2.2 |
| 1 | USB-C female chassis connector, 4-pin with flying leads, front rubber seal (`case/models/usb-c-chassis-4pin.step`) | Mounts from behind: the 18.9 × 5.3 × 3.04 mm flange sits on the panel's inside face. The 10.58 × 5.3 mm (r1.0) nose goes through the panel opening; the rubber face sits 0.27 mm below the front face, and the receptacle shell stands 0.32 mm proud. Panel opening 10.8 × 5.7 mm with 1.2 mm corner radii (Ø2.4 cutter or smaller), through, cut from the front: 0.11 mm per side around the nose. The shell has about 1 mm of air to the aluminium all round, so it never touches the PE-bonded panel. Route the leads down to the board; they don't run straight back |
| 2 | Nylon shoulder washer for the RP-SMA bulkhead, ID 6.4, shoulder Ø7.9 × ≤1.4, flange Ø12 × 1 | One each side of the panel in the Ø8 hole, so the SMA body (control board GND) never touches the PE-bonded panel. The antenna nuts clamp on the flanges |

## Mains box
| Qty | Part | Notes |
|---|---|---|
| 5 | PE leads, green/yellow, 1.5 mm², about 40 mm | Each powerCON's earth tab to pin 1 (PE) of its terminal on the mains board |
| 1 | Panel bond lead, green/yellow, 1.5 mm², about 110 mm, with a fully insulated 6.3 mm receptacle crimped on one end and an M4 ring terminal on the other | Mains board tab J8 to the front panel's earth stud. Crimp both ends with a ratchet crimper; no solder on the conductor |

Protective earth is on the mains board now: each 3-way terminal takes its powerCON's PE, a 6 mm bus on the board's solder side joins them, and J8 (a 6.3 mm PCB tab, TE 63849-1) takes the panel bond. The WAGO earth blocks and their cradles are gone, so the mains box is back to 170 mm wide, and the mains board sits 11 mm further forward (front edge just behind the front pillars) to leave about 27 mm between the terminals' wire entries and the powerCONs' solder tabs. J8 sits at x −36.75, y −93 in the case, on the same line as the panel's earth stud, so the bond lead runs straight forward about 88 mm over the board (between F1 and F5, past the end of the mains link connector J1) to the stud. Tie it to the front standoff's screw or a cable-tie base so it can't sag onto the fuse holders. Continuity check after assembly: under 0.1 Ω from the inlet's earth pin to each outlet's earth contact and to the front panel.

## Display
2.42" 128×64 SSD1309 OLED, I2C, the version with the 7-pin header along the short side (`hardware/case/models/ssd1309-2.42-oled-side-pins.step`). The board is 72 × 43 × 1 mm with 3.2 mm of glass on the front (62.2 × 39 mm) and an active area of 57.8 × 29.7 mm sitting 2.65 mm below the board's centre. Wire it to J24 on the control board. Solder the wires to the header pads from the back and leave the header off. **Wiring caveat:** the model has 7 header holes. If the board you buy is the 7-pin SPI/I2C type (GND VCC SCK SDA RES DC CS) and not a 4-pin I2C one, it has to be strapped for I2C before it will run on J24's 4 wires: move the interface resistors to I2C, tie DC and CS to GND (that gives address 0x3C), and give RES a 10 k pull-up to 3V3 with 1 µF to GND. Seen from the front, the pads are on the right-hand edge, next to the menu knob.

The module's own M3 holes are not used. Both rails are printed as part of the box (the right one runs into the M5 insert boss), so there are no screws and no holes in the panel for the display. The panel is held at this end by the M5s and supported in the middle by the RST/BOOT block. The module slides down between them glass-first: each rail has a 1.5 × 1.4 mm slot that takes 1 mm of the PCB edge, and the rail behind the slot stops it moving back. The glass sits 0.5 mm behind the panel, so put a 0.5 mm foam gasket in that gap.

**File the board to 42.4 mm tall before fitting.** It is 43 mm, but the box interior is only 38.5 mm, so the box floor and the lid underside each have a 2 mm pocket (73 × 7.2 mm) that the board edges sit in, giving 42.5 mm. Take about 0.3 mm off both the top and bottom edges. There is no copper there, only the 1 mm flex notch in the middle of the top edge. Once filed, the lid locks the module in place.

The window in the panel matches the active area in the STEP model (x 157.3 to 215.1, z −4.25 to 25.45). Check it against the module you receive before cutting the panel.

## Mounting
The case hangs from its front panel ears. With five powerCONs and their cables on the back wall, support the rear as well: a rack shelf, or rear rack rails.

## Ventilation
The control box gives off about 5–12 W (see `../docs/power-budget.md`). Air comes in through the slots low on the right wall and leaves through the lid slots above the drives and bucks. In a closed rack, keep the 1U above the case clear.
