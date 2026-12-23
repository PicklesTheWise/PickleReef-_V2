# CE compliance: route and open items

Goal: PickleReef V2 built and documented so that it could carry the CE mark. This is a working checklist, not a declaration. The standards' clause numbers and test values below are the ones the design was checked against; confirm them against the current editions before writing the Declaration of Conformity.

CE marking is a legal duty only when a product is **placed on the market** (sold or given away). A unit built for your own tank doesn't need the mark, but the same standards are still the right safety target. For Great Britain, check at the time whether CE is still accepted or UKCA is needed.

## Which directives apply
- **Radio Equipment Directive 2014/53/EU (RED).** The ESP32 Wi-Fi brings the whole unit under RED, which then covers safety (Art. 3.1a) and EMC (Art. 3.1b) too, in place of the LVD and EMC directives.
  - Safety: EN 60335-1 with EN 60335-2-55 (appliances for aquariums and garden ponds). EN 60730-1 (automatic controls) is the alternative route; pick one and apply it all the way through.
  - EMC: EN 301 489-1 and -17 (radio), plus EN 55014-1 / -2 (household appliances) for the switching side.
  - Radio: EN 300 328 (2.4 GHz). RF exposure: EN 62479 or EN 62311.
  - Cybersecurity, Delegated Regulation (EU) 2022/30 (mandatory from 1 August 2025): EN 18031-1. In practice: no default passwords, authenticated firmware updates, a way to report vulnerabilities.
- **RoHS 2011/65/EU**: keep the suppliers' RoHS declarations (JLC parts, Metz, Schurter, Finder, Omron, Neutrik, TE).
- **WEEE**: crossed-bin mark on the rating label.
- **General Product Safety Regulation (EU) 2023/988**: name and contact address on the product, and a batch or serial number.

## Done in the design
- Mains board isolation: 1.6 mm milled slot. Mains to SELV ≥ 4 mm clearance and ≥ 8 mm creepage (reinforced), checked by the DRC (`picklereef-mains.kicad_dru`). Only the relays and SSRs bridge the slot, and each has its own rated isolation.
- **Protective earth on the mains board** (net `AC_PE`):
  - Every powerCON's earth goes to pin 1 of its terminal.
  - A 6 mm bus joins the terminals: about 13 mΩ end to end, roughly a 30 °C rise at the 25 A, 1 minute continuity test (EN 60335-1 cl. 27.5, ≤ 0.1 Ω).
  - The PE bus is held 3 mm from L and N.
  - The metal front panel is bonded by a crimped lead from the 6.3 mm tab J8 to its M4 earth stud (star washer, ring terminal, nut). No earth connection relies on solder alone.
- Per-channel fuses after each switch (T1A, T1A, T2A, T5A) and a T10A input fuse, so each output's wiring is protected at its own rating.
- Heater master relay ahead of the heater SSRs: SSRs fail shorted, and the relay is the independent cut-off.
- Mains copper on 2 oz, ≥ 3 mm between mains nets, no pours, DANGER / SELV silkscreen on both sides.
- Neutrik powerCON colour keying kept: blue inlet, grey outlets. A live outlet can't accept a supply cord.

## Open items
1. **Enclosure flammability. This is the largest gap.** The mains box is 3D-printed. EN 60335-1 cl. 30 asks unattended appliances for glow-wire-tested insulating material near current-carrying connections (on the order of GWFI 850 °C). Plain PETG or PLA prints do not meet that.
   - Options: a flame-retardant filament with a UL 94 V-0 / glow-wire certificate, a metal mains box, or an FR insulating liner (V-0 polycarbonate or polyester sheet) round the mains board with the print only as the outer shell.
2. **Inlet fuse breaking capacity:** fit a ceramic, high-breaking-capacity fuse (T10A H, 1500 A) for F1. The outlet fuses can stay glass. *(Board marked "T10A H 250V".)*
3. **Fuse markings:** *done on the board*: each holder's rating is printed beside it, and L / N / E at every terminal pin. **Still to do:** each outlet's maximum load on the case beside its powerCON.
4. **X2 capacitor discharge:** *done*: R7, a Vishay VR25 1 MΩ (1.6 kV) across C1, takes the inlet pins below 34 V in about 0.3 s (cl. 22.5).
5. **Component approvals:** keep each mains-side part's certificate (VDE, ENEC or UL) in the technical file: Finder 40.31, Omron G3MB-202P, Schurter OGN holders, Metz RT027 terminals, S10K275 MOVs, the X2 capacitor, powerCON, TE FASTON tab. Use only parts that have one.
6. **Internal wiring:**
   - Green/yellow for earth only, 1.5 mm² minimum (the same size as the supply conductors).
   - Every lead fixed so that, if one end comes loose, it can't reach the other voltage zone. Cable-tie each lead near its termination, and keep the panel bond lead clear of the fuses.
   - The ribbon and 12 V pair over the divider wall stay SELV-only.
7. **Radio:** the ESP32-S3-WROOM-1U's RED certificate lists the antenna types and gains it was tested with. Use an antenna inside that list, or the radio tests have to be redone for the unit.
8. **EMC:** inductive loads (pumps) switched by the GP relay may need an RC snubber. The SSRs are zero-cross. Pre-scan conducted emissions before booking a lab.
9. **Firmware for EN 18031-1:** unique credentials per unit, signed OTA updates, TLS for any cloud link, and no open debug ports in release builds.
10. **Marking and documents:**
    - Rating label: 230 V~ 50 Hz, maximum total current, CE, WEEE, name and address, model, serial.
    - Earth symbol (IEC 60417-5019) at the stud.
    - Instructions: mount above and away from the tank, use drip loops, use an RCD (30 mA), and say what the user may service (the fuses only, with the unit unplugged).
    - Risk assessment, technical file, Declaration of Conformity.
11. **Tests on every unit built** (EN 50106 routine tests):
    - Earth continuity, inlet PE to each outlet's PE and to the front panel: ≤ 0.1 Ω.
    - Electric strength, L+N to PE and L+N to SELV, at the standard's values.
    - Functional check of every channel.
