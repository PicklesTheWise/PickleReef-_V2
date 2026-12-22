# PickleReef V2 control board: power budget

> **Out of date.** This page was written for the old module-based controller: a DevKitC, XL4015/Mini560 buck modules and 5×20 mm fuses. The current control board uses a bare ESP32-S3-WROOM-1U, LM2596 bucks (U2 12 V, U3 5 V) and mini blade fuses (F1 10 A, F3/F4 2 A, F102–F104 4 A). See `hardware/gen/boards.py` and `io-budget.md`. Its 12 V and 5 V loads are still a fair guide; its parts and fuse ratings are not.

Values marked **MEASURE** are estimates. Replace them with clamp-meter or bench-supply readings before you fix the fuse and buck converter sizes.

## 24 V input (from the UPS, battery-backed)
| Consumer | Typical | Peak | Notes |
|---|---|---|---|
| Return pump driver (BLD-510B or MKS FOC) | **MEASURE** | **MEASURE** | Passed straight through on its own fuse |
| 12 V buck input | see below × 12/24 ÷ 0.88 | | |
| 5 V buck input | see below × 5/24 ÷ 0.85 | | |

## 12 V rail (VMOT)
| Consumer | Typical | Peak | Notes |
|---|---|---|---|
| Roller DC motor | **MEASURE** | **MEASURE** (stall) | Previously on the L298P at 6–12 V |
| ATO pump | **MEASURE** | **MEASURE** | |
| Relay coils ×2 on the mains board (Finder 40.31 12 V, about 0.4 W each) | 0–70 mA | 70 mA | Via J18 → mains J7, switched by the mains board ULN2803 |
| G3MB-202P SSR inputs ×3 on the mains board | about 30 mA | 30 mA | |
| Aux 12 V output | **MEASURE** | ≤ 200 mA | 2N7000 limit |
| **Rail total** | | | Size the buck at ≥ 1.5 × peak. An XL4015 module is rated 5 A. |

## 5 V rail
| Consumer | Typical | Peak |
|---|---|---|
| ESP32-S3-DevKitC-1 (WiFi) | 120 mA | 500 mA (TX bursts) |
| 74HCT125, pump-side 5 V signals | 5 mA | 20 mA |
| Encoder (if set to 5 V) | 20 mA | 20 mA |
| **Rail total** | about 150 mA | about 550 mA |

A Mini560 module (3 A) has plenty of headroom here.

## 3.3 V (DevKit LDO, about 500 mA available)
The INA226, DS18B20 ×3 and pull-ups together draw under 20 mA.

## Fuses (24 V side, 5×20 mm holders)
| Fuse | Rating |
|---|---|
| F1, main 24 V in | T(pump peak + 12 V buck input + 5 V buck input) × 1.25 |
| F2, pump branch | T(pump peak × 1.25), or the pump vendor's recommendation |
| F3, 12 V buck input | T2A to start; revise after measuring the motors |

## Mains side (240 V AC)
| Channel | Load | Fuse |
|---|---|---|
| Heater 1 (SSR) | 150 W, 0.63 A | T1A |
| Heater 2 (SSR) | 150 W, 0.63 A | T1A |
| Skimmer (relay) | **MEASURE** (expect < 1 A) | T2A |
| General purpose (relay) | up to 5 A | T5A |
| **Input** | sum ≤ 8 A | **T10A** |

The heater master relay carries both heaters (1.25 A). The SSR G3MB-202P is rated 2 A at 40 °C with no heatsink, so 0.63 A per heater is comfortable.

## UPS runtime check
Runtime (h) ≈ battery Wh × 0.8 ÷ (24 V × average 24 V current).

The mains loads (heaters, skimmer, GP) **do not draw on the UPS**. During a mains outage they are simply off, and the UPS reports the outage to the hub.
