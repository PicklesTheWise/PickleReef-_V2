# PickleReef V2: IO budget and pin map

Two boards:
- **Main board** (`hardware/kicad/picklereef-main`, made and SMD-assembled by JLCPCB, 4 layers: inner layer 1 is a solid GND plane). It holds the ESP32-S3 module, input conditioning, 24 V input, the 12 V and 5 V bucks, the pump driver and current sense, and the roller/ATO motor drivers.
- **Mains board** (`hardware/kicad/picklereef-mains`, single-sided, milled). It handles 240 V switching only.

They're linked by a 10-way ribbon (main J17 ↔ mains J1) and a 12 V pair (main J18 ↔ mains J7).

The source of truth is `hardware/gen/boards.py`. This page explains it.

**MCU:** ESP32-S3-WROOM-1U-N16R8, a bare module with 16 MB quad flash, 8 MB octal PSRAM (which uses GPIO35–37 internally, so those pins are not connected) and a U.FL socket for an external antenna. It's programmed over native USB on USB-C J20 (GPIO19/20).
- **3.3 V:** from an AP2114H-3.3 LDO, fed by the 5 V buck.
- **USB power:** USB VBUS also feeds the 5 V rail through an SS14 diode, so the module can be flashed with no 24 V present.

**No IO expander.** Every signal is on a native GPIO. I2C (GPIO13/14, 4.7 k pull-ups to 3V3) serves the INA226, the pump driver and the spare-IO header.

## Pins with special roles
| GPIO | Role |
|---|---|
| 0 | BOOT strap. The BOOT button SW2 and the filter button share it. Holding either at reset enters download mode. |
| 3 | JTAG-source strap (only read if an eFuse is burnt). Spare, on J21. Don't pull it at reset. |
| 45, 46 | Strapping pins. They're only on the spare header J21, unconnected on the board. |
| 19, 20 | Native USB (J20). |
| 43 | UART0 TX carries 1-Wire bus 1. The ROM boot log appears on that bus at reset, which the DS18B20 ignores. |
| 39–42 | Pad-JTAG pins. They're plain GPIOs unless the JTAG-source eFuse is burnt. Leave it unburnt, because the heater outputs use these pins. |

## Native GPIO map
| GPIO | Net | Dir | Default at reset | Goes to |
|---|---|---|---|---|
| 13 | `I2C_SDA` | I2C | 4.7 k to 3V3 | INA226 (0x40), DRV10987, J21 |
| 14 | `I2C_SCL` | I2C | 4.7 k to 3V3 | INA226, DRV10987, J21 |
| 15 | `ROLLER_PWM` | PWM out | DRV8871 internal pull-down | Roller H-bridge U7 |
| 16 | `ROLLER_DIR` | out | DRV8871 internal pull-down | Roller H-bridge U7 |
| 18 | `ATO_ON` | out (on/off, no PWM) | **DRV8871 internal pull-down** | ATO driver U8 IN1. IN2 is tied to GND, so the pump can only run forward (J5 pin 1 = +). It's a 12 V 4.8 W brushless pump with its own controller, so no PWM and never reverse. It's off at boot, so it can't flood. It reaches IN1 through R56 (1 k); see `ATO_MAX` for the hardware cut-off. |
| 10 | `PUMP_PWM` | PWM out | Hi-Z at reset (trimpot holds the speed) | Pump speed, see below |
| 12 | `PUMP_TACH` | PCNT in | 4.7 k to the driver's 3.3 V, then 1 k / 1 nF | DRV10987 FG |
| 21 | `PUMP_FLOW` | PCNT in | – | Flow sensor (5 V hall, J14), then a 10 k / 20 k divider and 1 nF |
| 4 | `ENC_A` | PCNT in | 10 k pull-up to 3V3 | Roller encoder (J13): 600 p/r, 2400 counts/rev in x4 quadrature. Open collector, so 3.3 V logic at the pin. |
| 5 | `ENC_B` | PCNT in | 10 k pull-up to 3V3 | Roller encoder (J13) |
| 43 | `OW1` | 1-Wire | 4.7 k to 3V3 | DS18B20 heater 1 (J8) |
| 1 | `OW2` | 1-Wire | 4.7 k to 3V3 | DS18B20 heater 2 (J9, separate bus for redundancy) |
| 6 | `OW3` | 1-Wire | 4.7 k to 3V3 | DS18B20 ambient (J10) |
| 7 | `ATO_MAX` | in | 10 k pull-up | Overfill float (J16). Open means tripped. **Hardware cut-off:** the same node drives the gate of Q6 (2N7002), which clamps the ATO driver's IN1 to GND whenever the float reads full or is unplugged. The pump stops even if the firmware hangs with `ATO_ON` high. |
| 47 | `ATO_MIN` | in | internal pull-up, plus 1 k / 100 nF | ATO low-level float (J15); starts a top-up |
| 48 | `FLOAT_ROLLER` | in | internal pull-up, plus 1 k / 100 nF | Roller trigger float (J11) |
| 38 | `BTN_TOPUP` | in | internal pull-up, plus 1 k / 100 nF | Button (J12) |
| 0 | `BTN_FILTER` | in | 10 k pull-up, plus 1 k / 100 nF | Button (J12). Held at reset, it enters download mode. |
| 2 | `GP_CMD` | out | ULN2803 input pull-down (mains board) | Mains ribbon → ULN ch1, GP outlet relay |
| 39 | `SKIMMER_CMD` | out | ULN2803 input pull-down (mains board) | Mains ribbon → ULN ch2, skimmer SSR |
| 40 | `HEAT_MASTER` | out | **10 k pull-down** | Mains ribbon → ULN ch3, master relay |
| 42 | `HEAT_SSR1` | out | **10 k pull-down** | Mains ribbon → ULN ch4 |
| 41 | `HEAT_SSR2` | out | **10 k pull-down** | Mains ribbon → ULN ch5 |
| 9, 11, 35, 36, 37, 44, 45, 46 | `SP_IO*` | – | – | Spare, on J21 |

**PCNT allocation** (the S3 has 4 units): unit 0 for the encoder (A/B quadrature), unit 1 for the pump tach, unit 2 for flow, and unit 3 spare.

## Spare IO header J21 (2×7, 2.54 mm)
> **2026-12-16:** J21 is now the link to the brushless drive board (`docs/gyre-board.md`). Pins 10 and 11 carry `PUMP_PWM` (GPIO10) and `PUMP_TACH` (GPIO12) instead of the strap pins GPIO45/46, and the return pump driver (DRV10987) with its INA226 moved to that board. The table below is the old spare-header layout. Its pin 13 / 14 rows are out of date: pin 13 is GPIO3 and pin 14 is GND.

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | 3V3 | 2 | GND |
| 3 | 5V | 4 | GND |
| 5 | `I2C_SDA` | 6 | `I2C_SCL` |
| 7 | GPIO9 | 8 | GPIO11 |
| 9 | GPIO44 (UART0 RX) | 10 | GPIO45 (strap) |
| 11 | GPIO46 (strap) | 12 | GPIO8 |
| 13 | GPIO17 | 14 | GPIO3 (strap) |

GPIO45 and GPIO46 must not be pulled at reset. Don't add an I2C device at 0x40, because the INA226 uses that address.

## Return pump (DRV10987, on board, sensorless)
The pump is a Jebao DCP-class 24 V sensorless BLDC (a DCP-5000 is about 40 W). It's driven by a DRV10987S (U6): 2 A continuous, 3 A peak, operating 6.2–28 V, and its 28 V absolute maximum is above the regulated 24 V UPS rail.

**The pump keeps running through a controller reboot or crash.** The driver commutates on its own; the ESP32 only sets its speed.
- **SPEED pin:** in **analog mode**, set once in the driver's EEPROM. The pin sees the 10 k trimpot RV1, fed from the driver's own 3.3 V, through 100 k, plus the ESP32's PWM on GPIO10 through 10 k with 1 µF smoothing.
- **While the ESP32 is in reset:** GPIO10 is Hi-Z, so SPEED settles at the trimpot level. Set RV1 to the normal running speed.
- **When the firmware runs:** the PWM's 10 k path dominates the 100 k trimpot feed. The trimpot adds a small fixed offset, which the firmware should calibrate.
- **Tach:** FG gives tach pulses on GPIO12.
- **Direction:** DIR is tied low. Swap two motor wires to reverse.
- **First power-up:** the driver's registers reset to 0x00, so the firmware must write the EEPROM over I2C once. That means analog speed mode (`SpdCtrlMd = 0`) and the motor's start-up and closed-loop parameters, from TI's tuning guide SLOU477. Test with the pump on the bench before relying on it.

**Current sense:** a 5 mΩ 2512 shunt (RS1) sits on the driver's 24 V supply after fuse F2, read by an INA226 (U10, 0x40).
- **Inputs:** 10 R / 100 nF filter on IN+ and IN−.
- **Bus voltage:** VBUS is tied to the filtered IN− node, so the pump supply voltage is read too.

## ULN2803A channel map (12 V low-side, on the mains board)
The ULN2803 sits on the mains board's SELV strip.
- **Logic:** the ribbon carries 3.3 V logic, which it accepts directly.
- **Fail-safe:** its inputs have internal pull-downs, so an unplugged ribbon turns every channel off.
- **Flyback:** COM goes to the mains board's +12 V and clamps the relay coils.

| Ch | Driven by | Load | Ribbon pin |
|---|---|---|---|
| 1 | GPIO2 | 12 V relay coil, general-purpose outlet (10 A relay, T5A fuse) | 9 |
| 2 | GPIO39 | G3MB-202P DC12 SSR, skimmer | 10 |
| 3 | GPIO40 | 12 V relay coil, heater master (mechanical, so it can cut a heater whose SSR has failed shorted) | 8 |
| 4 | GPIO42 | G3MB-202P DC12 SSR, heater 1 | 6 |
| 5 | GPIO41 | G3MB-202P DC12 SSR, heater 2 | 4 |
| 6–8 | – | Spare (internal pull-downs hold them off) | – |

## Link to the mains board
- **J17 ↔ mains J1:** a 2×5 shrouded IDC header with a 10-way ribbon, logic only.
- **J18 ↔ mains J7:** a 2-pin 5.08 mm screw terminal carrying 12 V for the coils and SSR inputs, about 150 mA.

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | GND | 2 | – |
| 3 | GND | 4 | `HEAT_SSR2` |
| 5 | – | 6 | `HEAT_SSR1` |
| 7 | – | 8 | `HEAT_MASTER` |
| 9 | `GP_CMD` | 10 | `SKIMMER_CMD` |

**No mains sense:** the UPS reports power loss.

## Main board connectors
**Inputs:** top-entry JST XH sockets in one bank next to the ESP32.

| Ref | Function | Pins |
|---|---|---|
| J8 / J9 / J10 | DS18B20 heater 1 / heater 2 / ambient | 3V3, DQ, GND |
| J11 | Roller trigger float ("ROLLER FLT") | FLOAT_ROLLER, GND |
| J15 | ATO min float ("ATO MIN") | ATO_MIN, GND |
| J16 | ATO max float, overfill ("ATO MAX") | ATO_MAX, GND |
| J12 | Buttons (top-up, filter) | TOPUP, GND, FILTER, GND |
| J13 | Roller encoder (600 p/r, NPN open collector, 5–24 V; run at 5 V) | 5V, GND, A, B |
| J14 | Flow sensor | 5V, GND, SIG |

**Outputs and power:** 5.08 mm screw terminals, each beside the block it serves.

| Ref | Function | Pins |
|---|---|---|
| J1 | 24 V in from the UPS (fuse F1, reverse-polarity P-FET, TVS) | +24, GND |
| J2 | Pump motor | U, V, W |
| J4 | Roller motor | M2, M1 |
| J5 | ATO pump (12 V brushless) | 1 = +, 2 = − (marked on silk) |
| J17 / J18 | Mains board link | see above |
| J20 | USB-C (flash, serial, 5 V for bench work) | – |
| J21 | Spare IO | see above |

The mains connectors (L/N/PE in, plus 4 switched outputs) are on the mains board. See `../hardware/mains-board.md`.
