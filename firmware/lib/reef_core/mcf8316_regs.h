// TI MCF8316D register facts (datasheet SLLSFX9A, sections 7.6 and 8-9), shared by the ESP32 driver and the core.
#pragma once
#include <cstdint>

namespace mcf {

// I2C control word: OP_R/W bit 23, CRC_EN bit 22, DLEN bits 21-20 (0 = 16 bit, 1 = 32 bit, 2 = 64 bit),
// MEM_SEC and MEM_PAGE 0, MEM_ADDR bits 11-0. Data is sent LSB first. CRC-8: poly 0x07, init 0xFF.
constexpr uint32_t CW_READ = 1ul << 23;
constexpr uint32_t CW_CRC = 1ul << 22;
constexpr uint32_t CW_DLEN16 = 0ul << 20;
constexpr uint32_t CW_DLEN32 = 1ul << 20;

// EEPROM shadow registers (section 8): 0x80..0xAE, 32 bit, address steps of 2
constexpr uint16_t ISD_CONFIG = 0x80, REV_DRIVE_CONFIG = 0x82, MOTOR_STARTUP1 = 0x84, MOTOR_STARTUP2 = 0x86;
constexpr uint16_t CLOSED_LOOP1 = 0x88, CLOSED_LOOP2 = 0x8A, CLOSED_LOOP3 = 0x8C, CLOSED_LOOP4 = 0x8E;
constexpr uint16_t FAULT_CONFIG1 = 0x90, FAULT_CONFIG2 = 0x92, SPEED_PROFILES1 = 0x94;   // ..0x9E
constexpr uint16_t INT_ALGO_1 = 0xA0, INT_ALGO_2 = 0xA2, PIN_CONFIG = 0xA4, DEVICE_CONFIG1 = 0xA6;
constexpr uint16_t DEVICE_CONFIG2 = 0xA8, PERI_CONFIG1 = 0xAA, GD_CONFIG1 = 0xAC, GD_CONFIG2 = 0xAE;
constexpr uint16_t SHADOW_FIRST = 0x80, SHADOW_LAST = 0xAE;

// RAM registers (section 9)
constexpr uint16_t GATE_DRIVER_FAULT_STATUS = 0xE0, CONTROLLER_FAULT_STATUS = 0xE2;
constexpr uint16_t ALGO_STATUS = 0xE4, MTR_PARAMS = 0xE6, ALGO_STATUS_MPET = 0xE8, ALGO_CTRL1 = 0xEA;
constexpr uint16_t ALGO_DEBUG1 = 0xEC, ALGO_DEBUG2 = 0xEE;
constexpr uint16_t ALGORITHM_STATE = 0x18E;   // 16 bit (0x190 on the MCF8315C)
constexpr uint16_t VM_VOLTAGE = 0x47C;        // volts = value * 60 / 2^27

// ALGO_CTRL1 commands (section 7.6.1)
constexpr uint32_t CMD_EEPROM_WRITE = 0x8A500000;   // EEPROM_WRT + access key 0xA5; wait 300 ms
constexpr uint32_t CMD_EEPROM_READ = 0x40000000;    // EEPROM -> shadow; wait 100 ms
constexpr uint32_t CMD_CLEAR_FAULTS = 0x20000000;   // CLR_FLT

// CLOSED_LOOP1: FG_DIV bits 11-8 (n = divide by n, for a 2n-pole motor: one FG pulse per revolution)
constexpr uint32_t FG_DIV_SHIFT = 8, FG_DIV_MASK = 0xFul << 8;

// ALGO_DEBUG1 (write only, RAM): OVERRIDE bit 31 takes the speed from DIGITAL_SPEED_CTRL (bits 30-16,
// 0..32767 = 0..100 %) instead of the SPEED pin. A chip power-up clears it, and the chip then follows the SPEED pin
// (PWM, see the profile) again, which the ESP32 keeps at the same speed. So an ESP32 reset leaves the motor running
// at its last speed, and a chip reset falls back to the pin without stopping.
constexpr uint32_t SPEED_OVERRIDE = 1ul << 31;
constexpr uint32_t DIGITAL_SPEED_SHIFT = 16, DIGITAL_SPEED_MAX = 32767;

// The reliability profile: fields the firmware holds in every chip's shadow registers (and `save` puts in its EEPROM).
// One entry per register; mask = the fields it owns, value = what they must hold. Anything else is left as tuned.
struct ProfileReg {
    uint16_t reg;
    uint32_t mask, value;
    const char* what;
};
extern const ProfileReg kProfile[];
extern const int kProfileCount;

// ALGO_DEBUG2: motor parameter extraction
constexpr uint32_t MPET_CMD = 1u << 5, MPET_R = 1u << 4, MPET_L = 1u << 3, MPET_KE = 1u << 2, MPET_MECH = 1u << 1,
                   MPET_WRITE_SHADOW = 1u << 0;

// ALGORITHM_STATE values
constexpr uint16_t STATE_IDLE = 0x0, STATE_FAULT = 0xE, STATE_MPET_DONE = 0x17, STATE_MPET_FAULT = 0x18;
const char* stateText(uint16_t s);

// GATE_DRIVER_FAULT_STATUS bits
constexpr uint32_t GD_DRIVER_FAULT = 1ul << 31, GD_OCP = 1ul << 28, GD_OVP = 1ul << 26, GD_OTW = 1ul << 23,
                   GD_OTS = 1ul << 22, GD_OCP_ANY = 0x3Ful << 16, GD_BUCK_OCP = 1ul << 13, GD_BUCK_UV = 1ul << 12,
                   GD_VCP_UV = 1ul << 11;
// CONTROLLER_FAULT_STATUS bits
constexpr uint32_t CF_CONTROLLER_FAULT = 1ul << 31, CF_IPD_FREQ = 1ul << 29, CF_MPET_IPD = 1ul << 25, CF_MPET_BEMF = 1ul << 24,
                   CF_ABN_SPEED = 1ul << 23, CF_ABN_BEMF = 1ul << 22, CF_NO_MTR = 1ul << 21, CF_MTR_LCK = 1ul << 20,
                   CF_LOCK_LIMIT = 1ul << 19, CF_HW_LOCK_LIMIT = 1ul << 18, CF_MTR_UV = 1ul << 17,
                   CF_MTR_OV = 1ul << 16, CF_I2C_CRC = 1ul << 6, CF_EEPROM_ERR = 1ul << 5, CF_BOOT_STL = 1ul << 4,
                   CF_WATCHDOG = 1ul << 3;

// The most useful single reason for a fault, at most 16 characters ("" if no fault bit is set).
const char* faultText(uint32_t gate, uint32_t ctrl);

}  // namespace mcf
