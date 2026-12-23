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
| 1 | Front panel, 3 mm aluminium, 482.6 × 43.66 mm | 19" rack ears; LCD, menu knob, USB-C, antenna and RST/BOOT openings. Cut from the model's Front panel body |
| 1 | M4 × 12 flush-head self-clinching stud (PEM FH-M4-12) | Earth stud, pressed into a Ø4.2 hole behind the mains box (x −36.75, z 13), in line with the mains board's earth tab J8 |
| 1 | M4 serrated (star) washer, M4 ring terminal for 1.5 mm², M4 nut | On the stud: washer against the panel, then the lug, then the nut |

## Fasteners
| Qty | Part | Where |
|---|---|---|
| 6 | M5 × 12 countersunk (ISO 10642) | Front panel to the box pillars |
| 6 | M5 heat-set insert, 9.5 mm long | Box front pillars |
| 2 | M3 × 8 countersunk (ISO 10642) | Centre support (RST/BOOT guide) |
| 2 | M3 heat-set insert, 5.7 mm long | Centre support |
| 11 | M3 × 12 pan, thread-forming for plastic | Lids (corner bosses, centre support, floor tie posts) |
| 10 | M3 × 8 pan, thread-forming for plastic | PCB standoffs |
| 10 | M3 × 12 countersunk (ISO 10642) + M3 nut | powerCONs on the back wall |
| 4 | M3 × 6 countersunk (ISO 10642) | LCD, through the front panel |
| 4 | M3 × 4 pan (ISO 7045) | LCD, from behind |
| 2 | M2 × 6 pan (ISO 7045) + M2 nut | USB-C panel breakout |

## Mains box
| Qty | Part | Notes |
|---|---|---|
| 5 | PE leads, green/yellow, 1.5 mm², about 40 mm | Each powerCON's earth tab to pin 1 (PE) of its terminal on the mains board |
| 1 | Panel bond lead, green/yellow, 1.5 mm², about 110 mm, with a fully insulated 6.3 mm receptacle crimped on one end and an M4 ring terminal on the other | Mains board tab J8 to the front panel's earth stud. Crimp both ends with a ratchet crimper; no solder on the conductor |

Protective earth is on the mains board now: each 3-way terminal takes its powerCON's PE, a 6 mm bus on the board's solder side joins them, and J8 (a 6.3 mm PCB tab, TE 63849-1) takes the panel bond. The WAGO earth blocks and their cradles are gone, so the mains box is back to 170 mm wide, and the mains board sits 11 mm further forward (front edge just behind the front pillars) to leave about 27 mm between the terminals' wire entries and the powerCONs' solder tabs. J8 sits at x −36.75, y −93 in the case, on the same line as the panel's earth stud, so the bond lead runs straight forward about 88 mm over the board (between F1 and F5, past the end of the ribbon header J1) to the stud. Tie it to the front standoff's screw or a cable-tie base so it can't sag onto the fuse holders. Continuity check after assembly: under 0.1 Ω from the inlet's earth pin to each outlet's earth contact and to the front panel.

## Mounting
The case hangs from its front panel ears. With five powerCONs and their cables on the back wall, support the rear as well: a rack shelf, or rear rack rails.

## Ventilation
The control box gives off about 5–12 W (see `../docs/power-budget.md`). Air comes in through the slots low on the right wall and leaves through the lid slots above the drives and bucks. In a closed rack, keep the 1U above the case clear.
