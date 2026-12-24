#include "oled.h"

#include <Arduino.h>

namespace {

constexpr uint32_t kFastHz = 400000, kBusHz = 100000;   // the display alone gets 400 kHz (see show)
constexpr uint8_t kBright = 0xCF, kDim = 0x10;
constexpr int kWidth = 128, kPages = 8;

Oled* gOled = nullptr;   // one display; U8g2's C callbacks reach it through here

uint8_t byteCb(u8x8_t* u8x8, uint8_t msg, uint8_t argInt, void* argPtr) {
    Oled& o = *gOled;
    switch (msg) {
        case U8X8_MSG_BYTE_INIT:
        case U8X8_MSG_BYTE_SET_DC:
            break;
        case U8X8_MSG_BYTE_START_TRANSFER:
            o.wire_->beginTransmission(o.addr_);
            break;
        case U8X8_MSG_BYTE_SEND:   // U8g2 sends at most 32 bytes per transfer: well inside Wire's buffer
            o.wire_->write(static_cast<const uint8_t*>(argPtr), argInt);
            break;
        case U8X8_MSG_BYTE_END_TRANSFER:
            if (o.wire_->endTransmission() != 0) o.ok_ = false;
            break;
        default:
            return 0;
    }
    (void)u8x8;
    return 1;
}

uint8_t gpioCb(u8x8_t* u8x8, uint8_t msg, uint8_t argInt, void* argPtr) {
    (void)u8x8;
    (void)argPtr;
    switch (msg) {
        case U8X8_MSG_DELAY_MILLI: delay(argInt); break;
        case U8X8_MSG_DELAY_10MICRO: delayMicroseconds(10u * argInt); break;
        case U8X8_MSG_DELAY_100NANO: delayMicroseconds(1); break;
        default: break;   // no reset or chip-select pins: the module's own RC reset, I2C only
    }
    return 1;
}

}  // namespace

bool Oled::begin(TwoWire& wire, uint8_t addr) {
    wire_ = &wire;
    addr_ = addr;
    gOled = this;
    wire.beginTransmission(addr);
    ok_ = wire.endTransmission() == 0;   // nothing plugged in: try again later (Esp32Hal::poll)
    if (!ok_) return false;
    u8g2_Setup_ssd1309_i2c_128x64_noname0_f(&u8g2_, U8G2_R0, byteCb, gpioCb);
    u8g2_InitDisplay(&u8g2_);   // ends in power save
    u8g2_SetContrast(&u8g2_, dimmed_ ? kDim : kBright);
    u8g2_ClearBuffer(&u8g2_);   // the buffer is what the panel shows: show() compares against it
    wire.setClock(kFastHz);
    u8g2_SendBuffer(&u8g2_);
    u8g2_SetPowerSave(&u8g2_, 0);
    wire.setClock(kBusHz);
    return ok_;
}

void Oled::show(const uint8_t* frame) {
    if (!ok_) return;
    uint8_t* buf = u8g2_GetBufferPtr(&u8g2_);   // 8 pages x 128 columns: the same layout as the frame
    // 400 kHz for the display only: with channel 3 selected the drive chips are cut off by the mux, and the expander
    // and mux themselves are 400 kHz parts. Back to 100 kHz for everything else.
    wire_->setClock(kFastHz);
    for (uint8_t page = 0; page < kPages && ok_; ++page) {
        const uint8_t* src = frame + page * kWidth;
        uint8_t* dst = buf + page * kWidth;
        int first = -1, last = -1;
        for (int t = 0; t < kWidth / 8; ++t) {
            if (memcmp(src + t * 8, dst + t * 8, 8) != 0) {
                if (first < 0) first = t;
                last = t;
            }
        }
        if (first < 0) continue;
        memcpy(dst + first * 8, src + first * 8, (last - first + 1) * 8);
        u8g2_UpdateDisplayArea(&u8g2_, first, page, last - first + 1, 1);
    }
    wire_->setClock(kBusHz);
}

void Oled::dim(bool on) {
    if (!ok_ || on == dimmed_) return;
    dimmed_ = on;
    u8g2_SetContrast(&u8g2_, on ? kDim : kBright);
}
