# PickleReef V2 control board: power budget

This is for the current control board: a bare ESP32-S3-WROOM-1U, three MCF8316D brushless drives on 24 V (each sized for an 80 W pump), LM2596 bucks for 12 V (U2) and 5 V (U3), an AMS1117 for 3.3 V and mini blade fuses. Figures marked **MEASURE** are estimates from ratings. Replace them with clamp-meter or bench readings once the motors are running.

## 24 V input (from the UPS, battery-backed)
Through F1 (15 A), the reverse-polarity FET Q1 and the P6KE36A TVS.

| Consumer | Typical | Worst case | Notes |
|---|---|---|---|
| Gyre A (MCF8316D, F102 7.5 A) | 25 W | 52 W (2.2 A) | Maxspect rating 5–52 W; typical is a mid-speed pulse mode. Channel rated 80 W. **MEASURE** |
| Gyre B (MCF8316D, F103 7.5 A) | 25 W | 52 W (2.2 A) | As Gyre A. **MEASURE** |
| Return pump (MCF8316D, F104 7.5 A) | 28 W | 80 W (3.3 A) | Jebao MDP-3500 today (28 W, flat out). The channel takes up to an MDP-10000 class 80 W pump. **MEASURE** |
| Drive losses (3 × MCF8316D) | 1 W | 5 W | 95 mΩ is high + low side together, so about 48 mΩ (65 mΩ hot) in each phase's path; about 2.3 W in an 80 W channel (3 A rms per phase), which puts the die about 60 °C above the box air (RθJA 25.7 °C/W): roughly 100 °C, against a 145 °C warning and 175 °C shutdown |
| 12 V buck input (F3 2 A) | 15 W | 42 W | From the 12 V rail below, at 85–88 % |
| 5 V buck input (F4 2 A) | 2 W | 5 W | From the 5 V rail below, at about 80 % |
| **Total** | **about 100 W, 4.2 A** | **about 240 W, 10 A** (300 W, 12.5 A with three 80 W pumps) | The worst case needs every load at full at once |

- **F1 (15 A)** covers the worst case with margin, even with three 80 W pumps. The 24 V trunk (J1 → F1 → Q1 → the drive fuses) is laid twice, on B.Cu and In2.Cu, for 12.5 A.
- **Q1:** IRF4905, about 20 mΩ: about 2 W at 10 A, 3.1 W at 12.5 A. The 15 × 20 × 10 mm heatsink (about 20 °C/W) keeps it within about 40–60 °C of the air inside the box, well inside its 175 °C limit.
- **24 V connector:** the panel input is a 2-pin GX16 (left end of the rear wall), one pin for + and one for −, with at least 0.75 mm² cable to J1. Sellers list GX16-2 pins at **5–7 A** (no maker datasheet found), so it carries the typical 4.2 A easily but **not the 10 A worst case** (12.5 A with three 80 W pumps), and F1 (15 A) does not protect it. The worst case needs every load at full at once, so it may never be reached; if it is, or the return pump grows past about 45 W, the input needs a connector rated 15 A or more.

## 12 V rail (LM2596S-12, 3 A)
| Consumer | Typical | Worst case | Notes |
|---|---|---|---|
| Roller gearmotor (DRV8871 U7, R45 22k = 2.9 A limit) | 0.5 A | 2.9 A (stall, current-limited) | **MEASURE** running and stall current |
| ATO pump (DRV8871 U8, R46 47k = 1.4 A limit) | 0.4 A | 1.4 A (stall, current-limited) | 12 V 4.8 W brushless pump with its own controller |
| Mains board relay coils, 2 × Finder 40.31 12 V | 0–110 mA | 110 mA | Through the J17 / J1 Micro-Fit mains link to the mains ULN2803 |
| Mains board SSR inputs, 3 × G3MB-202P DC12 | 0–30 mA | 30 mA | |
| Mains board indicator LEDs D1–D6 | 12 mA | 12 mA | About 2 mA each |
| **Rail total** | **about 1.1 A** | **about 4.5 A if both motors stall** | |

The ATO limit was lowered from 2.9 A to 1.4 A (R46 47k) so the two motors together can't ask for much more than the buck's 3 A. If the roller's measured stall current is under 2 A, raising R45 to 33k (1.9 A) would keep the worst case inside 3 A as well. Until then the LM2596's own current limit protects it, and a stall would sag the 12 V rail (and the mains coils) rather than damage anything.

## 5 V rail (LM2596S-5.0, 3 A)
| Consumer | Typical | Peak |
|---|---|---|
| ESP32-S3 module via the AMS1117 (Wi-Fi) | 120 mA | 500 mA (transmit bursts) |
| WS2812 status LED (through D13) | 5 mA | 60 mA (full white) |
| Roller encoder (600 p/r, 5 V) | 20 mA | 30 mA |
| Flow sensor | 10 mA | 15 mA |
| **Rail total** | **about 160 mA** | **about 610 mA** |

## 3.3 V (AMS1117-3.3, from 5 V)
The ESP32 module, TCA9555, TCA9546A, three INA226s, three DS18B20s, the menu knob, the 2.42" OLED (about 25 mA showing text, 120 mA all white) and pull-ups. Peak about 650 mA with Wi-Fi transmitting and a bright screen, so the AMS1117 dissipates up to about 1.1 W (1.7 V × 0.65 A); typical is well under half that.

## Heat inside the control box
| Source | Typical | Worst case |
|---|---|---|
| MCF8316D drives | 1 W | 5 W |
| LM2596S-12 | 1.8 W | 5 W |
| LM2596S-5.0, AMS1117 | 0.7 W | 1.5 W |
| Q1, shunts, DRV8871s | 0.4 W | 1.6 W |
| **Total** | **about 4 W** | **about 13 W** |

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
- **Output:** 24 V DC, at least 250 W (10.5 A) to cover today's worst case; 300 W (12.5 A) for an 80 W return pump with both Gyres at full.
- **Runtime (h)** ≈ battery Wh × 0.8 ÷ average load W. For example, two 12 V 9 Ah lead-acid batteries in series (216 Wh) at a typical 105 W give about 1.6 h.
- **Voltage:** a lead-acid UPS charging at 28.8 V is inside the TVS stand-off (30.8 V) and the MCF8316D's 35 V operating limit.
