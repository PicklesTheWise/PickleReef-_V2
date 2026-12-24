# PickleReef V2: IO budget and pin map

Two boards:
- **Control board** (`hardware/kicad/picklereef-control`, 210 × 106 mm, made and SMD-assembled by JLCPCB, 4 layers: inner layer 1 is a solid GND plane). It holds the ESP32-S3 module, input conditioning, the 24 V input, the 12 V and 5 V bucks, the roller/ATO motor drivers, and three brushless drive blocks (Gyre A, Gyre B, return pump) behind an I2C mux.
- **Mains board** (`hardware/kicad/picklereef-mains`, single-sided, milled). It handles 240 V switching only.

They're linked by one 8-way Molex Micro-Fit 3.0 lead (control J17 ↔ mains J1) carrying the five commands and the mains board's 12 V.

The source of truth is `hardware/gen/boards.py` (`control_board()` for the control board). This page explains it.

**MCU:** ESP32-S3-WROOM-1U-N16R8, a bare module with 16 MB quad flash, 8 MB octal PSRAM (which uses GPIO35–37 internally, so those pins are not connected) and a U.FL socket for an external antenna. It's programmed over native USB on USB-C J20 (GPIO19/20).
- **3.3 V:** from an AMS1117-3.3 LDO, fed by the 5 V buck.
- **USB power:** USB VBUS also feeds the 5 V rail through an SS14 diode (D12), so the module can be flashed with no 24 V present.

**IO expander:** the slow local inputs (floats, buttons) and the three drive fault lines are on a TCA9555 16-bit I2C expander (U9, address 0x20). Its open-drain INT goes to GPIO7 (10 k pull-up), so any change, a drive fault included, interrupts the ESP32 at once. Everything fast or safety-related (PWM, tachs, encoder, flow, 1-Wire, the heater, skimmer and ATO outputs, the mux reset) stays on native GPIOs. Of the five ESP32 pins this frees, IO38 and IO47 now read the menu knob; IO45, IO46 and IO48 are on the spare header J21, along with expander ports P10–P13.

**Expander outputs:** two slow outputs that are harmless if they stick, the general-purpose outlet relay (`GP_CMD`, P14) and the roller direction (`ROLLER_DIR`, P15), are on the expander too, freeing IO2 and IO16 (full-speed, not strap pins) for J21. The line is drawn by failure: a watchdog restart turns every native GPIO off, but an expander output holds its last state, and can't be changed at all if the I2C bus or the chip dies. So the heater master and SSRs, the skimmer SSR (its overflow float is on the expander, so the cut must not be), the ATO pump and the mux reset (it recovers the I2C bus) stay native. Each expander output has a 10 k pull-down (R104 / R105) so it reads off while the chip's ports are still inputs.

**I2C:** GPIO13/14 go to the expander U9 (0x20) and a TCA9546A 4-channel switch (U103, address 0x70), both on the upstream side with 4.7 k pull-ups. Each downstream channel has its own 4.7 k pull-ups. Firmware selects a channel before talking to the devices on it. U9 is on the upstream bus, so it answers whichever channel is selected: don't put another 0x20 device on the spare channel.

| Channel | Devices |
|---|---|
| 0 | Gyre A: MCF8316D U101 and INA226 U111 (0x40) |
| 1 | Gyre B: MCF8316D U102 and INA226 U112 (0x40) |
| 2 | Return pump: MCF8316D U104 and INA226 U113 (0x40) |
| 3 | Display connector J24: the 2.42" SSD1309 OLED (0x3C). Also on the spare header J21 (`SDA_X` / `SCL_X`) |

Each MCF8316D sits alone on its channel with its INA226, so all three keep their default addresses and need no re-addressing.

## Pins with special roles
| GPIO | Role |
|---|---|
| 0 | BOOT strap. Only the BOOT button SW2 (10 k pull-up) is on it; holding it at reset enters download mode. |
| 3 | JTAG-source strap (only read if an eFuse is burnt). Used as the I2C switch's active-low RESET (`MUX_RST`, 10 k pull-up). |
| 45 | VDD_SPI strap. It must be low at reset, or the module selects 1.8 V flash and won't boot. It's only on header J21. |
| 46 | Boot-mode strap. It must not be high while BOOT is held at reset (that combination is invalid). It's only on header J21. |
| 19, 20 | Native USB (J20). |
| 43 | UART0 TX carries 1-Wire bus 1. The ROM boot log appears on that bus at reset, which the DS18B20 ignores. |
| 39–42 | Pad-JTAG pins. They're plain GPIOs unless the JTAG-source eFuse is burnt. Leave it unburnt, because the heater outputs use these pins. |

## Native GPIO map
| GPIO | Net | Dir | Default at reset | Goes to |
|---|---|---|---|---|
| 13 | `I2C_SDA` | I2C | 4.7 k to 3V3 | TCA9546A switch U103 (see above) |
| 14 | `I2C_SCL` | I2C | 4.7 k to 3V3 | TCA9546A switch U103 |
| 3 | `MUX_RST` | out | 10 k pull-up | TCA9546A RESET (active low) |
| 9 | `SP_IO9` | PWM out | 1 M to GND inside the chip | Gyre A MCF8316D SPEED (through 1 k) |
| 11 | `SP_IO11` | PWM out | 1 M to GND inside the chip | Gyre B MCF8316D SPEED |
| 10 | `PUMP_PWM` | PWM out | 1 M to GND inside the chip | Return pump MCF8316D SPEED |
| 44 | `SP_IO44` | in (tach) | 4.7 k to 3V3, then 1 k / 1 nF | Gyre A MCF8316D FG |
| 8 | `SP_IO8` | in (tach) | 4.7 k to 3V3, then 1 k / 1 nF | Gyre B MCF8316D FG |
| 12 | `PUMP_TACH` | in (tach) | 4.7 k to 3V3, then 1 k / 1 nF | Return pump MCF8316D FG |
| 15 | `ROLLER_PWM` | PWM out | DRV8871 internal pull-down | Roller H-bridge U7 |
| 18 | `ATO_ON` | out (on/off, no PWM) | **DRV8871 internal pull-down** | ATO driver U8 IN1. IN2 is tied to GND, so the pump can only run forward (J5 pin 1 = +). It's a 12 V 4.8 W brushless pump with its own controller, so no PWM and never reverse. It's off at boot, so it can't flood. It reaches IN1 through R56 (1 k); see `ATO_MAX` for the hardware cut-off. |
| 21 | `PUMP_FLOW` | PCNT in | – | Flow sensor (5 V hall, J14), then a 10 k / 20 k divider and 1 nF |
| 4 | `ENC_A` | PCNT in | 10 k pull-up to 3V3 | Roller encoder (J13): 600 p/r, 2400 counts/rev in x4 quadrature. Open collector, so 3.3 V logic at the pin. |
| 5 | `ENC_B` | PCNT in | 10 k pull-up to 3V3 | Roller encoder (J13) |
| 43 | `OW1` | 1-Wire | 4.7 k to 3V3 | DS18B20 heater 1 (J8) |
| 1 | `OW2` | 1-Wire | 4.7 k to 3V3 | DS18B20 heater 2 (J9, separate bus for redundancy) |
| 6 | `OW3` | 1-Wire | 4.7 k to 3V3 | DS18B20 ambient (J10) |
| 7 | `EXP_INT` | in (falling-edge interrupt) | 10 k pull-up | TCA9555 U9 INT. Low means an expander input changed; reading the input ports clears it. |
| 0 | `BOOT` | in | 10 k pull-up | BOOT button SW2 only |
| 17 | `STATUS_LED` | out | – | WS2812 status LED (LED1), through 100 R |
| 39 | `SKIMMER_CMD` | out | ULN2803 input pull-down (mains board) | Mains link → ULN ch2, skimmer SSR |
| 40 | `HEAT_MASTER` | out | **10 k pull-down** | Mains link → ULN ch3, master relay |
| 42 | `HEAT_SSR1` | out | **10 k pull-down** | Mains link → ULN ch4 |
| 41 | `HEAT_SSR2` | out | **10 k pull-down** | Mains link → ULN ch5 |
| 38, 47 | `MENU_A` / `MENU_B` | in (quadrature) | module's 10 k to 3V3, then 1 k / 10 nF | Menu knob S1 / S2 (J12), PCNT x4. Both pins run at 3.3 V on the N16R8 (3.3 V VDD_SPI). |
| 2 | `SP_IO2` | – | – | Spare, on J21 (was the outlet relay, now expander P14) |
| 16 | `SP_IO16` | – | – | Spare, on J21 (was the roller direction, now expander P15) |
| 48 | `SP_IO48` | – | – | Spare, on J21 |
| 46 | `SP_IO46` | – | – | Spare, on J21 (strap pin, not high while BOOT is held) |
| 45 | `SP_IO45` | – | – | Spare, on J21 (strap pin, keep low at reset) |

## IO expander U9 (TCA9555, I2C 0x20)
Every port powers up as an input with an internal 100 k pull-up. P14 and P15 are made outputs (written low first); leave the rest as inputs. Each change on any input pulls INT (GPIO7) low.

| Port | Net | Pull-up | Goes to |
|---|---|---|---|
| P00 | `FLT_A` | 5.1 k to the drive's own AVDD | Gyre A MCF8316D nFAULT (low = fault) |
| P01 | `FLT_B` | 5.1 k to the drive's own AVDD | Gyre B MCF8316D nFAULT |
| P02 | `FLT_P` | 5.1 k to the drive's own AVDD | Return pump MCF8316D nFAULT |
| P03 | `ATO_MAX` | 10 k to 3V3, plus 1 k / 100 nF | Overfill float (J16). Open means tripped. **Hardware cut-off:** the same node drives the gate of Q6 (2N7002), which clamps the ATO driver's IN1 to GND whenever the float reads full or is unplugged. The pump stops even if the firmware hangs with `ATO_ON` high. |
| P04 | `ATO_MIN` | internal, plus 1 k / 100 nF | ATO low-level float (J15); starts a top-up |
| P05 | `FLOAT_ROLLER` | internal, plus 1 k / 100 nF | Roller trigger float (J11) |
| P06 | `FLOAT_SKIM` | internal, plus 1 k / 100 nF | Skimmer overflow float (J22): a backstop mounted at the level where the skimmer would overflow. The firmware cuts the skimmer when it opens (or is unplugged). |
| P07 | `MENU_SW` | internal, plus 1 k / 100 nF | Menu knob push switch (J12) |
| P10–P13 | `EXP_P10`–`EXP_P13` | internal | Spare header J21 pins 13–16 |
| P14 | `GP_CMD` | **10 k pull-down** (R104) | Output: mains link → ULN ch1, general-purpose outlet relay |
| P15 | `ROLLER_DIR` | **10 k pull-down** (R105) | Output: roller H-bridge U7 IN1, held low (one direction) |
| P16 | `MAINS_OK` | **10 k pull-up** (R106), 1 µF (C104) | Input from the mains link (J17 pin 8): low = mains present on the mains board, after its F1. High = no mains there: an outage, F1 blown or the lead unplugged |
| P17 | – | internal | Unused |

**Drive faults:** each nFAULT pull-up comes from its own chip's 3.3 V AVDD, so a drive with no 24 V (blown fuse, supply off) reads as faulted. On USB power alone, all three read faulted. Check the drive's INA226 bus voltage to tell a dead supply from a real fault, then read the chip's fault status registers over its mux channel for the cause.

**Pulse counting:** the S3 has 4 PCNT units and there are six pulse inputs (roller encoder, menu knob, flow, three FG tachs). The firmware puts the roller encoder, the menu knob (both x4 quadrature) and the flow on PCNT units, and counts the three tachs with falling-edge GPIO interrupts: at one pulse per revolution they are slow.

## Front-panel connectors J24 (display) and J12 (menu knob)
Both sit together in the corner under the mains link, at the board edge, so the front-panel leads run as one loom and don't cross the inputs bank.
- **J24, display** (JST XH 4-way): GND, 3V3, `SCL_X`, `SDA_X`, in the 4-pin I2C OLED module's own pin order, so a straight 4-way lead fits. A 2.42" 128 × 64 SSD1309 OLED at 0x3C on mux channel 3, run from 3.3 V (both the 3.3 V-only and the 3.3–5 V modules accept it, and the bus stays at 3.3 V). The firmware writes to it at 400 kHz; with channel 3 selected the drive chips are cut off by the mux.
- **J12, menu knob** (JST XH 5-way): GND, S1, S2, KEY, 3V3, in the encoder module's pin order.

## Spare IO header J21 (2×8, 2.54 mm)
Every pin is connected, and the pin names are on the silkscreen. `SDA_X` / `SCL_X` are the display's channel, so another I2C device can share it.

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | 3V3 | 2 | GND |
| 3 | 5V | 4 | GND |
| 5 | `SDA_X` (switch channel 3) | 6 | `SCL_X` (switch channel 3) |
| 7 | GPIO16 | 8 | GND |
| 9 | GPIO48 | 10 | GPIO46 (strap) |
| 11 | GPIO45 (strap) | 12 | GPIO2 |
| 13 | Expander P10 | 14 | Expander P11 |
| 15 | Expander P12 | 16 | Expander P13 |

GPIO45 must stay low at reset. GPIO46 must not be high while BOOT is held at reset. Select switch channel 3 before talking to anything on `SDA_X` / `SCL_X`. Pins 13–16 are TCA9555 (U9) ports P10–P13, for slow I/O read or written over I2C: inputs with the chip's 100 k pull-up at power-on, and they can be set as outputs. They go straight to the header, with no series resistor or filter. Any change on an input pulls `EXP_INT` low, like the floats.

## Brushless drive blocks (Gyre A, Gyre B, return pump)
Three identical blocks along the bottom edge. Each one is a TI MCF8316D (VQFN-40, 7 × 5 mm, sensorless FOC, 8 A peak, 95 mΩ) driving its motor terminal (J103 / J104 / J105, U/V/W), sized for an 80 W pump at 24 V (3.3 A; fuse 7.5 A). The Gyres are 24 V, 5–52 W each (about 2.2 A); the return pump is a Jebao MDP-3500 (28 W) today.
- **Supply:** +24 V → 7.5 A mini blade fuse (F102 / F103 / F104, beside the shunt) → 5 mΩ 2512 shunt (RS101–RS103) → VM. The INA226 on each shunt has a 10 R / 100 nF filter. VBUS is tied to IN−, so it reads the motor supply voltage too.
- **Speed and tach:** the firmware writes the speed into the chip over I2C, so the motors keep running through an ESP32 reset. The same speed goes out as 20 kHz PWM on SPEED through 1 k: the chip's fallback after its own power-up (the chip's internal 1 M to GND holds it low while the ESP32 is in reset). FG returns through a 4.7 k pull-up and a 1 k / 1 nF filter.
- **Fault:** nFAULT lights the block's red LED (LED101–LED103) and goes to the IO expander (P00–P02), whose INT interrupts the ESP32 at once.
- **Tie-offs:** BRAKE, DRVOFF, DIR, EXT_WD and EXT_CLK go straight to GND (into the exposed pad), as do the NC pins. DACOUT1/2, SOX and ALARM are left open.
- **Layout (datasheet 9.4.1):** the pin-pair caps sit on their pins. PGND, AGND and the exposed pad (15 thermal vias) all go to the solid GND plane on inner layer 1. The fuse sits beside the shunt, and the 8 FG / nFAULT / SPEED / LED parts in a 2 × 4 group next to the chip. A VM copper zone, the phase tracks (1.2–1.5 mm) and the shunt's 4-wire sense lines are pre-laid; the 24 V trunk runs on B.Cu and inner layer 2.
- **First power-up:** the motor parameters must be written to each chip's EEPROM over I2C, using TI's MCF8316D tuning guide. Test each motor on the bench before relying on it.

## ULN2803A channel map (12 V low-side, on the mains board)
The ULN2803 sits on the mains board's SELV strip.
- **Logic:** the mains link carries 3.3 V logic, which it accepts directly.
- **Fail-safe:** its inputs have internal pull-downs, so an unplugged mains link turns every channel off.
- **Flyback:** COM goes to the mains board's +12 V and clamps the relay coils.

| Ch | Driven by | Load | Ribbon pin |
|---|---|---|---|
| 1 | Expander P14 (`GP_CMD`) | 12 V relay coil, general-purpose outlet (10 A relay, T5A fuse) | 9 |
| 2 | GPIO39 | G3MB-202P DC12 SSR, skimmer | 10 |
| 3 | GPIO40 | 12 V relay coil, heater master (mechanical, so it can cut a heater whose SSR has failed shorted) | 8 |
| 4 | GPIO42 | G3MB-202P DC12 SSR, heater 1 | 6 |
| 5 | GPIO41 | G3MB-202P DC12 SSR, heater 2 | 4 |
| 6–8 | – | Spare (internal pull-downs hold them off) | – |

## Link to the mains board
- **J17 ↔ mains J1:** a Molex Micro-Fit 3.0 2×4 vertical header (43045-0812, latched and keyed, 5 A per contact) on each board, with a crimped lead wired straight through. Pinout: 1 +12V, 2 GP_CMD, 3 SKIMMER_CMD, 4 HEAT_MASTER, 5 GND, 6 HEAT_SSR1, 7 HEAT_SSR2, 8 MAINS_OK. The 12 V for the coils and SSR inputs is about 150 mA, with its return on pin 5 directly opposite.

**Mains sense (`MAINS_OK`, pin 8):** on the mains board, the dual AC opto U6 (LTV-824M) sits across L (after F1) and N. One of its transistors switches the front-panel MAINS LED. The other pulls pin 8 to GND (pin 5) while mains is present. On the control board, R106 (10 k to 3V3) and C104 (1 µF, 10 ms) feed expander P16. The AC opto lets go for about 1 ms at each zero crossing, which the 1 µF holds to a 0.3 V blip, and the firmware also wants it high for 3 s before it believes it. The isolation is the opto's, as for the commands' ULN side, and the lead stays SELV.
- Low means mains is present on the mains board.
- High means no mains there: an outage, F1 blown or the lead unplugged. The open-collector pull-up makes every one of those fail to "no mains".
- The UPS reports mains loss to the hub. Putting the two together tells an outage (UPS on battery) from a mains-box fault (UPS on mains, `MAINS_OK` high): see `firmware/README.md`.

## Control board connectors
**Inputs:** top-entry JST XH sockets in one bank next to the ESP32.

| Ref | Function | Pins |
|---|---|---|
| J8 / J9 / J10 | DS18B20 heater 1 / heater 2 / ambient | 3V3, DQ, GND |
| J11 | Roller trigger float ("ROLLER FLT") | FLOAT_ROLLER, GND |
| J15 | ATO min float ("ATO MIN") | ATO_MIN, GND |
| J16 | ATO max float, overfill ("ATO MAX") | ATO_MAX, GND |
| J22 | Skimmer overflow float ("SKIMMER FLT") | FLOAT_SKIM, GND |
| J12 | Menu knob (push-button rotary encoder module), JST XH 5-way in the module's pin order | GND, S1 (`MENU_A`), S2 (`MENU_B`), KEY (`MENU_SW`), 3V3 (to the module's "5V" pin, so its pull-ups stay at 3.3 V) |
| J13 | Roller encoder (600 p/r, NPN open collector, 5–24 V; run at 5 V) | 5V, GND, A, B |
| J14 | Flow sensor | 5V, GND, SIG |

**Outputs and power:** 5.08 mm screw terminals, each beside the block it serves.

| Ref | Function | Pins |
|---|---|---|
| J1 | 24 V in from the UPS: 15 A mini blade fuse F1, reverse-polarity P-FET Q1 (with heatsink), P6KE36A TVS D1 (30.8 V stand-off, so it stays off while a lead-acid UPS charges at about 28.8 V) | +24, GND |
| J103 / J104 / J105 | Gyre A / Gyre B / return pump motors | U, V, W |
| J4 | Roller motor | 1 = M1 (right-hand screw), 2 = M2 |
| J5 | ATO pump (12 V brushless) | 1 = +, 2 = − (marked on silk) |
| J17 | Mains board link | see above |
| J20 | USB-C (flash, serial, 5 V for bench work) | – |
| J21 | Spare IO | see above |
| J24 | Display (2.42" SSD1309 OLED, I2C) | GND, 3V3, SCL, SDA |

**Fuses** (all mini blade, ATM, 32 V DC, rating on the silkscreen): F1 15 A board input, F3 2 A 12 V buck, F4 2 A 5 V buck, F102–F104 7.5 A drive blocks.

The mains connectors (L/N/PE in, plus 4 switched outputs) are on the mains board. See `../hardware/mains-board.md`.
