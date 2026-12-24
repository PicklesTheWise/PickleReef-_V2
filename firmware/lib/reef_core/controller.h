// Tank control: heaters, ATO, filter roller, pumps, skimmer, outlet, alarms. Call tick() every ~20 ms.
#pragma once
#include <cmath>

#include "gyre.h"
#include "hal.h"
#include "settings.h"

namespace reef {

// The latched bits are saved across restarts by number, so only ever add alarms at the end: never renumber.
enum Alarm : uint32_t {
    ALM_PROBE1 = 1u << 0,        // probe 1 offline: heater 1's SSR off, heater 2 carries on
    ALM_PROBE2 = 1u << 1,
    ALM_HEAT_STOP = 1u << 2,     // heat stopped (over the ceiling, runaway, both probes offline); auto-resets
    ALM_ATO_TIMEOUT = 1u << 3,   // latched
    ALM_ATO_FLOATS = 1u << 4,    // latched: low float dry with the max float tripped (stuck or unplugged float)
    ALM_ROLLER = 1u << 5,        // latched: jammed, or the float stays high (roll used up?)
    ALM_FAULT_A = 1u << 6,       // latched: drive faults, with the chip's reason as the detail (auto-cleared, see pumps())
    ALM_FAULT_B = 1u << 7,
    ALM_FAULT_P = 1u << 8,
    ALM_NO_FLOW = 1u << 9,
    ALM_NO_24V = 1u << 10,       // a drive that should run has no supply (its fault line is then meaningless)
    ALM_PUMP_DRY = 1u << 11,     // latched: return pump power below Settings::pumpMinWatts; stopped, retried every 10 min
    ALM_ROLL_LOW = 1u << 12,     // under 1 m of fleece left
    ALM_SKIM_HIGH = 1u << 13,    // latched: the skimmer float tripped and cut the skimmer
    ALM_PROBE_DIFF = 1u << 14,   // the two heater probes disagree (advisory)
    ALM_HEAT_STALL = 1u << 15,   // latched, advisory: heating flat out with no rise (element or relay dead?)
    ALM_SSR_STUCK = 1u << 16,    // latched: water kept rising with the SSRs off; the master relay now does on/off control
    ALM_LOW_TEMP = 1u << 17,     // the water is well under the setpoint
    ALM_INPUTS = 1u << 18,       // the IO expander stopped answering: floats and drive fault lines frozen; skimmer cut
    ALM_RESTART = 1u << 19,      // latched: the board restarted after a hang (watchdog) or a crash
    ALM_RODI_LOW = 1u << 20,     // under 15 % of the RO/DI reservoir left (estimated from the ATO run time)
    ALM_MAINS_OUT = 1u << 21,    // no mains at the mains board and the UPS (via the hub) says it is on battery
    ALM_MAINS_BOX = 1u << 22,    // no mains at the mains board but the UPS is on mains, or its state is unknown:
                                 // F1 blown or the mains link unplugged (or an outage the hub hasn't told us about)
    ALM_COUNT = 23
};
const char* alarmText(uint32_t bit);   // at most 12 characters

struct Readings {
    float t1 = NAN, t2 = NAN, tAir = NAN;   // NAN once a probe is offline
    float tControl = NAN;                   // the colder online probe: what the heaters regulate
    float heatDuty = 0;                     // PI output, % of each control period both SSRs are on
    float heatIntegralPct = 0;              // the integral term's share of it
    bool heatMaster = false, heat1 = false, heat2 = false;
    bool heatStopped = false;               // heat stop latched (ALM_HEAT_STOP)
    bool relayMode = false;                 // SSR stuck on: the master relay switches the heat on/off (ALM_SSR_STUCK)
    bool roomHeatNeeded = false;            // the heaters can't keep up: ask Home Assistant to heat the room
    uint32_t heatRetryS = 0;                // heat stop: seconds to the next automatic reset, 0 = not counting
    bool atoMinWet = true, atoRunning = false;
    uint32_t atoRunS = 0;
    bool rollerRunning = false;
    uint32_t rollerAdvances = 0;
    float flow = 0;
    uint8_t pct[kDrives] = {};       // as commanded (0 while feeding), indexed by Motor
    GyrePhase gyrePhase[2] = {GyrePhase::Steady, GyrePhase::Steady};   // gyre A, gyre B
    uint32_t rpm[kDrives] = {};
    float watts[kDrives] = {NAN, NAN, NAN};
    DriveInfo drive[kDrives];
    bool skimmerOn = false;
    bool skimmerHigh = false;        // skimmer float tripped: skimmer held off
    uint32_t skimmerWaitS = 0;
    bool outletOn = false;
    bool mainsOk = true;             // mains present on the mains board (debounced: 3 s to drop)
    int8_t ups = -1;                 // what the hub last said about the UPS: -1 unknown (none for 10 min), 0 on mains, 1 on battery
};

class Controller {
public:
    Controller(Hal& hal, Settings& s) : hal_(hal), s_(s) {}
    void begin();
    void tick();

    void startFeed();
    void stopFeed();
    bool feeding() const { return feeding_; }
    bool paused() const { return feeding_ || !s_.pumpEnabled; }   // skimmer and ATO held: feed mode or return pump off
    uint32_t feedRemainingS() const;
    void clearAlarms();   // also clears the drive chips' latched faults
    void newRoll();          // also clears the roller alarms ("Roll used up?", "Roll low")
    void resetHeatIntegral();   // after a change that alters the heat load (e.g. a long pump stop for maintenance)
    float rollLeftM() const;
    float rollDiameterMm() const;   // the supply roll now (the encoder's shaft)
    float countsPerMetre() const;   // encoder counts per metre of fleece at that diameter
    void atoRefilled();      // the RO/DI reservoir has been filled: count from full again, clear RO/DI low and ATO timeout
    float rodiLeftL() const; // estimated RO/DI left, NAN when not tracked (Settings::atoReservoirL = 0)
    void setUps(bool onBattery);   // from the hub (ReefNet command "ups"): resend on a change and at least every 5 min
    uint32_t alarms() const { return live_ | latched_; }
    const char* alarmDetail(uint32_t bit) const;   // second LCD line for an alarm, at most 16 characters
    bool atoLocked() const { return latched_ & (ALM_ATO_TIMEOUT | ALM_ATO_FLOATS); }
    const Readings& readings() const { return r_; }

private:
    void heaters(uint32_t now, uint32_t& live);
    void ato(uint32_t now, uint32_t& live);
    void roller(uint32_t now, uint32_t& live);
    void stopRoller(uint32_t now, bool ok);
    void pumps(uint32_t now, uint32_t& live);
    void led(uint32_t now);
    void skimmer(uint32_t now, uint32_t& live);
    void mains(uint32_t now, uint32_t& live);
    void detail(uint32_t bit, const char* text);
    void saveState();

    Hal& hal_;
    Settings& s_;
    Readings r_;
    uint32_t live_ = 0, latched_ = 0;
    char detail_[ALM_COUNT][17] = {};
    bool feeding_ = false;
    bool inputsOk_ = true;   // the IO expander answered this tick (ALM_INPUTS otherwise)
    uint32_t feedEnd_ = 0, skimmerHoldUntil_ = 0;
    // heaters
    float probeT_[2] = {NAN, NAN};
    uint32_t probeAt_[2] = {};
    bool probeSeen_[2] = {}, qualified_ = false;
    bool heatTrip_ = false;                       // a heat-stop condition is present right now
    bool runawaySeen_ = false;
    uint32_t runawaySince_ = 0;
    bool retrySeen_ = false;
    uint32_t retrySince_ = 0, autoResets_ = 0, lastAutoReset_ = 0;
    bool masterHold_ = false, masterOffSeen_ = false, heatersWereOn_ = true;
    uint32_t masterOffSince_ = 0;
    bool stallArmed_ = false;
    uint32_t stallSince_ = 0;
    float stallStartT_ = 0;
    uint32_t periodStart_ = 0, onMs_ = 0, integralSavedAt_ = 0;
    float integralSaved_ = 0;
    bool stuckBaseSet_ = false, relayOn_ = false;
    float stuckBase_ = 0, stuckRise_ = 0;
    static constexpr uint8_t kTrendN = 11;
    float trend_[kTrendN] = {};   // control temperature, one a minute (room heat check)
    uint8_t trendI_ = 0, trendN_ = 0;
    uint32_t trendAt_ = 0;
    bool roomHighSeen_ = false, roomLowSeen_ = false;
    uint32_t roomHighSince_ = 0, roomLowSince_ = 0;
    bool coldSeen_ = false, coldAlarm_ = false;
    uint32_t coldSince_ = 0;
    uint32_t lastHoldEnd_ = 0;
    bool dutyWasActive_ = false, settleTracking_ = false;
    uint32_t settleSince_ = 0;
    float settlePeak_ = 0;
    bool lowSeen_ = false;
    uint32_t lowSince_ = 0, atoStart_ = 0;
    bool conflictSeen_ = false;
    uint32_t conflictSince_ = 0;
    bool rollerHighSeen_ = false;
    uint32_t rollerHighSince_ = 0, rollerStart_ = 0, rollerIdleSince_ = 0, rollerMoveAt_ = 0;
    int32_t rollerStartCount_ = 0, rollerMoveCount_ = 0;
    float rollerCpm_ = 0;   // counts per metre for the advance under way
    uint8_t rollerTries_ = 0;
    bool noFlowSeen_ = false;
    // drive fault recovery (pumps()): the chip retries lock faults by itself; one that stays faulted is cleared by
    // the firmware after 1, 2, 5, 10 min, then every 15 min, for as long as it lasts
    struct DriveRecovery {
        bool faulted = false;
        uint8_t clears = 0;          // firmware clears in this episode
        uint32_t nextClear = 0, okSince = 0;
    };
    DriveRecovery rec_[kDrives];
    uint32_t noFlowSince_ = 0;
    bool skimHighSeen_ = false;
    uint32_t skimHighSince_ = 0;
    uint32_t pumpOnSince_ = 0, dryLowSince_ = 0;
    bool dryLowSeen_ = false;
    bool dryStop_ = false;   // return pump stopped by a dry run, retried every 10 min
    uint32_t dryStopAt_ = 0;
    // last saved copy of the state that survives a restart (Controller::saveState)
    uint32_t savedLatched_ = 0, savedResets_ = 0;
    bool savedHeatStop_ = false, savedDryStop_ = false;
    uint32_t ledRgb_ = 0xFFFFFFFF;
    // mains sense: MAINS_OK from the mains board, and the UPS state from the hub
    bool mainsLowSeen_ = false;
    uint32_t mainsLowSince_ = 0;
    bool upsKnown_ = false, upsOnBattery_ = false;
    uint32_t upsAt_ = 0;
};

}  // namespace reef
