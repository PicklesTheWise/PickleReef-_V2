#include "lcd1602.h"

#include <Arduino.h>

namespace {
constexpr uint8_t RS = 0x01, EN = 0x04, BACKLIGHT = 0x08;
}

void Lcd1602::out(uint8_t bits) {
    wire_->beginTransmission(addr_);
    wire_->write(bits | BACKLIGHT);
    ok_ = wire_->endTransmission() == 0;
}

void Lcd1602::nibble(uint8_t bits) {   // bits: D7..D4 in the high half, RS in bit 0
    out(bits | EN);
    delayMicroseconds(1);
    out(bits);
    delayMicroseconds(50);
}

void Lcd1602::send(uint8_t value, uint8_t rs) {
    nibble((value & 0xF0) | rs);
    nibble(static_cast<uint8_t>(value << 4) | rs);
}

void Lcd1602::command(uint8_t c) { send(c, 0); }
void Lcd1602::data(uint8_t d) { send(d, RS); }

bool Lcd1602::begin(TwoWire& wire, uint8_t addr) {
    wire_ = &wire;
    addr_ = addr;
    delay(50);
    out(0);
    if (!ok_) return false;
    // 4-bit init sequence (HD44780 datasheet, figure 24)
    nibble(0x30);
    delay(5);
    nibble(0x30);
    delayMicroseconds(150);
    nibble(0x30);
    nibble(0x20);
    command(0x28);   // 4-bit, 2 lines, 5x8
    command(0x0C);   // display on, no cursor
    command(0x01);   // clear
    delay(2);
    command(0x06);   // left to right
    return ok_;
}

void Lcd1602::print(uint8_t row, const char* text16) {
    command(0x80 | (row ? 0x40 : 0x00));
    for (uint8_t i = 0; i < 16 && text16[i]; ++i) data(static_cast<uint8_t>(text16[i]));
}
