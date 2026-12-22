// HD44780 1602 LCD on a PCF8574 I2C backpack (P0 RS, P1 RW, P2 E, P3 backlight, P4..P7 D4..D7).
// The caller selects the mux channel first.
#pragma once
#include <Wire.h>

class Lcd1602 {
public:
    bool begin(TwoWire& wire, uint8_t addr);
    void print(uint8_t row, const char* text16);
    bool ok() const { return ok_; }

private:
    void command(uint8_t c);
    void data(uint8_t d);
    void send(uint8_t value, uint8_t rs);
    void nibble(uint8_t bits);
    void out(uint8_t bits);

    TwoWire* wire_ = nullptr;
    uint8_t addr_ = 0;
    bool ok_ = false;
};
