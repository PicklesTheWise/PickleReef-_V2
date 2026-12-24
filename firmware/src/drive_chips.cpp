#include "drive_chips.h"

#include <Arduino.h>

#include "i2c_bus.h"
#include "mcf8316_regs.h"
#include "pins.h"

namespace {

uint8_t crc8(const uint8_t* data, size_t n, uint8_t crc = 0xFF) {   // x^8 + x^2 + x + 1, init 0xFF (6.6.2.6)
    for (size_t i = 0; i < n; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) crc = static_cast<uint8_t>(crc & 0x80 ? (crc << 1) ^ 0x07 : crc << 1);
    }
    return crc;
}

}  // namespace

// ---------------------------------------------------------------- MCF8316D

// Read with CRC: [addr+W] cw2 cw1 cw0, repeated start, [addr+R] data (LSB first) crc
bool Mcf8316::readAt(uint8_t addr, uint16_t reg, uint8_t len, uint32_t& value) {
    if (!bus.select(channel_)) return false;
    const uint32_t cw = mcf::CW_READ | mcf::CW_CRC | (len == 4 ? mcf::CW_DLEN32 : mcf::CW_DLEN16) | (reg & 0xFFF);
    uint8_t pkt[4 + 1 + 4] = {static_cast<uint8_t>(addr << 1), static_cast<uint8_t>(cw >> 16),
                              static_cast<uint8_t>(cw >> 8), static_cast<uint8_t>(cw), static_cast<uint8_t>(addr << 1 | 1)};
    TwoWire& w = bus.wire();
    w.beginTransmission(addr);
    w.write(pkt + 1, 3);
    if (w.endTransmission(false) != 0) return false;
    if (w.requestFrom(addr, static_cast<uint8_t>(len + 1)) != len + 1) return false;
    for (uint8_t i = 0; i < len; ++i) pkt[5 + i] = static_cast<uint8_t>(w.read());
    const uint8_t crc = static_cast<uint8_t>(w.read());
    if (crc8(pkt, 5 + len) != crc) return false;
    value = 0;
    for (uint8_t i = 0; i < len; ++i) value |= static_cast<uint32_t>(pkt[5 + i]) << (8 * i);
    return true;
}

bool Mcf8316::read(uint16_t reg, uint8_t len, uint32_t& value) {
    if (!addr_) return false;
    const bool ok = readAt(addr_, reg, len, value);
    bus.result(ok);
    return ok;
}

bool Mcf8316::read32(uint16_t reg, uint32_t& value) { return read(reg, 4, value); }

bool Mcf8316::read16(uint16_t reg, uint16_t& value) {
    uint32_t v = 0;
    if (!read(reg, 2, v)) return false;
    value = static_cast<uint16_t>(v);
    return true;
}

bool Mcf8316::write32(uint16_t reg, uint32_t value) {
    if (!addr_ || !bus.select(channel_)) return false;
    const uint32_t cw = mcf::CW_CRC | mcf::CW_DLEN32 | (reg & 0xFFF);
    uint8_t pkt[1 + 3 + 4] = {static_cast<uint8_t>(addr_ << 1), static_cast<uint8_t>(cw >> 16),
                              static_cast<uint8_t>(cw >> 8), static_cast<uint8_t>(cw)};
    for (int i = 0; i < 4; ++i) pkt[4 + i] = static_cast<uint8_t>(value >> (8 * i));
    TwoWire& w = bus.wire();
    w.beginTransmission(addr_);
    w.write(pkt + 1, sizeof pkt - 1);
    w.write(crc8(pkt, sizeof pkt));
    const bool ok = w.endTransmission() == 0;
    bus.result(ok);
    return ok;
}

bool Mcf8316::find() {
    addr_ = 0;
    if (!bus.select(channel_)) return false;
    TwoWire& w = bus.wire();
    for (uint8_t a = 0x01; a < 0x78; ++a) {
        // upstream devices answer on every channel; 0x40 is this channel's INA226
        if (a == pins::ADDR_EXPANDER || a == pins::ADDR_MUX || a == Ina226::kAddr) continue;
        w.beginTransmission(a);
        const uint8_t r = w.endTransmission();
        if (r == 2) continue;          // no device at this address
        if (r != 0) {                  // timeout or bus error: give up (50 ms each would add up past the watchdog)
            bus.result(false);
            return false;
        }
        uint32_t v;
        if (readAt(a, mcf::ALGO_STATUS, 4, v)) {   // a CRC-checked answer: it really is the MCF8316D
            addr_ = a;
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- INA226

bool Ina226::writeReg(uint8_t reg, uint16_t v) {
    if (!bus.select(channel_)) return false;
    TwoWire& w = bus.wire();
    w.beginTransmission(kAddr);
    w.write(reg);
    w.write(static_cast<uint8_t>(v >> 8));
    w.write(static_cast<uint8_t>(v));
    const bool ok = w.endTransmission() == 0;
    bus.result(ok);
    return ok;
}

bool Ina226::readReg(uint8_t reg, uint16_t& v) {
    if (!bus.select(channel_)) return false;
    TwoWire& w = bus.wire();
    w.beginTransmission(kAddr);
    w.write(reg);
    bool ok = w.endTransmission(false) == 0 && w.requestFrom(kAddr, static_cast<uint8_t>(2)) == 2;
    if (ok) {
        const uint8_t hi = static_cast<uint8_t>(w.read());
        v = static_cast<uint16_t>(hi << 8 | static_cast<uint8_t>(w.read()));
    }
    bus.result(ok);
    return ok;
}

bool Ina226::begin() {
    uint16_t id = 0;
    ok_ = readReg(0xFE, id) && id == 0x5449   // manufacturer ID "TI"
          && writeReg(0x00, 0x4527);            // AVG 16, 1.1 ms bus and shunt conversions, continuous
    return ok_;
}

bool Ina226::read(float& volts, float& amps) {
    uint16_t shunt = 0, vbus = 0;
    if (!readReg(0x01, shunt) || !readReg(0x02, vbus)) {
        ok_ = false;
        return false;
    }
    amps = static_cast<int16_t>(shunt) * 2.5e-6f / kShuntOhms;   // 2.5 uV per bit
    volts = vbus * 1.25e-3f;                                      // 1.25 mV per bit
    return true;
}
