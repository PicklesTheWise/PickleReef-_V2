// MCF8315C motor drive and INA226 supply monitor, each alone on its mux channel.
#pragma once
#include <cstdint>

class Mcf8315 {
public:
    explicit Mcf8315(uint8_t channel) : channel_(channel) {}
    bool find();                                   // scan the channel; the datasheet gives no default address
    bool present() const { return addr_ != 0; }
    uint8_t address() const { return addr_; }
    void lost() { addr_ = 0; }
    bool read32(uint16_t reg, uint32_t& value);
    bool read16(uint16_t reg, uint16_t& value);
    bool write32(uint16_t reg, uint32_t value);

private:
    bool read(uint16_t reg, uint8_t len, uint32_t& value);
    bool readAt(uint8_t addr, uint16_t reg, uint8_t len, uint32_t& value);
    uint8_t channel_;
    uint8_t addr_ = 0;
};

class Ina226 {
public:
    static constexpr uint8_t kAddr = 0x40;
    static constexpr float kShuntOhms = 0.005f;   // RS101-RS103
    explicit Ina226(uint8_t channel) : channel_(channel) {}
    bool begin();                                  // averaging 16, continuous shunt + bus
    bool read(float& volts, float& amps);
    bool present() const { return ok_; }

private:
    bool readReg(uint8_t reg, uint16_t& v);
    bool writeReg(uint8_t reg, uint16_t v);
    uint8_t channel_;
    bool ok_ = false;
};
