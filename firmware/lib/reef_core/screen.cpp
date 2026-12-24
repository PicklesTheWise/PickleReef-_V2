#include "screen.h"

namespace reef {

namespace {

// A memory-only 128 x 64 "display": U8g2 needs a size to lay out its buffer, and nothing else (no bus, no commands).
const u8x8_display_info_t kMemory128x64 = {
    /* chip_enable_level = */ 0,
    /* chip_disable_level = */ 1,
    /* post_chip_enable_wait_ns = */ 0,
    /* pre_chip_disable_wait_ns = */ 0,
    /* reset_pulse_width_ms = */ 0,
    /* post_reset_wait_ms = */ 0,
    /* sda_setup_time_ns = */ 0,
    /* sck_pulse_width_ns = */ 0,
    /* sck_clock_hz = */ 0,
    /* spi_mode = */ 0,
    /* i2c_bus_clock_100kHz = */ 4,
    /* data_setup_time_ns = */ 0,
    /* write_pulse_width_ns = */ 0,
    /* tile_width = */ kScreenW / 8,
    /* tile_height = */ kScreenH / 8,
    /* default_x_offset = */ 0,
    /* flipmode_x_offset = */ 0,
    /* pixel_width = */ kScreenW,
    /* pixel_height = */ kScreenH,
};

uint8_t memoryDisplay(u8x8_t* u8x8, uint8_t msg, uint8_t argInt, void* argPtr) {
    (void)argInt;
    (void)argPtr;
    if (msg == U8X8_MSG_DISPLAY_SETUP_MEMORY) u8x8_d_helper_display_setup_memory(u8x8, &kMemory128x64);
    return 1;   // every other message (init, power, contrast, tile transfers) has nothing to do
}

}  // namespace

Screen::Screen() {
    u8g2_SetupDisplay(&g_, memoryDisplay, u8x8_cad_empty, u8x8_dummy_cb, u8x8_dummy_cb);
    u8g2_SetupBuffer(&g_, buf_, kScreenH / 8, u8g2_ll_hvline_vertical_top_lsb, U8G2_R0);
    u8g2_SetFontMode(&g_, 1);   // transparent text: drawn over boxes and bars
    u8g2_ClearBuffer(&g_);
}

}  // namespace reef
