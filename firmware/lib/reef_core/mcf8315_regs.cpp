#include "mcf8315_regs.h"

namespace mcf {

const char* faultText(uint32_t g, uint32_t c) {
    // supply and power-stage problems first: they explain the motor-side symptoms that follow them
    if (g & GD_VCP_UV) return "Charge pump low";
    if (g & (GD_BUCK_UV | GD_BUCK_OCP | GD_BK_FLT)) return "Buck regulator";
    if (g & GD_OTS) return "Overheat shutdn";
    if (g & GD_OVP) return "Overvoltage";
    if (g & (GD_OCP | GD_OCP_ANY)) return "Overcurrent";
    if (g & GD_OT) return "Overheating";
    if (g & GD_OTP_ERR) return "OTP error";
    if (c & CF_MTR_UV) return "Supply low";
    if (c & CF_MTR_OV) return "Supply high";
    if (c & CF_NO_MTR) return "No motor";
    if (c & CF_HW_LOCK_LIMIT) return "Locked (HW lim)";
    if (c & CF_LOCK_LIMIT) return "Locked (I lim)";
    if (c & CF_ABN_SPEED) return "Locked (speed)";
    if (c & CF_ABN_BEMF) return "Locked (BEMF)";
    if (c & CF_MTR_LCK) return "Motor locked";
    if (c & (CF_IPD_FREQ | CF_IPD_T1 | CF_IPD_T2)) return "Start-up (IPD)";
    if (c & (CF_MPET_IPD | CF_MPET_BEMF)) return "MPET failed";
    if (c & CF_WATCHDOG) return "Watchdog";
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
