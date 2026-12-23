# PickleReef V2 control board: power budget

This is for the current control board: a bare ESP32-S3-WROOM-1U, three MCF8315C brushless drives on 24 V, LM2596 bucks for 12 V (U2) and 5 V (U3), an AMS1117 for 3.3 V and mini blade fuses. Figures marked **MEASURE** are estimates from ratings. Replace them with clamp-meter or bench readings once the motors are running.

## 24 V input (from the UPS, battery-backed)
Through F1 (10 A), the reverse-polarity FET Q1 and the P6KE36A TVS.

| Consumer | Typical | Worst case | Notes |
|---|---|---|---|
| Gyre A (MCF8315C, F102 4 A) | 25 W | 52 W (2.2 A) | Maxspect rating 5–52 W; typical is a mid-speed pulse mode. **MEASURE** |
| Gyre B (MCF8315C, F103 4 A) | 25 W | 52 W (2.2 A) | As Gyre A. **MEASURE** |
| Return pump (MCF8315C, F104 4 A) | 35 W | 40 W (1.7 A) | DCP-5000 class. **MEASURE** |
| Drive losses (3 × MCF8315C) | 2.5 W | 4 W | About 240 mΩ high + low side, plus switching |
| 12 V buck input (F3 2 A) | 15 W | 42 W | From the 12 V rail below, at 85–88 % |
| 5 V buck input (F4 2 A) | 2 W | 5 W | From the 5 V rail below, at about 80 % |
| **Total** | **about 105 W, 4.4 A** | **about 195 W, 8.1 A** | The worst case needs every load at full at once |

- **F1 (10 A)** covers the worst case with margin.
- **Q1:** IRF4905, about 20 mΩ, so about 1.3 W at 8 A. The 15 × 20 × 10 mm heatsink keeps it within about 30 °C of the air inside the box.
- **24 V connector:** the panel input is a 4-pin GX16, whose pins are rated about 5 A each. Wire two pins for + and two for −, with at least 0.75 mm² cable.

## 12 V rail (LM2596S-12, 3 A)
| Consumer | Typical | Worst case | Notes |
|---|---|---|---|
| Roller gearmotor (DRV8871 U7, R45 22k = 2.9 A limit) | 0.5 A | 2.9 A (stall, current-limited) | **MEASURE** running and stall current |
| ATO pump (DRV8871 U8, R46 47k = 1.4 A limit) | 0.4 A | 1.4 A (stall, current-limited) | 12 V 4.8 W brushless pump with its own controller |
| Mains board relay coils, 2 × Finder 40.31 12 V | 0–110 mA | 110 mA | Through J18 to mains J7 and the mains ULN2803 |
| Mains board SSR inputs, 3 × G3MB-202P DC12 | 0–30 mA | 30 mA | |
| Mains board indicator LEDs D1–D6 | 12 mA | 12 mA | About 2 mA each |
| **Rail total** | **about 1.1 A** | **about 4.5 A if both motors stall** | |

The ATO limit was lowered from 2.9 A to 1.4 A (R46 47k) so the two motors together can't ask for much more than the buck's 3 A. If the roller's measured stall current is under 2 A, raising R45 to 33k (1.9 A) would keep the worst case inside 3 A as well. Until then the LM2596's own current limit protects it, and a stall would sag the 12 V rail (and the mains coils) rather than damage anything.

## 5 V rail (LM2596S-5.0, 3 A)
| Consumer | Typical | Peak |
|---|---|---|
| ESP32-S3 module via the AMS1117 (Wi-Fi) | 120 mA | 500 mA (transmit bursts) |
| 1602 LCD with backlight, PCF8574 backpack | 40 mA | 120 mA |
| WS2812 status LED (through D13) | 5 mA | 60 mA (full white) |
| Roller encoder (600 p/r, 5 V) | 20 mA | 30 mA |
| Flow sensor | 10 mA | 15 mA |
| **Rail total** | **about 200 mA** | **about 730 mA** |

## 3.3 V (AMS1117-3.3, from 5 V)
The ESP32 module, TCA9555, TCA9546A, three INA226s, three DS18B20s, the menu knob and pull-ups. Peak about 550 mA with Wi-Fi transmitting, so the AMS1117 dissipates up to about 0.9 W (1.7 V × 0.55 A).

## Heat inside the control box
| Source | Typical | Worst case |
|---|---|---|
| MCF8315C drives | 2.5 W | 4 W |
| LM2596S-12 | 1.8 W | 5 W |
| LM2596S-5.0, AMS1117 | 0.7 W | 1.5 W |
| Q1, shunts, DRV8871s | 0.4 W | 1.6 W |
| **Total** | **about 5.5 W** | **about 12 W** |

The case lid has vent slots over the drives and bucks, with matching inlet slots in the floor, so warm air leaves by convection. In a closed rack, leave the 1U space above the case free.

## Mains side (240 V AC, mains board)
| Channel | Load | Fuse |
|---|---|---|
| Heater 1 (SSR) | 150 W, 0.63 A | T1A |
| Heater 2 (SSR) | 150 W, 0.63 A | T1A |
| Skimmer (SSR) | **MEASURE** (expect < 1 A) | T2A |
| General purpose (relay) | up to 5 A | T5A |
| **Input** | sum ≤ 8 A | **T10A** |

The heater master relay carries both heaters (1.25 A). The G3MB-202P is rated 2 A at 40 °C with no heatsink, so 0.63 A per heater is comfortable.

The mains loads (heaters, skimmer, GP) **do not draw on the UPS**. During a mains outage they are simply off, and the UPS reports the outage to the hub.

## UPS sizing
- **Output:** 24 V DC, at least 200 W (8.5 A) to cover the worst case, or about 150 W if the Gyres are never both at full power.
- **Runtime (h)** ≈ battery Wh × 0.8 ÷ average load W. For example, two 12 V 9 Ah lead-acid batteries in series (216 Wh) at a typical 105 W give about 1.6 h.
- **Voltage:** a lead-acid UPS charging at 28.8 V is inside the TVS stand-off (30.8 V) and the MCF8315C's 35 V operating limit.
