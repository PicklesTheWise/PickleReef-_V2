#include "hublink.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "gyre.h"

namespace reef {

using namespace reefnet;

namespace {

char gBuf[12288];   // one outbound frame at a time, shared (frames are built and sent in one go)

// ---------------------------------------------------------------- sensors, in the order status() writes them

const reefnet::Sensor kHeaterSensors[] = {
    number("probe1", "Probe 1", "°C"),
    number("probe2", "Probe 2", "°C"),
    number("control_temp", "Control temp", "°C"),
    number("room_temp", "Room temp", "°C", 1),
    number("duty", "Duty", "%", 1),
    number("integral", "Integral share", "%", 1),
    flag("room_heat_needed", "Room heat needed"),
    flag("master_relay", "Master relay"),
    flag("ssr1", "Heater 1 SSR"),
    flag("ssr2", "Heater 2 SSR"),
    integer("retry_s", "Heat retry in", "s"),
};
const reefnet::Sensor kPumpSensors[] = {
    integer("speed", "Speed", "%"),
    integer("rpm", "RPM", "rpm"),
    number("power", "Power", "W", 1),
    number("supply", "Supply", "V", 1),
    number("flow", "Flow", "L/min", 1),
    integer("feed_left_s", "Feed time left", "s"),
};
const reefnet::Sensor kGyreSensors[] = {
    integer("a_speed", "Gyre A speed", "%"), integer("a_rpm", "Gyre A RPM", "rpm"),
    number("a_power", "Gyre A power", "W", 1), text("a_phase", "Gyre A phase"),
    integer("b_speed", "Gyre B speed", "%"), integer("b_rpm", "Gyre B RPM", "rpm"),
    number("b_power", "Gyre B power", "W", 1), text("b_phase", "Gyre B phase"),
};
const reefnet::Sensor kAtoSensors[] = {
    flag("running", "Pump running"),
    flag("low_float_wet", "Low float wet"),
    integer("run_s", "Run time", "s"),
    number("rodi_left", "RO/DI left", "L", 1),
};
const reefnet::Sensor kRollerSensors[] = {
    number("fleece_left", "Fleece left", "m", 1),
    integer("advances", "Advances"),
    flag("running", "Advancing"),
};
const reefnet::Sensor kSkimmerSensors[] = {
    flag("on", "Skimmer on"),
    flag("float_high", "Overflow float"),
    integer("restart_in_s", "Restart in", "s"),
};
const reefnet::Sensor kOutletSensors[] = {flag("on", "Outlet on")};
const reefnet::Sensor kSystemSensors[] = {
    flag("mains_box_power", "Mains box power"),
    text("ups", "UPS (as the hub reports it)"),
};

// ---------------------------------------------------------------- alarms, and the controller bit for each

const reefnet::Alarm kHeaterAlarms[] = {
    {"probe1_offline", "Probe 1 offline", Severity::Warning},
    {"probe2_offline", "Probe 2 offline", Severity::Warning},
    {"probes_differ", "Probes differ", Severity::Warning},
    {"heat_stopped", "Heat stopped", Severity::Critical},
    {"ssr_stuck_on", "SSR stuck on", Severity::Critical},
    {"low_temp", "Low temp", Severity::Critical},
    {"no_heat_rise", "No heat rise", Severity::Warning},
};
const reefnet::Alarm kPumpAlarms[] = {
    {"pump_dry_run", "Pump dry run", Severity::Critical},
    {"no_flow", "No return flow", Severity::Critical},
    {"pump_fault", "Pump drive fault", Severity::Critical},
    {"drive_supply", "No 24 V to the drives", Severity::Critical},
};
const reefnet::Alarm kGyreAlarms[] = {
    {"gyre_a_fault", "Gyre A fault", Severity::Warning},
    {"gyre_b_fault", "Gyre B fault", Severity::Warning},
};
const reefnet::Alarm kAtoAlarms[] = {
    {"ato_timeout", "ATO ran too long", Severity::Critical},
    {"ato_float_conflict", "ATO floats disagree", Severity::Critical},
    {"rodi_low", "RO/DI reservoir low", Severity::Warning},
};
const reefnet::Alarm kRollerAlarms[] = {
    {"roller", "Roller jammed or roll used up", Severity::Warning},
    {"roll_low", "Roll low", Severity::Warning},
};
const reefnet::Alarm kSkimmerAlarms[] = {{"skimmer_cut", "Skimmer overflow", Severity::Warning}};
const reefnet::Alarm kSystemAlarms[] = {
    {"inputs_lost", "Float and fault inputs lost (IO expander)", Severity::Critical},
    {"fault_restart", "Controller hung or crashed and restarted", Severity::Critical},
    {"mains_outage", "Mains outage (UPS on battery)", Severity::Warning},
    {"mains_box", "No mains at the mains box: F1 blown or mains link unplugged?", Severity::Critical},
};

// the same order as the alarm lists above, subsystem by subsystem
constexpr uint32_t kAlarmBits[] = {
    ALM_PROBE1,  ALM_PROBE2,      ALM_PROBE_DIFF, ALM_HEAT_STOP, ALM_SSR_STUCK, ALM_LOW_TEMP,   ALM_HEAT_STALL,
    ALM_PUMP_DRY, ALM_NO_FLOW,    ALM_FAULT_P,    ALM_NO_24V,    ALM_FAULT_A,   ALM_FAULT_B,    ALM_ATO_TIMEOUT,
    ALM_ATO_FLOATS, ALM_RODI_LOW, ALM_ROLLER,   ALM_ROLL_LOW,   ALM_SKIM_HIGH, ALM_INPUTS,    ALM_RESTART,
    ALM_MAINS_OUT, ALM_MAINS_BOX};
static_assert(sizeof kAlarmBits / sizeof kAlarmBits[0] == ALM_COUNT, "every controller alarm is declared once");

// ---------------------------------------------------------------- commands

const Arg kUpsArgs[] = {{"on_battery", "On battery", Type::Bool, 0, 1}};

const Command kCommands[] = {
    {"clear_alarms", "Clear alarms", nullptr, REEFNET_NONE},
    {"feed_start", "Feed mode", "return_pump", REEFNET_NONE},
    {"feed_stop", "End feed mode", "return_pump", REEFNET_NONE},
    {"reset_integral", "Reset PI integral", "heater", REEFNET_NONE},
    {"new_roll", "New roll fitted", "filter_roller", REEFNET_NONE},
    {"ato_refilled", "RO/DI reservoir refilled", "ato", REEFNET_NONE},
    // the hub passes on the UPS's state (it sits on the same mains): send it on every change and at least every
    // 5 min; after 10 min without one the controller treats it as unknown
    {"ups", "UPS state", nullptr, REEFNET_LIST(kUpsArgs)},
};

const char* const kGyreModes[] = {"constant", "alternate", "pulse"};
static_assert(sizeof kGyreModes / sizeof kGyreModes[0] == static_cast<size_t>(GyreMode::Count), "a name per gyre mode");

const char* phaseWord(GyrePhase p) {
    switch (p) {
        case GyrePhase::Up: return "ramp_up";
        case GyrePhase::Hold: return "hold";
        case GyrePhase::Down: return "ramp_down";
        case GyrePhase::Pause: return "pause";
        default: return "steady";
    }
}

}  // namespace

// The ranges match the front-panel menu where it has the setting (ui.cpp).
HubLink::HubLink(Hal& hal, Controller& ctl, Settings& s)
    : hal_(hal),
      ctl_(ctl),
      s_(s),
      heater_{setting("enabled", "Heaters on", s.heatersEnabled),
              setting("setpoint", "Setpoint", s.setpoint, "°C", 20, 30, 0.1),
              setting("band", "Band", s.bandC, "°C", 0.05, 1, 0.05),
              setting("kp", "Kp", s.heaterKp, "%/°C", 1, 200, 0.1),
              setting("ki", "Ki", s.heaterKi, "%/°C·s", 0, 0.5, 0.001),
              setting("period_s", "Control period", s.ctrlPeriodS, "s", 15, 300, 15),
              setting("autotune", "Kp autotune", s.heaterAutotune),
              setting("one_probe_start", "1-probe start", s.oneProbeStart),
              setting("over_temp", "Ceiling", s.overTemp, "°C", 22, 32, 0.1),
              setting("runaway_delta", "Runaway margin", s.runawayDeltaC, "°C", 0.5, 3, 0.1),
              setting("runaway_min", "Runaway time", s.runawayMin, "min", 5, 60),
              setting("low_temp_delta", "Low temp margin", s.lowTempDeltaC, "°C", 0.5, 3, 0.1),
              setting("low_temp_min", "Low temp time", s.lowTempMin, "min", 5, 60),
              setting("probe_tolerance", "Probe tolerance", s.probeTolC, "°C", 0.2, 2, 0.1),
              setting("probe_timeout_s", "Probe timeout", s.probeTimeoutS, "s", 15, 120, 5),
              setting("stall_min", "No-rise window", s.stallMin, "min", 60, 720, 30)},
      pump_{setting("enabled", "Return pump on", s.pumpEnabled),
            setting("speed", "Speed", s.pumpPct, "%", 0, 100, 5),
            setting("feed_minutes", "Feed time", s.feedMinutes, "min", 1, 60),
            setting("min_watts", "Dry-run power", s.pumpMinWatts, "W", 0, 60, 0.5)},
      gyres_{setting("enabled", "Gyres on", s.gyresEnabled),
             choice("mode", "Mode", s.gyreMode, kGyreModes),
             setting("a_speed", "Gyre A speed", s.gyreAPct, "%", 0, 100, 5),
             setting("b_speed", "Gyre B speed", s.gyreBPct, "%", 0, 100, 5),
             setting("ramp_s", "Ramp", s.gyreRampS, "s", 0, 600),
             setting("hold_s", "Hold", s.gyreHoldS, "s", 0, 600),
             setting("pause_s", "Pause", s.gyrePauseS, "s", 0, 600),
             setting("overlap", "Alternate overlap", s.gyreOverlapPct, "%", 0, 100, 5),
             setting("pulse_overlap", "Pulse overlap", s.pulseOverlapPct, "%", 0, 100, 5),
             setting("low", "Low level", s.gyreMinPct, "%", 0, 100, 5)},
      ato_{setting("enabled", "ATO on", s.atoEnabled),
           setting("max_run_s", "Max run", s.atoMaxRunS, "s", 10, 1800),
           setting("low_delay_s", "Low float delay", s.atoLowDelayS, "s", 1, 60),
           setting("reservoir_l", "RO/DI reservoir", s.atoReservoirL, "L", 0, 200),
           setting("flow_ml_min", "ATO pump flow", s.atoFlowMlMin, "mL/min", 50, 5000, 10)},
      roller_{setting("enabled", "Roller on", s.rollerEnabled),
              setting("advance_mm", "Advance", s.rollerAdvanceMm, "mm", 5, 200, 5),
              setting("max_runs", "Max advances", s.rollerMaxRuns, nullptr, 1, 20),
              setting("counts_per_rev", "Encoder counts per rev", s.rollerCountsPerRev, nullptr, 100, 20000),
              setting("core_mm", "Empty core diameter", s.rollCoreMm, "mm", 10, 100),
              setting("full_mm", "New roll diameter", s.rollFullMm, "mm", 10, 300),
              setting("roll_length_m", "Roll length", s.rollLengthM, "m", 0, 100)},
      skimmer_{setting("enabled", "Skimmer on", s.skimmerEnabled),
               setting("float_enabled", "Overflow float", s.skimmerFloat),
               setting("restart_delay_s", "Restart delay", s.skimmerDelayS, "s", 0, 1800, 10)},
      outlet_{setting("on", "Outlet", s.outletOn)},
      subsystems_{{"heater", "Heaters", "heater", REEFNET_LIST(kHeaterSensors), REEFNET_LIST(heater_), REEFNET_LIST(kHeaterAlarms)},
                  {"return_pump", "Return pump", "pump", REEFNET_LIST(kPumpSensors), REEFNET_LIST(pump_), REEFNET_LIST(kPumpAlarms)},
                  {"gyres", "Gyres", "gyre", REEFNET_LIST(kGyreSensors), REEFNET_LIST(gyres_), REEFNET_LIST(kGyreAlarms)},
                  {"ato", "Top-off", "ato", REEFNET_LIST(kAtoSensors), REEFNET_LIST(ato_), REEFNET_LIST(kAtoAlarms)},
                  {"filter_roller", "Filter roller", "roller", REEFNET_LIST(kRollerSensors), REEFNET_LIST(roller_),
                   REEFNET_LIST(kRollerAlarms)},
                  {"skimmer", "Skimmer", "skimmer", REEFNET_LIST(kSkimmerSensors), REEFNET_LIST(skimmer_),
                   REEFNET_LIST(kSkimmerAlarms)},
                  {"outlet", "Outlet", "outlet", REEFNET_LIST(kOutletSensors), REEFNET_LIST(outlet_), REEFNET_NONE},
                  {"system", "Controller", "controller", REEFNET_LIST(kSystemSensors), REEFNET_NONE, REEFNET_LIST(kSystemAlarms)}},
      desc_{kModuleId, "PickleReef controller", kFirmwareVersion, 1, REEFNET_LIST(subsystems_), REEFNET_LIST(kCommands)} {
    if (Link* link = hal_.netLink()) module_.reset(new Module(desc_, *this, *link, gBuf, sizeof gBuf));
}

void HubLink::tick() {
    if (module_) module_->loop();
}

const char* HubLink::status(int index, Values& v) {
    const Readings& r = ctl_.readings();
    const uint32_t al = ctl_.alarms();
    switch (index) {
        case 0:   // heater
            v.number(r.t1).number(r.t2).number(r.tControl).number(r.tAir).number(r.heatDuty).number(r.heatIntegralPct);
            v.flag(r.roomHeatNeeded).flag(r.heatMaster).flag(r.heat1).flag(r.heat2).integer(r.heatRetryS);
            return !s_.heatersEnabled ? "off" : r.heatStopped ? "stopped" : r.relayMode ? "relay_mode" : (r.heat1 || r.heat2) ? "heating" : "idle";
        case 1:   // return pump
            v.integer(r.pct[0]).integer(r.rpm[0]).number(r.watts[0]).number(r.drive[0].volts).number(r.flow);
            v.integer(ctl_.feeding() ? ctl_.feedRemainingS() : 0);
            if (!s_.pumpEnabled) return "off";
            return (al & ALM_PUMP_DRY) && r.pct[0] == 0 ? "dry_stop" : ctl_.feeding() ? "feed" : r.pct[0] ? "running" : "stopped";
        case 2:   // gyres
            v.integer(r.pct[1]).integer(r.rpm[1]).number(r.watts[1]).text(phaseWord(r.gyrePhase[0]));
            v.integer(r.pct[2]).integer(r.rpm[2]).number(r.watts[2]).text(phaseWord(r.gyrePhase[1]));
            return !s_.gyresEnabled ? "off" : ctl_.feeding() ? "feed" : s_.gyreMode < static_cast<uint8_t>(GyreMode::Count) ? kGyreModes[s_.gyreMode] : nullptr;
        case 3:   // top-off
            v.flag(r.atoRunning).flag(r.atoMinWet).integer(r.atoRunS).number(ctl_.rodiLeftL());
            return !s_.atoEnabled ? "off" : ctl_.atoLocked() ? "locked_out" : r.atoRunning ? "filling" : ctl_.paused() ? "paused" : "idle";
        case 4:   // filter roller
            v.number(ctl_.rollLeftM()).integer(r.rollerAdvances).flag(r.rollerRunning);
            return !s_.rollerEnabled ? "off" : (al & ALM_ROLLER) ? "alarm" : r.rollerRunning ? "advancing" : "idle";
        case 5:   // skimmer
            v.flag(r.skimmerOn).flag(r.skimmerHigh).integer(r.skimmerWaitS);
            return !s_.skimmerEnabled ? "off" : r.skimmerHigh ? "cut" : r.skimmerOn ? "on" : ctl_.paused() ? "paused" : "waiting";
        case 6:   // outlet
            v.flag(r.outletOn);
            return r.outletOn ? "on" : "off";
        case 7:   // the controller itself
            v.flag(r.mainsOk).text(r.ups < 0 ? "unknown" : r.ups ? "on_battery" : "on_mains");
            return (al & (ALM_INPUTS | ALM_RESTART | ALM_MAINS_BOX)) ? "fault" : (al & ALM_MAINS_OUT) ? "mains_outage" : "ok";
        default: return nullptr;
    }
}

bool HubLink::alarm(int index, char* detail, size_t n) {
    if (index < 0 || index >= ALM_COUNT) return false;
    const uint32_t bit = kAlarmBits[index];
    const bool on = (ctl_.alarms() & bit) != 0;
    if (detail && n) snprintf(detail, n, "%s", on ? ctl_.alarmDetail(bit) : "");
    return on;
}

const char* HubLink::command(const char* name, const Args& args) {
    if (!strcmp(name, "clear_alarms")) ctl_.clearAlarms();
    else if (!strcmp(name, "feed_start")) ctl_.startFeed();
    else if (!strcmp(name, "feed_stop")) ctl_.stopFeed();
    else if (!strcmp(name, "reset_integral")) ctl_.resetHeatIntegral();
    else if (!strcmp(name, "new_roll")) ctl_.newRoll();
    else if (!strcmp(name, "ato_refilled")) ctl_.atoRefilled();
    else if (!strcmp(name, "ups")) {
        bool onBattery = false;
        if (!args.flag("on_battery", onBattery)) return "on_battery missing";
        ctl_.setUps(onBattery);
    } else return "not supported";
    return nullptr;
}

const char* HubLink::checkSettings() {
    if (s_.overTemp < s_.setpoint + 0.5f) return "heater.over_temp must be at least 0.5 °C above the setpoint";
    if (s_.rollFullMm < s_.rollCoreMm) return "filter_roller.full_mm must be at least the core diameter";
    return nullptr;
}

void HubLink::settingsChanged() { hal_.saveSettings(s_); }

}  // namespace reef
