# PickleReef V2: IO table (control board)

Every ESP32-S3 pin and every IO expander port, in one place, for writing the firmware pin map. It was taken from the built netlist of `hardware/kicad/picklereef-control` (commit 0317315). The reasoning behind each choice is in [io-budget.md](io-budget.md).

- **Module:** ESP32-S3-WROOM-1U-N16R8 (U1).
- **Expander:** TCA9555 (U9, I2C 0x20).
- **Pin column:** the module or chip pad number.

## ESP32-S3 GPIOs

| GPIO | Pin | Net | Function | Dir | Use (peripheral) | Goes to | At the pin |
|---|---|---|---|---|---|---|---|
| 0 | 27 | `BOOT` | BOOT button | in | GPIO | SW2 | 10 k pull-up (R50). **Strap:** held low at reset = download mode |
| 1 | 39 | `OW2` | DS18B20 heater 2 | 1-Wire | GPIO / RMT | J9 pin 2 | 4.7 k pull-up (R16) |
| 2 | 38 | `GP_CMD` | General-purpose outlet relay | out | GPIO | J17 pin 9 → mains ULN2803 ch1 | ULN input pull-down (mains board) |
| 3 | 15 | `MUX_RST` | I2C mux reset (active low) | out | GPIO, open-drain or push-pull | U103 RESET | 10 k pull-up (R102). Strap only if the JTAG eFuse is burnt |
| 4 | 4 | `ENC_A` | Roller encoder A | in | PCNT unit 0 | J13 pin 3 | 10 k pull-up (R12) |
| 5 | 5 | `ENC_B` | Roller encoder B | in | PCNT unit 0 | J13 pin 4 | 10 k pull-up (R13) |
| 6 | 6 | `OW3` | DS18B20 ambient | 1-Wire | GPIO / RMT | J10 pin 2 | 4.7 k pull-up (R17) |
| 7 | 7 | `EXP_INT` | IO expander interrupt | in | GPIO, falling-edge interrupt | U9 INT | 10 k pull-up (R103) |
| 8 | 12 | `SP_IO8` | Gyre B tach (FG) | in | MCPWM capture or PCNT | U102 FG | 1 k / 1 nF (R136, C138), 4.7 k pull-up |
| 9 | 17 | `SP_IO9` | Gyre A speed | PWM out | LEDC | U101 SPEED | 1 k series (R117), 100 k pull-down |
| 10 | 18 | `PUMP_PWM` | Return pump speed | PWM out | LEDC | U104 SPEED | 1 k series (R157), 100 k pull-down |
| 11 | 19 | `SP_IO11` | Gyre B speed | PWM out | LEDC | U102 SPEED | 1 k series (R137), 100 k pull-down |
| 12 | 20 | `PUMP_TACH` | Return pump tach (FG) | in | MCPWM capture or PCNT | U104 FG | 1 k / 1 nF (R156, C158), 4.7 k pull-up |
| 13 | 21 | `I2C_SDA` | I2C data | I2C | I2C0 | U9, U103 | 4.7 k pull-up (R2) |
| 14 | 22 | `I2C_SCL` | I2C clock | I2C | I2C0 | U9, U103 | 4.7 k pull-up (R3) |
| 15 | 8 | `ROLLER_PWM` | Roller motor PWM | PWM out | LEDC | U7 IN2 | DRV8871 internal pull-down |
| 16 | 9 | `ROLLER_DIR` | Roller motor direction | out | GPIO | U7 IN1 | DRV8871 internal pull-down |
| 17 | 10 | `STATUS_LED` | Status RGB LED | out | RMT (WS2812) | LED1 DIN | 100 R series (R55) |
| 18 | 11 | `ATO_ON` | ATO pump on | out | GPIO (no PWM) | U8 IN1 | 1 k series (R56). Q6 forces it off when `ATO_MAX` trips |
| 19 | 13 | `USB_DM` | USB D− | USB | native USB | J20, or J23 to the panel USB-C | 22 R, ESD (U12) |
| 20 | 14 | `USB_DP` | USB D+ | USB | native USB | J20, or J23 to the panel USB-C | 22 R, ESD (U12) |
| 21 | 23 | `PUMP_FLOW` | Flow sensor | in | PCNT unit 1 | J14 pin 3 | 2.2 k pull-up to 5 V (R40), then a 10 k / 20 k divider and 1 nF (R41, R42, C13) |
| 35–37 | 28–30 | – | Not connected | – | – | – | Used inside the module by the octal PSRAM |
| 38 | 31 | `MENU_A` | Menu knob S1 | in | PCNT (x4 quadrature) | J12 pin 2 | module's 10 k pull-up to 3V3, internal pull-up; 1 k / 10 nF (R24, C9) |
| 39 | 32 | `SKIMMER_CMD` | Skimmer SSR | out | GPIO | J17 pin 10 → mains ULN2803 ch2 | ULN input pull-down (mains board) |
| 40 | 33 | `HEAT_MASTER` | Heater master relay | out | GPIO | J17 pin 8 → mains ULN2803 ch3 | 10 k pull-down (R6) |
| 41 | 34 | `HEAT_SSR2` | Heater 2 SSR | out | GPIO | J17 pin 4 → mains ULN2803 ch5 | 10 k pull-down (R5) |
| 42 | 35 | `HEAT_SSR1` | Heater 1 SSR | out | GPIO | J17 pin 6 → mains ULN2803 ch4 | 10 k pull-down (R4) |
| 43 | 37 | `OW1` | DS18B20 heater 1 | 1-Wire | GPIO / RMT | J8 pin 2 | 4.7 k pull-up (R15). UART0 TX: the ROM boot log appears here at reset |
| 44 | 36 | `SP_IO44` | Gyre A tach (FG) | in | MCPWM capture or PCNT | U101 FG | 1 k / 1 nF (R116, C118), 4.7 k pull-up |
| 45 | 26 | `SP_IO45` | Spare | – | – | J21 pin 11 | **Strap:** must be low at reset (VDD_SPI) |
| 46 | 16 | `SP_IO46` | Spare | – | – | J21 pin 10 | **Strap:** must not be high while BOOT is held |
| 47 | 24 | `MENU_B` | Menu knob S2 | in | PCNT (x4 quadrature) | J12 pin 3 | module's 10 k pull-up to 3V3, internal pull-up; 1 k / 10 nF (R28, C26) |
| 48 | 25 | `SP_IO48` | Spare | – | – | J21 pin 9 | – |
| EN | 3 | `EN` | Reset | in | – | SW1 | 10 k pull-up, 1 µF (R49, C32) |

**Pulse inputs:** there are five (encoder, flow and three tachs) but only four PCNT units. Use PCNT for the encoder and flow. Read the three tachs with MCPWM capture, or put two of them on the remaining PCNT units.

## IO expander U9 (TCA9555, I2C 0x20)

Leave every port as an input. That's the power-on default, with an internal 100 k pull-up on each port. Any change pulls `EXP_INT` (GPIO7) low; reading the input ports (registers 0 and 1) clears it.

| Port | Pin | Net | Function | Active | Goes to | At the pin |
|---|---|---|---|---|---|---|
| P00 | 4 | `FLT_A` | Gyre A fault | low | U101 nFAULT, LED101 | 5.1 k pull-up to U101's own AVDD |
| P01 | 5 | `FLT_B` | Gyre B fault | low | U102 nFAULT, LED102 | 5.1 k pull-up to U102's own AVDD |
| P02 | 6 | `FLT_P` | Return pump fault | low | U104 nFAULT, LED103 | 5.1 k pull-up to U104's own AVDD |
| P03 | 7 | `ATO_MAX` | Overfill float | high = tripped (open) | J16 pin 1, Q6 gate | 10 k pull-up (R26), 1 k / 100 nF (R23, C8) |
| P04 | 8 | `ATO_MIN` | ATO low-level float | per float wiring | J15 pin 1 | 1 k / 100 nF (R22, C7) |
| P05 | 9 | `FLOAT_ROLLER` | Roller trigger float | per float wiring | J11 pin 1 | 1 k / 100 nF (R21, C6) |
| P06 | 10 | `FLOAT_SPARE` | Skimmer overflow float: cuts the skimmer (firmware) | high = tripped (float open, fail-safe) | J22 pin 1 | 1 k / 100 nF (R27, C19) |
| P07 | 11 | `MENU_SW` | Menu knob push switch | low | J12 pin 4 | 1 k / 100 nF (R25, C10) |
| P10–P17 | 13–20 | – | Unused | – | – | Internal pull-up only |

**Drive faults:** a drive with no 24 V reads as faulted, because its fault pull-up runs from the chip's own supply. On USB power alone, all three read faulted. Check that drive's INA226 bus voltage before treating a fault as real.

## I2C map

| Address | Device | Where |
|---|---|---|
| 0x20 | TCA9555 IO expander (U9) | Main bus (always visible) |
| 0x70 | TCA9546A mux (U103) | Main bus (always visible) |
| 0x40 | INA226 (U111 / U112 / U113) | Mux channel 0 / 1 / 2 |
| EEPROM-set | MCF8315C (U101 / U102 / U104) | Mux channel 0 / 1 / 2 |
| – | Spare header J21 (`SDA_X` / `SCL_X`) | Mux channel 3 |

Open only one mux channel at a time: all three drive channels use the same addresses.
