#include "mcf8316_regs.h"

namespace mcf {

namespace {
constexpr uint32_t f(uint32_t v, int shift) { return v << shift; }
}  // namespace

// Bit positions from SLLSFX9A section 8 (CLOSED_LOOP1, FAULT_CONFIG1/2, PIN_CONFIG, DEVICE_CONFIG2, GD_CONFIG1).
// The lock-mode fields are 3 bits on the MCF8316D (4 on the MCF8315C) and their codes differ: 3 = retry, tristated.
const ProfileReg kProfile[] = {
    // SPEED_MODE (1-0) = PWM: the SPEED pin is the fallback after a chip power-up (ALGO_DEBUG1 override above)
    {PIN_CONFIG, f(0x3, 0), f(1, 0), "speed input PWM"},
    // LOCK_ILIMIT_MODE (17-15) and MTR_LCK_MODE (5-3) = 3: clear by itself after LCK_RETRY, at most
    // AUTO_RETRY_TIMES, then latch tristated (the firmware then clears it with a back-off); LCK_RETRY (10-7) = 6: 5 s
    // CRC_ERR_MODE (6) = 1: a corrupted I2C packet is reported (and dropped), not a latched stop with the FETs off
    // (the default). EEP_FAULT_MODE (18) stays latched: better stopped than driving on corrupt motor parameters.
    {FAULT_CONFIG1, f(0x7, 15) | f(0xF, 7) | f(1, 6) | f(0x7, 3), f(3, 15) | f(6, 7) | f(1, 6) | f(3, 3),
     "lock retry 5 s, CRC report"},
    // HW_LOCK_ILIMIT_MODE (18-16) = 3 as above; MIN_VM_MODE (7) / MAX_VM_MODE (3) = 1: recover when the supply is
    // back in bounds; AUTO_RETRY_TIMES (2-0) = 4: 7 tries
    {FAULT_CONFIG2, f(0x7, 16) | f(1, 7) | f(1, 3) | f(0x7, 0), f(3, 16) | f(1, 7) | f(1, 3) | f(4, 0),
     "HW lock retry, VM auto, 7 tries"},
    // AVS_EN (3) = 1: no supply surge when the speed drops (gyre ramp-downs)
    {CLOSED_LOOP1, f(1, 3), f(1, 3), "anti voltage surge"},
    // PULLUP_ENABLE (2) = 0: the board has external FG / nFAULT pull-ups (never both, pin functions table)
    {DEVICE_CONFIG1, f(1, 2), 0, "external pull-ups"},
    // DEV_MODE (11) = 0: standby, never sleep (I2C stays up); EXT_CLK_EN (8) = 0: internal oscillator (EXT_CLK is
    // grounded); EXT_WDT_EN (4) = 0: a hung ESP32 doesn't stop the motor
    {DEVICE_CONFIG2, f(1, 11) | f(1, 8) | f(1, 4), 0, "standby, int clock, no wdog"},
    // SPEED_RANGE_SEL (9) = 0: PWM input 325 Hz-100 kHz (the ESP32 sends 20 kHz)
    {PERI_CONFIG1, f(1, 9), 0, "PWM input 325 Hz-100 kHz"},
    // OVP_SEL (19) = 0: 34 V, OVP_EN (18) = 1 (it recovers by itself); OCP_MODE (9-8) = 1: retry after 500 ms
    {GD_CONFIG1, f(1, 19) | f(1, 18) | f(0x3, 8), f(1, 18) | f(1, 8), "OVP 34 V, OCP retry"},
    // buck (47 uH inductor mode, output unused): BUCK_DIS (20) = 0, BUCK_SEL (22-21) = 0: 3.3 V, BUCK_CL (23) = 0:
    // 600 mA, BUCK_PS_DIS (24) = 1: AVDD stays on VM. Table 7-1: power sequencing only works with a 5 / 5.7 V buck,
    // and the 0 default would hand AVDD (3.3 V) a 3.3 V input
    {GD_CONFIG2, f(1, 24) | f(1, 23) | f(0x3, 21) | f(1, 20), f(1, 24), "buck 3.3 V, AVDD from VM"},
};
const int kProfileCount = sizeof kProfile / sizeof kProfile[0];

const char* faultText(uint32_t g, uint32_t c) {
    // supply and power-stage problems first: they explain the motor-side symptoms that follow them
    if (g & GD_VCP_UV) return "Charge pump low";
    if (g & (GD_BUCK_UV | GD_BUCK_OCP)) return "Buck regulator";
    if (g & GD_OTS) return "Overheat shutdn";
    if (g & GD_OVP) return "Overvoltage";
    if (g & (GD_OCP | GD_OCP_ANY)) return "Overcurrent";
    if (c & CF_EEPROM_ERR) return "Chip EEPROM";
    if (c & CF_BOOT_STL) return "Chip self-test";
    if (c & CF_MTR_UV) return "Supply low";
    if (c & CF_MTR_OV) return "Supply high";
    if (c & CF_NO_MTR) return "No motor";
    if (c & CF_HW_LOCK_LIMIT) return "Locked (HW lim)";
    if (c & CF_LOCK_LIMIT) return "Locked (I lim)";
    if (c & CF_ABN_SPEED) return "Locked (speed)";
    if (c & CF_ABN_BEMF) return "Locked (BEMF)";
    if (c & CF_MTR_LCK) return "Motor locked";
    if (c & CF_IPD_FREQ) return "Start-up (IPD)";
    if (c & (CF_MPET_IPD | CF_MPET_BEMF)) return "MPET failed";
    if (c & CF_WATCHDOG) return "Watchdog";
    if (c & CF_I2C_CRC) return "I2C CRC";
    if (g & GD_DRIVER_FAULT) return "Gate driver";
    if (c & CF_CONTROLLER_FAULT) return "Controller";
    return "";
}

const char* stateText(uint16_t s) {
    static const char* const names[] = {
        "idle",       "ISD",         "tristate",   "brake start", "IPD",        "slow cycle",  "align",
        "open loop",  "closed lp",   "closed lp",  "active brk",  "soft stop",  "recirc stop", "brake stop",
        "FAULT",      "MPET check",  "MPET wait",  "MPET brake",  "MPET init",  "MPET R/L",    "MPET Ke",
        "MPET stall", "MPET torque", "MPET done",  "MPET FAULT"};
    return s < sizeof names / sizeof names[0] ? names[s] : "?";
}

}  // namespace mcf
