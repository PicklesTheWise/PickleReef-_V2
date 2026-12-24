// Control board pin map, from docs/io-table.md.
#pragma once
#include <cstdint>

namespace pins {

// ---- ESP32-S3 GPIO
constexpr uint8_t OW_HEATER2 = 1;    // DS18B20, J9
constexpr uint8_t SPARE_IO2 = 2;     // J21 pin 12 (free since the outlet relay moved to the expander)
constexpr uint8_t MUX_RST = 3;       // TCA9546A reset, active low
constexpr uint8_t ENC_A = 4;         // roller encoder
constexpr uint8_t ENC_B = 5;
constexpr uint8_t OW_AMBIENT = 6;    // DS18B20, J10
constexpr uint8_t EXP_INT = 7;       // TCA9555 interrupt, active low
constexpr uint8_t GYRE_B_TACH = 8;   // U102 FG
constexpr uint8_t GYRE_A_PWM = 9;    // U101 SPEED
constexpr uint8_t PUMP_PWM = 10;     // U104 SPEED
constexpr uint8_t GYRE_B_PWM = 11;   // U102 SPEED
constexpr uint8_t PUMP_TACH = 12;    // U104 FG
constexpr uint8_t I2C_SDA = 13;
constexpr uint8_t I2C_SCL = 14;
constexpr uint8_t ROLLER_PWM = 15;   // DRV8871 IN2
constexpr uint8_t SPARE_IO16 = 16;   // J21 pin 7 (free since the roller direction moved to the expander)
constexpr uint8_t STATUS_LED = 17;   // WS2812
constexpr uint8_t ATO_ON = 18;       // U8 IN1; Q6 forces it off when ATO_MAX trips
constexpr uint8_t PUMP_FLOW = 21;    // flow sensor, J14
constexpr uint8_t MENU_A = 38;       // menu encoder S1 (J12 pin 2)
constexpr uint8_t MENU_B = 47;       // menu encoder S2 (J12 pin 3)
constexpr uint8_t SKIMMER_CMD = 39;  // mains ULN2803 ch2
constexpr uint8_t HEAT_MASTER = 40;  // mains ULN2803 ch3
constexpr uint8_t HEAT_SSR2 = 41;    // mains ULN2803 ch5
constexpr uint8_t HEAT_SSR1 = 42;    // mains ULN2803 ch4
constexpr uint8_t OW_HEATER1 = 43;   // DS18B20, J8 (also U0TXD: the ROM boot log appears here at reset)
constexpr uint8_t GYRE_A_TACH = 44;  // U101 FG

// ---- I2C
constexpr uint8_t ADDR_EXPANDER = 0x20;   // TCA9555 U9
constexpr uint8_t ADDR_MUX = 0x70;        // TCA9546A U103
constexpr uint8_t ADDR_OLED = 0x3C;       // 2.42" SSD1309 OLED (0x3D if its address jumper is moved)
constexpr uint8_t MUX_CH_LCD = 3;         // J24 (display), also SDA_X / SCL_X on J21

// ---- TCA9555 port bits (P00..P07 = bits 0..7, P10..P17 = bits 8..15)
constexpr uint8_t EXP_FLT_A = 0;          // low = fault
constexpr uint8_t EXP_FLT_B = 1;
constexpr uint8_t EXP_FLT_P = 2;
constexpr uint8_t EXP_ATO_MAX = 3;        // high = tripped (float open)
constexpr uint8_t EXP_ATO_MIN = 4;
constexpr uint8_t EXP_FLOAT_ROLLER = 5;
constexpr uint8_t EXP_FLOAT_SKIMMER = 6;   // J22 ("SKIMMER FLT"): skimmer overflow float
constexpr uint8_t EXP_MENU_SW = 7;        // menu encoder push switch (J12 pin 4), low = pressed
// spare header J21 pins 13-16: P10..P13, left as inputs (100 k pull-up inside the chip) until something uses them
constexpr uint8_t EXP_SPARE_P10 = 8;      // J21 pin 13
constexpr uint8_t EXP_SPARE_P11 = 9;      // J21 pin 14
constexpr uint8_t EXP_SPARE_P12 = 10;     // J21 pin 15
constexpr uint8_t EXP_SPARE_P13 = 11;     // J21 pin 16
// outputs (the only two): slow, and harmless if one sticks, so they don't need a native pin. 10 k pull-downs (R104 /
// R105) hold them low while the chip's ports are still inputs (power-up, or the chip reset by a supply glitch).
constexpr uint8_t EXP_OUTLET = 12;        // P14: general-purpose outlet relay (GP_CMD, mains ULN2803 ch1)
constexpr uint8_t EXP_ROLLER_DIR = 13;
constexpr uint8_t EXP_MAINS_OK = 14;      // P16: MAINS_OK from the mains link (J17 pin 8), low = mains present there    // P15: DRV8871 IN1 (ROLLER_DIR); IN2 is the PWM on IO15
constexpr uint16_t EXP_OUTPUTS = (1u << EXP_OUTLET) | (1u << EXP_ROLLER_DIR);

// ---- float wiring: the pin level that means "active" (see Sensor in hal.h). Check against the floats fitted.
constexpr bool ATO_MIN_WET_LEVEL = false;     // float closes (pin low) when lifted by water
constexpr bool ROLLER_HIGH_LEVEL = false;     // float closes when water backs up
constexpr bool SKIMMER_HIGH_LEVEL = true;   // fail-safe, like ATO_MAX: float opens at the skimmer overflow level,
                                             // so a broken wire or unplugged float also cuts the skimmer

// ---- sensor scaling (to be confirmed)
constexpr float FLOW_PULSES_PER_LITRE = 450.0f;   // typical hall flow sensor (7.5 Hz per L/min)
constexpr int MENU_COUNTS_PER_DETENT = 4;       // x4 counts per click: 4 for a 20-click / 20-pulse EC11 (2 if it
                                                // moves two clicks per notch felt, 1 if it needs two notches per step)
constexpr bool MENU_REVERSED = false;           // true if clockwise steps the wrong way
constexpr float FG_PULSES_PER_REV = 1.0f;         // with FG_DIV = pole pairs the FG gives one pulse per revolution
// MCF8316D FG_DIV per drive (indexed by Motor: return pump, gyre A, gyre B): the motor's pole pairs, or 0 to leave the
// chip's own setting. Unknown until the motors are measured.
constexpr uint8_t DRIVE_FG_DIV[3] = {0, 0, 0};

}  // namespace pins
