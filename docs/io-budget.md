# PickleReef V2: IO budget and pin map

Two boards:
- **Control board** (`hardware/kicad/picklereef-control`, 210 × 106 mm, made and SMD-assembled by JLCPCB, 4 layers: inner layer 1 is a solid GND plane). It holds the ESP32-S3 module, input conditioning, the 24 V input, the 12 V and 5 V bucks, the roller/ATO motor drivers, and three brushless drive blocks (Gyre A, Gyre B, return pump) behind an I2C mux.
- **Mains board** (`hardware/kicad/picklereef-mains`, single-sided, milled). It handles 240 V switching only.

They're linked by a 10-way ribbon (control J17 ↔ mains J1) and a 12 V pair (control J18 ↔ mains J7).

The source of truth is `hardware/gen/boards.py` (`control_board()` for the control board). This page explains it.

**MCU:** ESP32-S3-WROOM-1U-N16R8, a bare module with 16 MB quad flash, 8 MB octal PSRAM (which uses GPIO35–37 internally, so those pins are not connected) and a U.FL socket for an external antenna. It's programmed over native USB on USB-C J20 (GPIO19/20).
- **3.3 V:** from an AMS1117-3.3 LDO, fed by the 5 V buck.
- **USB power:** USB VBUS also feeds the 5 V rail through an SS14 diode (D12), so the module can be flashed with no 24 V present.

**IO expander:** the slow local inputs (floats, buttons) and the three drive fault lines are on a TCA9555 16-bit I2C expander (U9, address 0x20). Its open-drain INT goes to GPIO7 (10 k pull-up), so any change, a drive fault included, interrupts the ESP32 at once. Everything fast or safety-related (PWM, tachs, encoder, flow, 1-Wire, the mains and motor outputs) stays on native GPIOs. Of the five ESP32 pins this frees, IO38 and IO47 now read the menu knob; IO45, IO46 and IO48 are on the spare header J21.

**I2C:** GPIO13/14 go to the expander U9 (0x20) and a TCA9546A 4-channel switch (U103, address 0x70), both on the upstream side with 4.7 k pull-ups. Each downstream channel has its own 4.7 k pull-ups. Firmware selects a channel before talking to the devices on it. U9 is on the upstream bus, so it answers whichever channel is selected: don't put another 0x20 device on the spare channel.

| Channel | Devices |
|---|---|
| 0 | Gyre A: MCF8316D U101 and INA226 U111 (0x40) |
| 1 | Gyre B: MCF8316D U102 and INA226 U112 (0x40) |
| 2 | Return pump: MCF8316D U104 and INA226 U113 (0x40) |
| 3 | Spare header J21 (`SDA_X` / `SCL_X`) |

Each MCF8316D sits alone on its channel with its INA226, so all three keep their default addresses and need no re-addressing.

## Pins with special roles
| GPIO | Role |
|---|---|
| 0 | BOOT strap. Only the BOOT button SW2 (10 k pull-up) is on it; holding it at reset enters download mode. |
| 3 | JTAG-source strap (only read if an eFuse is burnt). Used as the I2C switch's active-low RESET (`MUX_RST`, 10 k pull-up). |
| 45 | VDD_SPI strap. It must be low at reset, or the module selects 1.8 V flash and won't boot. It's only on the spare header J21. |
| 46 | Boot-mode strap. It must not be high while BOOT is held at reset (that combination is invalid). It's only on the spare header J21. |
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
| 16 | `ROLLER_DIR` | out | DRV8871 internal pull-down | Roller H-bridge U7 |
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
| 2 | `GP_CMD` | out | ULN2803 input pull-down (mains board) | Mains ribbon → ULN ch1, GP outlet relay |
| 39 | `SKIMMER_CMD` | out | ULN2803 input pull-down (mains board) | Mains ribbon → ULN ch2, skimmer SSR |
| 40 | `HEAT_MASTER` | out | **10 k pull-down** | Mains ribbon → ULN ch3, master relay |
| 42 | `HEAT_SSR1` | out | **10 k pull-down** | Mains ribbon → ULN ch4 |
| 41 | `HEAT_SSR2` | out | **10 k pull-down** | Mains ribbon → ULN ch5 |
| 38, 47 | `MENU_A` / `MENU_B` | in (quadrature) | module's 10 k to 3V3, then 1 k / 10 nF | Menu knob S1 / S2 (J12), PCNT x4. Both pins run at 3.3 V on the N16R8 (3.3 V VDD_SPI). |
| 48 | `SP_IO48` | – | – | Spare, on J21 |
| 46 | `SP_IO46` | – | – | Spare, on J21 (strap pin, not high while BOOT is held) |
| 45 | `SP_IO45` | – | – | Spare, on J21 (strap pin, keep low at reset) |

## IO expander U9 (TCA9555, I2C 0x20)
Every port powers up as an input with an internal 100 k pull-up. Leave them all as inputs. Each change on any input pulls INT (GPIO7) low.

| Port | Net | Pull-up | Goes to |
|---|---|---|---|
| P00 | `FLT_A` | 5.1 k to the drive's own AVDD | Gyre A MCF8316D nFAULT (low = fault) |
| P01 | `FLT_B` | 5.1 k to the drive's own AVDD | Gyre B MCF8316D nFAULT |
| P02 | `FLT_P` | 5.1 k to the drive's own AVDD | Return pump MCF8316D nFAULT |
| P03 | `ATO_MAX` | 10 k to 3V3, plus 1 k / 100 nF | Overfill float (J16). Open means tripped. **Hardware cut-off:** the same node drives the gate of Q6 (2N7002), which clamps the ATO driver's IN1 to GND whenever the float reads full or is unplugged. The pump stops even if the firmware hangs with `ATO_ON` high. |
| P04 | `ATO_MIN` | internal, plus 1 k / 100 nF | ATO low-level float (J15); starts a top-up |
| P05 | `FLOAT_ROLLER` | internal, plus 1 k / 100 nF | Roller trigger float (J11) |
| P06 | `FLOAT_SPARE` | internal, plus 1 k / 100 nF | Skimmer overflow float (J22), mounted at the level where the skimmer overflows. The firmware cuts the skimmer when it opens. |
| P07 | `MENU_SW` | internal, plus 1 k / 100 nF | Menu knob push switch (J12) |
| P10–P17 | – | internal | Unused |

**Drive faults:** each nFAULT pull-up comes from its own chip's 3.3 V AVDD, so a drive with no 24 V (blown fuse, supply off) reads as faulted. On USB power alone, all three read faulted. Check the drive's INA226 bus voltage to tell a dead supply from a real fault, then read the chip's fault status registers over its mux channel for the cause.

**Pulse counting:** the S3 has 4 PCNT units, but there are five pulse inputs (encoder, flow, three FG tachs). Use PCNT for the encoder (unit 0) and flow (unit 1), and either PCNT units 2–3 plus one MCPWM capture channel for the three tachs, or MCPWM capture for all three. The tachs are slow, so either way works.

## Spare IO header J21 (2×6, 2.54 mm)
Every pin is connected, and the pin names are on the silkscreen.

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | 3V3 | 2 | GND |
| 3 | 5V | 4 | GND |
| 5 | `SDA_X` (switch channel 3) | 6 | `SCL_X` (switch channel 3) |
| 7 | 3V3 | 8 | GND |
| 9 | GPIO48 | 10 | GPIO46 (strap) |
| 11 | GPIO45 (strap) | 12 | GND |

GPIO45 must stay low at reset. GPIO46 must not be high while BOOT is held at reset. Select switch channel 3 before talking to anything on `SDA_X` / `SCL_X`.

## Brushless drive blocks (Gyre A, Gyre B, return pump)
Three identical blocks along the bottom edge. Each one is a TI MCF8316D (VQFN-40, 7 × 5 mm, sensorless FOC, 8 A peak, 95 mΩ) driving its motor terminal (J103 / J104 / J105, U/V/W), sized for an 80 W pump at 24 V (3.3 A; fuse 7.5 A). The Gyres are 24 V, 5–52 W each (about 2.2 A); the return pump is a Jebao MDP-3500 (28 W) today.
- **Supply:** +24 V → 4 A mini blade fuse (F102 / F103 / F104) → 5 mΩ 2512 shunt (RS101–RS103) → VM. The INA226 on each shunt has a 10 R / 100 nF filter. VBUS is tied to IN−, so it reads the motor supply voltage too.
- **Speed and tach:** the firmware writes the speed into the chip over I2C, so the motors keep running through an ESP32 reset. The same speed goes out as PWM on SPEED through 1 k: the chip's fallback after its own power-up (100 k to GND holds it low while the ESP32 is in reset). FG returns through a 4.7 k pull-up and a 1 k / 1 nF filter.
- **Fault:** nFAULT lights the block's red LED (LED101–LED103) and goes to the IO expander (P00–P02), whose INT interrupts the ESP32 at once.
- **Tie-offs:** BRAKE, DRVOFF, EXT_WD and EXT_CLK are pulled low through 10 k.
- **Layout (datasheet 9.4.1):** the pin-pair caps sit on their pins. The motor current returns on its own power-ground net (`PGND_x`), which joins the board GND at one point through a net tie (NT101–NT103) at the bulk cap. Wide VM, PGND and phase copper is pre-laid.
- **First power-up:** the motor parameters must be written to each chip's EEPROM over I2C, using TI's MCF8316D tuning guide. Test each motor on the bench before relying on it.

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
- **J17 ↔ mains J1:** a 2×5 shrouded IDC header with a 10-way ribbon, logic only. Every pin that isn't a signal is a ground, so each signal wire has a ground return beside it.
- **J18 ↔ mains J7:** a 2-pin 5.08 mm screw terminal carrying 12 V for the coils and SSR inputs, about 150 mA.

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | GND | 2 | GND |
| 3 | GND | 4 | `HEAT_SSR2` |
| 5 | GND | 6 | `HEAT_SSR1` |
| 7 | GND | 8 | `HEAT_MASTER` |
| 9 | `GP_CMD` | 10 | `SKIMMER_CMD` |

**No mains sense:** the UPS reports power loss.

## Control board connectors
**Inputs:** top-entry JST XH sockets in one bank next to the ESP32.

| Ref | Function | Pins |
|---|---|---|
| J8 / J9 / J10 | DS18B20 heater 1 / heater 2 / ambient | 3V3, DQ, GND |
| J11 | Roller trigger float ("ROLLER FLT") | FLOAT_ROLLER, GND |
| J15 | ATO min float ("ATO MIN") | ATO_MIN, GND |
| J16 | ATO max float, overfill ("ATO MAX") | ATO_MAX, GND |
| J22 | Spare level float ("SPARE LVL") | FLOAT_SPARE, GND |
| J12 | Menu knob (push-button rotary encoder module), JST XH 5-way in the module's pin order | GND, S1 (`MENU_A`), S2 (`MENU_B`), KEY (`MENU_SW`), 3V3 (to the module's "5V" pin, so its pull-ups stay at 3.3 V) |
| J13 | Roller encoder (600 p/r, NPN open collector, 5–24 V; run at 5 V) | 5V, GND, A, B |
| J14 | Flow sensor | 5V, GND, SIG |

**Outputs and power:** 5.08 mm screw terminals, each beside the block it serves.

| Ref | Function | Pins |
|---|---|---|
| J1 | 24 V in from the UPS: 10 A mini blade fuse F1, reverse-polarity P-FET Q1 (with heatsink), P6KE36A TVS D1 (30.8 V stand-off, so it stays off while a lead-acid UPS charges at about 28.8 V) | +24, GND |
| J103 / J104 / J105 | Gyre A / Gyre B / return pump motors | U, V, W |
| J4 | Roller motor | 1 = M1 (right-hand screw), 2 = M2 |
| J5 | ATO pump (12 V brushless) | 1 = +, 2 = − (marked on silk) |
| J17 / J18 | Mains board link | see above |
| J20 | USB-C (flash, serial, 5 V for bench work) | – |
| J21 | Spare IO | see above |

**Fuses** (all mini blade, ATM, 32 V DC, rating on the silkscreen): F1 10 A board input, F3 2 A 12 V buck, F4 2 A 5 V buck, F102–F104 4 A drive blocks.

The mains connectors (L/N/PE in, plus 4 switched outputs) are on the mains board. See `../hardware/mains-board.md`.
