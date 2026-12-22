#include "i2c_bus.h"

#include <Arduino.h>

#include "pins.h"

I2cBus bus;

void I2cBus::begin() {
    pinMode(pins::MUX_RST, OUTPUT);
    resetMux();
    Wire.begin(pins::I2C_SDA, pins::I2C_SCL, 100000);
    Wire.setTimeOut(50);   // the MCF8315C may stretch the clock for up to 5 ms
}

void I2cBus::resetMux() {
    digitalWrite(pins::MUX_RST, LOW);
    delayMicroseconds(10);
    digitalWrite(pins::MUX_RST, HIGH);
    channel_ = -1;   // reset deselects every channel
    failures_ = 0;
}

bool I2cBus::select(uint8_t channel) {
    if (channel_ == static_cast<int8_t>(channel)) return true;
    Wire.beginTransmission(pins::ADDR_MUX);
    Wire.write(static_cast<uint8_t>(1u << channel));
    const bool ok = Wire.endTransmission() == 0;
    result(ok);
    channel_ = ok ? static_cast<int8_t>(channel) : -1;
    return ok;
}

void I2cBus::result(bool ok) {
    if (ok) {
        failures_ = 0;
    } else if (++failures_ >= 3) {   // a device holding the bus on one channel: drop every channel
        resetMux();
    }
}
