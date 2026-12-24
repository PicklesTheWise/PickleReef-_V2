// The 128 x 64 screen the UI draws on: a U8g2 canvas with no display behind it. The finished frame goes to
// Hal::display(), which sends it to the OLED (ESP32) or draws it in the console (simulator), so both show exactly the
// same pixels.
//
// Frame layout (the SSD1309's own): 8 pages of 128 bytes, page p = rows 8p..8p+7, byte p * 128 + x is column x with
// bit 0 the top row of the page.
#pragma once
#include <cstdint>

#include "clib/u8g2.h"

namespace reef {

constexpr int kScreenW = 128, kScreenH = 64;
constexpr int kFrameBytes = kScreenW * kScreenH / 8;

class Screen {
public:
    Screen();
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;
    u8g2_t* g() { return &g_; }
    const uint8_t* frame() const { return buf_; }
    void clear() { u8g2_ClearBuffer(&g_); }

private:
    u8g2_t g_{};
    uint8_t buf_[kFrameBytes] = {};
};

}  // namespace reef
