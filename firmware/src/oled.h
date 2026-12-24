// 2.42" 128 x 64 OLED (SSD1309, I2C) on J24, mux channel 3, driven with U8g2.
//
// The UI (lib/reef_core/ui.cpp) draws whole frames on its own canvas (lib/reef_core/screen.h); show() copies one in
// and sends only what changed: for each 8-pixel band of rows, the run of 8 x 8 tiles from the first changed tile to
// the last. A full new screen is 1 KB, about 25 ms at 400 kHz; a live value ticking over is a few tiles.
// The I2C goes through our own byte callback, so U8g2 never re-initialises Wire (its own HW I2C would call
// Wire.begin() on the board's default pins, which here are the gyre PWM and tach lines).
#pragma once
#include <Wire.h>
#include <U8g2lib.h>

class Oled {
public:
    bool begin(TwoWire& wire, uint8_t addr);   // the caller selects the mux channel first; leaves the screen blank
    void show(const uint8_t* frame);           // 1024 bytes in the SSD1309's own page layout (screen.h)
    void dim(bool on);                         // lower brightness after a long idle (OLED pixels age with use)
    bool ok() const { return ok_; }
    bool dimmed() const { return dimmed_; }

    // U8g2 byte callback state (public for the C callback)
    TwoWire* wire_ = nullptr;
    uint8_t addr_ = 0;
    bool ok_ = false;

private:
    u8g2_t u8g2_{};
    bool dimmed_ = false;
};
