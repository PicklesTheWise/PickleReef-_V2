// The control board's I2C: TCA9555 (0x20) and the TCA9546A mux (0x70) upstream; one drive block on each of mux
// channels 0-2 (MCF8316D + INA226 0x40), the LCD on channel 3. Every device behind the mux goes through select().
#pragma once
#include <Wire.h>

class I2cBus {
public:
    void begin();
    bool select(uint8_t channel);   // 0..3; cached
    void result(bool ok);           // report each transaction: three failures in a row reset the mux
    TwoWire& wire() { return Wire; }

private:
    void resetMux();
    int8_t channel_ = -1;
    uint8_t failures_ = 0;
};

extern I2cBus bus;
