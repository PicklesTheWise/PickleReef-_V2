#include "controller.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "mcf8316_regs.h"

namespace reef {

namespace {
// PI constants from PickleHeat (RELAY_LOGIC.md section 10)
constexpr float kIntegralLowPct = -20.0f, kIntegralHighPct = 120.0f;   // anti-windup clamp on the integral term
constexpr float kKpMin = 1.0f, kKpMax = 200.0f;
constexpr float kDemandArmPct = 5.0f;        // "calling for heat at all": auto-tune settle detection
constexpr float kStrugglingPct = 80.0f;      // "working flat out": arms the stall check
constexpr float kAutotuneTargetC = 0.05f, kAutotuneRate = 0.05f, kSettleReversalC = 0.05f;
constexpr uint32_t kSettleMaxMs = 1800000u;  // 30 min
constexpr uint32_t kMasterOffMs = 300000u;   // master relay held 5 min after the duty reaches 0
constexpr uint32_t kIntegralSaveMs = 300000u;

float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
bool reached(uint32_t now, uint32_t t) { return static_cast<int32_t>(now - t) >= 0; }
int bitIndex(uint32_t bit) {
    for (int i = 0; i < ALM_COUNT; ++i)
        if (bit == (1u << i)) return i;
    return -1;
}
}  // namespace

const char* alarmText(uint32_t bit) {
    switch (bit) {
        case ALM_PROBE1: return "Probe 1";
        case ALM_PROBE2: return "Probe 2";
        case ALM_HEAT_STOP: return "Heat stopped";
        case ALM_PROBE_DIFF: return "Probes differ";
        case ALM_HEAT_STALL: return "No heat rise";
        case ALM_SSR_STUCK: return "SSR stuck on";
        case ALM_LOW_TEMP: return "Low temp";
        case ALM_ATO_TIMEOUT: return "ATO timeout";
        case ALM_ATO_FLOATS: return "ATO floats";
        case ALM_ROLLER: return "Roller";
        case ALM_FAULT_A: return "Gyre A fault";
        case ALM_FAULT_B: return "Gyre B fault";
        case ALM_FAULT_P: return "Pump fault";
        case ALM_NO_FLOW: return "No flow";
        case ALM_NO_24V: return "Drive supply";
        case ALM_PUMP_DRY: return "Pump dry run";
        case ALM_ROLL_LOW: return "Roll low";
        case ALM_SKIM_HIGH: return "Skimmer cut";
        case ALM_INPUTS: return "Inputs lost";
        case ALM_RESTART: return "Hung/crashed";
        case ALM_RODI_LOW: return "RO/DI low";
        case ALM_MAINS_OUT: return "Mains outage";
        case ALM_MAINS_BOX: return "Mains box";
        default: return "Unknown";
    }
}

void Controller::detail(uint32_t bit, const char* text) {
    const int i = bitIndex(bit);
    if (i >= 0) snprintf(detail_[i], sizeof detail_[i], "%s", text);
}

const char* Controller::alarmDetail(uint32_t bit) const {
    const int i = bitIndex(bit);
    return i >= 0 ? detail_[i] : "";
}

void Controller::begin() {
    skimmerHoldUntil_ = hal_.millis() + s_.skimmerDelayS * 1000u;
    periodStart_ = hal_.millis();
    // the saved integral goes through the same clamp as every update, in case Kp / Ki changed since
    s_.heatIntegral = s_.heaterKi > 0.0001f ? clampf(s_.heaterKi * s_.heatIntegral, kIntegralLowPct, kIntegralHighPct) / s_.heaterKi : 0;
    integralSaved_ = s_.heatIntegral;
    integralSavedAt_ = hal_.millis();

    // Latches survive a restart (power cut, watchdog, firmware update): a lockout or a heat stop must not clear
    // itself by rebooting. Timers restart from power-up: a heat stop or a dry pump waits its full time again.
    uint32_t latched = 0, resets = 0;
    uint8_t flag = 0;
    if (hal_.loadValue("st.latched", &latched, sizeof latched)) latched_ = latched;
    if (hal_.loadValue("st.heatStop", &flag, 1)) r_.heatStopped = flag;
    if (hal_.loadValue("st.dryStop", &flag, 1)) dryStop_ = flag;
    if (hal_.loadValue("st.resets", &resets, sizeof resets)) autoResets_ = resets;
    dryStopAt_ = hal_.millis();
    for (int i = 0; i < ALM_COUNT; ++i)
        if (latched_ & (1u << i)) snprintf(detail_[i], sizeof detail_[i], "Before restart");
    if (r_.heatStopped) detail(ALM_HEAT_STOP, "Before restart");
    if (const char* why = hal_.faultRestart()) {   // never silent: the restart put every output safe, but it's a bug
        latched_ |= ALM_RESTART;
        detail(ALM_RESTART, why);
    }
    savedLatched_ = latched_;
    savedHeatStop_ = r_.heatStopped;
    savedDryStop_ = dryStop_;
    savedResets_ = autoResets_;
    for (uint8_t i = 0; i < static_cast<uint8_t>(Relay::Count); ++i) hal_.relay(static_cast<Relay>(i), false);
    // Only the roller: the brushless drives keep their own speed command through an ESP32 restart, and the first
    // tick sets it again. Zeroing them here would stop the return pump and gyres on every reboot.
    hal_.motor(Motor::Roller, 0);
}

void Controller::startFeed() {
    feeding_ = true;
    feedEnd_ = hal_.millis() + s_.feedMinutes * 60000u;
}

void Controller::stopFeed() {
    if (!feeding_) return;
    feeding_ = false;
    skimmerHoldUntil_ = hal_.millis() + s_.skimmerDelayS * 1000u;   // let the return section settle first
}

uint32_t Controller::feedRemainingS() const {
    if (!feeding_) return 0;
    const uint32_t now = hal_.millis();
    return reached(now, feedEnd_) ? 0 : (feedEnd_ - now + 999) / 1000;
}

void Controller::clearAlarms() {
    latched_ = 0;
    rollerTries_ = 0;
    dryStop_ = false;
    for (DriveRecovery& rc : rec_) rc = DriveRecovery{};
    hal_.clearDriveFaults();
    if (r_.heatStopped && !heatTrip_) {   // only once the cause has gone; restarts the auto-reset backoff
        r_.heatStopped = false;
        retrySeen_ = false;
        autoResets_ = 0;
    }
}

void Controller::resetHeatIntegral() {
    s_.heatIntegral = integralSaved_ = 0;
    integralSavedAt_ = hal_.millis();
    hal_.saveSettings(s_);
}

// A consumable reset clears the alarms it fixes. If the cause was something else, the check raises them again.
void Controller::newRoll() {
    s_.rollUsedMm = 0;
    latched_ &= ~ALM_ROLLER;   // "Roll used up?" (or a jam, which a re-threaded roll usually fixes)
    live_ &= ~ALM_ROLL_LOW;
    rollerTries_ = 0;
    hal_.saveSettings(s_);
}

void Controller::atoRefilled() {
    s_.atoUsedMl = 0;
    if (r_.atoRunning) atoStart_ = hal_.millis();   // a top-up running now counts from here
    latched_ &= ~ALM_ATO_TIMEOUT;   // an empty reservoir is the usual cause; a leak or stuck float times out again
    live_ &= ~ALM_RODI_LOW;
    hal_.saveSettings(s_);
}

void Controller::setUps(bool onBattery) {
    upsKnown_ = true;
    upsOnBattery_ = onBattery;
    upsAt_ = hal_.millis();
}

// The mains board's opto pulls MAINS_OK low while it has mains after F1. On its own the line can't tell an outage
// from F1 blown or the link unplugged; the UPS, on the same mains, can, and the hub passes its state on. Both alarms
// are live: they clear when mains is back.
void Controller::mains(uint32_t now, uint32_t& live) {
    constexpr uint32_t kDropMs = 3000;       // the line blips at every zero crossing: believe it only after 3 s high
    constexpr uint32_t kUpsGraceMs = 60000;  // the UPS's report reaches the hub some seconds after the mains goes
    constexpr uint32_t kUpsValidMs = 600000; // the hub resends at least every 5 min; older than 10 min = unknown
    if (upsKnown_ && now - upsAt_ >= kUpsValidMs) upsKnown_ = false;
    r_.ups = upsKnown_ ? (upsOnBattery_ ? 1 : 0) : -1;

    if (!inputsOk_) return;   // the expander is gone: keep the last reading (ALM_INPUTS says so)
    if (hal_.sensor(Sensor::MainsOk)) {
        mainsLowSeen_ = false;
        r_.mainsOk = true;
        return;
    }
    if (!mainsLowSeen_) {
        mainsLowSeen_ = true;
        mainsLowSince_ = now;
    }
    const uint32_t lost = now - mainsLowSince_;
    if (lost < kDropMs) return;
    r_.mainsOk = false;
    if (r_.ups == 1) {
        live |= ALM_MAINS_OUT;
        detail(ALM_MAINS_OUT, "UPS on battery");
    } else if (lost >= kUpsGraceMs) {
        live |= ALM_MAINS_BOX;
        detail(ALM_MAINS_BOX, r_.ups == 0 ? "F1 or lead?" : "No mains: F1?");
    }
}

float Controller::rodiLeftL() const {
    if (!s_.atoReservoirL) return NAN;
    float used = s_.atoUsedMl / 1000.0f;
    if (r_.atoRunning) used += (hal_.millis() - atoStart_) / 60000.0f * s_.atoFlowMlMin / 1000.0f;   // this top-up
    const float left = s_.atoReservoirL - used;
    return left > 0 ? left : 0;
}

float Controller::rollDiameterMm() const {
    const float core = s_.rollCoreMm, full = s_.rollFullMm > s_.rollCoreMm ? s_.rollFullMm : s_.rollCoreMm;
    if (!s_.rollLengthM) return full;
    const float frac = rollLeftM() / s_.rollLengthM;   // the fleece's cross-section area goes with its length
    return std::sqrt(core * core + (full * full - core * core) * frac);
}

float Controller::countsPerMetre() const {
    const float d = rollDiameterMm();
    return d > 0 ? s_.rollerCountsPerRev * 1000.0f / (3.14159265f * d) : 0.0f;
}

float Controller::rollLeftM() const {
    const float left = s_.rollLengthM - s_.rollUsedMm / 1000.0f;
    return left > 0 ? left : 0;
}

void Controller::tick() {
    const uint32_t now = hal_.millis();
    uint32_t live = 0;
    if (feeding_ && reached(now, feedEnd_)) stopFeed();
    inputsOk_ = hal_.inputsOk();
    if (!inputsOk_) {   // floats and fault lines hold their last reading: say so, and fail safe where it matters
        live |= ALM_INPUTS;
        detail(ALM_INPUTS, "IO expander lost");
    }

    mains(now, live);
    heaters(now, live);
    ato(now, live);
    roller(now, live);
    pumps(now, live);

    skimmer(now, live);
    r_.outletOn = s_.outletOn;
    hal_.relay(Relay::Outlet, r_.outletOn);

    live_ = live;
    led(now);
    saveState();
}

void Controller::saveState() {   // only on a change, so the flash isn't written every tick
    if (latched_ != savedLatched_) {
        savedLatched_ = latched_;
        hal_.saveValue("st.latched", &savedLatched_, sizeof savedLatched_);
    }
    if (r_.heatStopped != savedHeatStop_) {
        savedHeatStop_ = r_.heatStopped;
        const uint8_t v = savedHeatStop_;
        hal_.saveValue("st.heatStop", &v, 1);
    }
    if (dryStop_ != savedDryStop_) {
        savedDryStop_ = dryStop_;
        const uint8_t v = savedDryStop_;
        hal_.saveValue("st.dryStop", &v, 1);
    }
    if (autoResets_ != savedResets_) {
        savedResets_ = autoResets_;
        hal_.saveValue("st.resets", &savedResets_, sizeof savedResets_);
    }
}

// Heater logic from PickleHeat (RELAY_LOGIC.md). The two heaters are a redundant pair commanded together as one
// unit (one can fail and the other keeps heating), and the two probes are a redundant pair in the same water,
// combined into one control temperature (the colder one) and cross-checked. Only overheating stops the heat:
// running cold raises an alarm but never turns the heaters off.
void Controller::heaters(uint32_t now, uint32_t& live) {
    static const uint32_t probeBit[2] = {ALM_PROBE1, ALM_PROBE2};
    const float raw[2] = {hal_.temperature(Probe::Heater1), hal_.temperature(Probe::Heater2)};
    r_.tAir = hal_.temperature(Probe::Ambient);

    // A probe is offline only after probeTimeoutS with no valid reading: one bad conversion is ignored.
    const uint32_t timeoutMs = s_.probeTimeoutS * 1000u;
    bool online[2], offline[2];
    for (int i = 0; i < 2; ++i) {
        if (!std::isnan(raw[i])) {
            probeT_[i] = raw[i];
            probeAt_[i] = now;
            probeSeen_[i] = true;
        }
        online[i] = probeSeen_[i] && now - probeAt_[i] < timeoutMs;
        offline[i] = !online[i] && (probeSeen_[i] || now >= timeoutMs);   // a probe never seen counts from power-up
        if (offline[i]) {
            live |= probeBit[i];
            char t[17];
            snprintf(t, sizeof t, "No reading");
            detail(probeBit[i], t);
        }
    }
    r_.t1 = online[0] ? probeT_[0] : NAN;
    r_.t2 = online[1] ? probeT_[1] : NAN;
    // No heat at power-up until both probes have read, or with "1-probe start" until one has read and the other has
    // had the probe timeout to show up (it then counts as offline; both heaters run on the one that reads).
    if (probeSeen_[0] && probeSeen_[1]) qualified_ = true;
    if (s_.oneProbeStart && (probeSeen_[0] || probeSeen_[1]) && now >= timeoutMs) qualified_ = true;

    const bool any = online[0] || online[1];
    float hot = NAN, cold = NAN;
    if (online[0] && online[1]) {
        hot = std::fmax(probeT_[0], probeT_[1]);
        cold = std::fmin(probeT_[0], probeT_[1]);
        if (std::fabs(probeT_[0] - probeT_[1]) >= s_.probeTolC) {   // advisory: heating carries on
            live |= ALM_PROBE_DIFF;
            char t[17];
            snprintf(t, sizeof t, "Apart %.2fC", std::fabs(probeT_[0] - probeT_[1]));
            detail(ALM_PROBE_DIFF, t);
        }
    } else if (any) {
        hot = cold = online[0] ? probeT_[0] : probeT_[1];
    }
    r_.tControl = cold;

    // Low temp: the colder probe well under the setpoint for a while (dead elements, a tripped breaker, a cold room
    // beating the heaters). Warning only; clears 0.2 C above the threshold.
    const float coldLimit = s_.setpoint - s_.lowTempDeltaC;
    if (any && cold < coldLimit) {
        if (!coldSeen_) {
            coldSeen_ = true;
            coldSince_ = now;
        }
        if (now - coldSince_ >= s_.lowTempMin * 60000u) coldAlarm_ = true;
    } else {
        coldSeen_ = false;
        if (!any || cold >= coldLimit + 0.2f) coldAlarm_ = false;
    }
    if (coldAlarm_) {
        live |= ALM_LOW_TEMP;
        char t[17];
        snprintf(t, sizeof t, "%.1fC < %.1fC", cold, coldLimit);
        detail(ALM_LOW_TEMP, t);
    }

    // Heat stop conditions. The ceiling is instant; runaway is setpoint-relative and needs a long soak so lag after a
    // heat cycle can't trip it; both probes offline leaves nothing to control on.
    const float setpointMax = s_.setpoint + s_.bandC / 2;
    if (any && hot > setpointMax + s_.runawayDeltaC) {
        if (!runawaySeen_) {
            runawaySeen_ = true;
            runawaySince_ = now;
        }
    } else {
        runawaySeen_ = false;
    }
    char why[17] = "";
    if (any && hot >= s_.overTemp) snprintf(why, sizeof why, "Over %.1fC", s_.overTemp);
    else if (offline[0] && offline[1]) snprintf(why, sizeof why, "Both probes off");
    else if (runawaySeen_ && now - runawaySince_ >= s_.runawayMin * 60000u)
        snprintf(why, sizeof why, "Runaway >%.1fC", setpointMax + s_.runawayDeltaC);
    heatTrip_ = why[0] != 0;

    if (heatTrip_) {
        r_.heatStopped = true;
        retrySeen_ = false;
        detail(ALM_HEAT_STOP, why);
    } else if (r_.heatStopped) {
        // Auto-reset once the cause has gone: 5, 10, then 15 min of all-clear, retried forever (no lockout).
        if (!retrySeen_) {
            retrySeen_ = true;
            retrySince_ = now;
        }
        const uint32_t cooldownMs = (autoResets_ == 0 ? 5u : autoResets_ == 1 ? 10u : 15u) * 60000u;
        const uint32_t done = now - retrySince_;
        if (done >= cooldownMs) {
            r_.heatStopped = false;
            retrySeen_ = false;
            ++autoResets_;
            lastAutoReset_ = now;
        } else {
            r_.heatRetryS = (cooldownMs - done + 999) / 1000;
            char t[17];
            snprintf(t, sizeof t, "OK, retry %u:%02u", static_cast<unsigned>(r_.heatRetryS / 60),
                     static_cast<unsigned>(r_.heatRetryS % 60));
            detail(ALM_HEAT_STOP, t);
        }
    } else if (autoResets_ && now - lastAutoReset_ >= 6u * 3600000u) {
        autoResets_ = 0;   // 6 h without a stop: the next incident starts at 5 min again
    }
    if (!r_.heatStopped || heatTrip_) r_.heatRetryS = 0;
    if (r_.heatStopped) live |= ALM_HEAT_STOP;

    // PI, one decision for both heaters, updated once per control period on the colder probe. The duty is the share
    // of each period both SSRs are on (leading edge). No derivative: the tank is far too slow for it to help.
    const uint32_t periodMs = (s_.ctrlPeriodS ? s_.ctrlPeriodS : 60) * 1000u;
    if (!s_.heatersEnabled) {   // switched off: no heat now, no learning from the cool-down, the integral kept
        r_.heatDuty = 0;
        onMs_ = 0;
        masterHold_ = false;
        settleTracking_ = dutyWasActive_ = stallArmed_ = false;
    } else if (!heatersWereOn_) {
        periodStart_ = now - periodMs;   // back on: a fresh PI decision now rather than at the end of the period
    }
    heatersWereOn_ = s_.heatersEnabled;
    if (now - periodStart_ >= periodMs) {
        periodStart_ = now;
        if (any && s_.heatersEnabled) {
            const float error = s_.setpoint - cold;
            const float dt = periodMs / 1000.0f;
            // anti-windup 1: don't integrate when it would push an already saturated output further. Heat-only, so
            // this matters both ways: a cold spell mustn't overshoot later, a warm room mustn't delay heat later.
            const float tentative = s_.heatIntegral + error * dt;
            const float out = s_.heaterKp * error + s_.heaterKi * tentative;
            if (!(out > 100.0f && error > 0) && !(out < 0.0f && error < 0)) s_.heatIntegral = tentative;
            // anti-windup 2: hard clamp on the integral term's share, so a Kp / Ki change can't act on stale state
            if (s_.heaterKi > 0.0001f)
                s_.heatIntegral = clampf(s_.heaterKi * s_.heatIntegral, kIntegralLowPct, kIntegralHighPct) / s_.heaterKi;
            else
                s_.heatIntegral = 0;
            r_.heatDuty = clampf(s_.heaterKp * error + s_.heaterKi * s_.heatIntegral, 0.0f, 100.0f);
        } else {
            r_.heatDuty = 0;   // nothing to trust: no heat, and no integral built on stale readings
        }
        r_.heatIntegralPct = s_.heaterKi * s_.heatIntegral;
        onMs_ = static_cast<uint32_t>(r_.heatDuty / 100.0f * periodMs);

        // Stall check (advisory, never stops heat): only while the loop is working flat out (duty over 80 %), as
        // steady-state upkeep duty never stops. Rolling: every window that shows a rise moves the baseline on, so
        // a slow but working heat-up never alarms; a full window with less than 0.15 C rise does.
        if (r_.heatDuty > kStrugglingPct && !r_.heatStopped) {
            if (!stallArmed_) {
                stallArmed_ = true;
                stallSince_ = now;
                stallStartT_ = cold;
            }
        } else {
            stallArmed_ = false;
        }

        // Kp auto-tune: when the duty falls back below 5 % (settled), track the peak; once it has turned over by
        // 0.05 C (or 30 min), nudge Kp down for overshoot past setpoint + band/2 beyond 0.05 C, up for less.
        const bool active = r_.heatDuty > kDemandArmPct;
        if (active) {
            dutyWasActive_ = true;
        } else if (dutyWasActive_) {
            dutyWasActive_ = false;
            settleTracking_ = true;
            settleSince_ = now;
            settlePeak_ = cold;
        }
        if (settleTracking_) {
            if (!any || r_.heatStopped || active || (latched_ & ALM_SSR_STUCK)) {
                settleTracking_ = false;   // bad or interrupted data: learn nothing
            } else {
                settlePeak_ = std::fmax(settlePeak_, cold);
                if (settlePeak_ - cold >= kSettleReversalC || now - settleSince_ >= kSettleMaxMs) {
                    const float overshoot = std::fmax(0.0f, settlePeak_ - setpointMax);
                    if (s_.heaterAutotune) {
                        const float adj = clampf((overshoot - kAutotuneTargetC) / kAutotuneTargetC, -1.0f, 1.0f);
                        s_.heaterKp = clampf(s_.heaterKp * (1.0f - kAutotuneRate * adj), kKpMin, kKpMax);
                        hal_.saveSettings(s_);
                    }
                    settleTracking_ = false;
                }
            }
        }
    }
    // Room heat needed (sent to Home Assistant over ReefNet): for 15 min the heaters have been at 90 % or more, or the
    // water has been 0.3 C or more under the setpoint, and all that time it hasn't risen 0.05 C over the last 10 min:
    // the heaters aren't winning. A warm-up after a water change is under the setpoint too, but rising, so it doesn't
    // ask, and a sudden dip only looks flat until the 10 min window has passed it. Off once the duty has stayed under
    // 60 % for 30 min. Measures the tank directly, so it needs no calibration, and also covers a failed heater (the
    // survivor runs harder). The PI is slow to reach 90 % on a big tank, hence the 0.3 C test as well.
    if (any && now - trendAt_ >= 60000u) {   // the control temperature once a minute, last 11 minutes
        trendAt_ = now;
        trend_[trendI_] = cold;
        trendI_ = (trendI_ + 1) % kTrendN;
        if (trendN_ < kTrendN) ++trendN_;
    }
    const bool flat = trendN_ >= kTrendN && cold - trend_[trendI_] < 0.05f;   // trend_[trendI_]: 10 min ago
    const bool working = any && s_.heatersEnabled && !r_.heatStopped && flat &&
                         (r_.heatDuty >= 90.0f || cold <= s_.setpoint - 0.3f);
    if (working) {
        if (!roomHighSeen_) {
            roomHighSeen_ = true;
            roomHighSince_ = now;
        }
        if (now - roomHighSince_ >= 900000u) r_.roomHeatNeeded = true;
    } else {
        roomHighSeen_ = false;
    }
    if (r_.roomHeatNeeded && any && r_.heatDuty < 60.0f) {
        if (!roomLowSeen_) {
            roomLowSeen_ = true;
            roomLowSince_ = now;
        }
        if (now - roomLowSince_ >= 1800000u) r_.roomHeatNeeded = false;
    } else {
        roomLowSeen_ = false;
    }

    if (r_.heatStopped || !r_.mainsOk) stallArmed_ = false;   // no mains, no heat: ALM_MAINS_* says why
    if (stallArmed_ && now - stallSince_ >= s_.stallMin * 60000u) {
        const float need = std::fmax(0.15f, std::fmin(0.2f, s_.bandC));
        if (cold - stallStartT_ < need) {
            latched_ |= ALM_HEAT_STALL;
            char t[17];
            snprintf(t, sizeof t, "Flat %u min", static_cast<unsigned>(s_.stallMin));
            detail(ALM_HEAT_STALL, t);
            stallArmed_ = false;   // re-arms on the next period for a fresh window
        } else {
            stallSince_ = now;
            stallStartT_ = cold;
        }
    }

    // integral saved every 5 min (not every period) so a restart carries on where it left off
    if (now - integralSavedAt_ >= kIntegralSaveMs) {
        integralSavedAt_ = now;
        if (s_.heatIntegral != integralSaved_) {
            integralSaved_ = s_.heatIntegral;
            hal_.saveSettings(s_);
        }
    }

    // The master relay is a mechanical relay, so it doesn't follow the SSRs' switching: on with any duty, off only
    // after 5 min at 0 %. A welded SSR is therefore cut 5 min after the loop stops asking for heat. It drops at once
    // on a heat stop.
    //
    // Stuck SSR check: during that 5 min hold the SSRs are off but the master is still closed. If the water keeps
    // climbing between minute 2 (past the coast from the last heat) and minute 5, hold after hold, adding up to 0.1 C,
    // an SSR is passing current.
    // Measured only while the master is closed, so a warm room (which keeps rising with it open) can't trip it.
    if (r_.heatDuty > 0) {
        masterHold_ = true;
        masterOffSeen_ = false;
        stuckBaseSet_ = false;
    } else {
        if (!masterOffSeen_) {
            masterOffSeen_ = true;
            masterOffSince_ = now;
            stuckBaseSet_ = false;
        }
        const uint32_t off = now - masterOffSince_;
        const bool closed = masterHold_ && r_.heatMaster;
        if (closed && any && !stuckBaseSet_ && off >= 120000u) {
            stuckBaseSet_ = true;
            stuckBase_ = cold;
        }
        if (off >= kMasterOffMs && masterHold_) {
            if (closed && stuckBaseSet_ && any) {
                // one hold is too short for a big tank to show much, so add up the rises of holds in a row; a hold
                // where the water didn't rise, or 2 h without a hold, starts the count again
                const float rise = cold - stuckBase_;
                if (rise <= 0.005f || now - lastHoldEnd_ > 7200000u) stuckRise_ = 0;
                if (rise > 0.005f) stuckRise_ += rise;
                lastHoldEnd_ = now;
                if (stuckRise_ >= 0.1f && !(latched_ & ALM_SSR_STUCK)) {
                    latched_ |= ALM_SSR_STUCK;
                    char t[17];
                    snprintf(t, sizeof t, "+%.2fC SSRs off", stuckRise_);
                    detail(ALM_SSR_STUCK, t);
                    stuckRise_ = 0;
                }
            }
            masterHold_ = false;
        }
    }

    // Relay mode (SSR stuck on, until Clear alarms): the master relay does plain on/off control across the band so
    // the heat carries on and the stuck SSR can't run away: on below setpoint - band/2, off at setpoint + band/2. The
    // PI and the other SSR keep running while it's closed. The ceiling and runaway stops still apply on top.
    r_.relayMode = latched_ & ALM_SSR_STUCK;
    if (r_.relayMode) {
        if (!any || cold >= setpointMax) relayOn_ = false;
        else if (cold < s_.setpoint - s_.bandC / 2) relayOn_ = true;
        r_.heatMaster = s_.heatersEnabled && !r_.heatStopped && qualified_ && relayOn_;
    } else {
        relayOn_ = false;
        r_.heatMaster = s_.heatersEnabled && !r_.heatStopped && qualified_ && masterHold_;
    }
    const bool on = r_.heatMaster && now - periodStart_ < onMs_;
    // The heaters are one unit and the probes a redundant pair: both SSRs follow the PI while either probe reads.
    // (Losing both probes is a heat stop, which has already opened the master relay.)
    r_.heat1 = r_.heat2 = on && any;
    hal_.relay(Relay::HeatMaster, r_.heatMaster);
    hal_.relay(Relay::Heat1, r_.heat1);
    hal_.relay(Relay::Heat2, r_.heat2);
}

void Controller::ato(uint32_t now, uint32_t& live) {
    const bool wasRunning = r_.atoRunning;
    // A fill band between the two floats: the low float going dry starts a top-up, which runs until the max float
    // trips (the board's Q6 also cuts the pump in hardware at that point), then waits for the low float again.
    const bool wet = hal_.sensor(Sensor::AtoMin);
    const bool full = hal_.sensor(Sensor::AtoMax);
    r_.atoMinWet = wet;

    if (wet) {
        lowSeen_ = false;
    } else if (!lowSeen_) {
        lowSeen_ = true;
        lowSince_ = now;
    }

    // low float dry but max float tripped can't happen with water: a stuck low float, or an unplugged / broken max
    // float (open reads tripped). 3 s allows for sloshing.
    if (!wet && full) {
        if (!conflictSeen_) {
            conflictSeen_ = true;
            conflictSince_ = now;
        }
        if (now - conflictSince_ >= 3000 && !(latched_ & ALM_ATO_FLOATS)) {
            latched_ |= ALM_ATO_FLOATS;
            detail(ALM_ATO_FLOATS, "Min dry, max hi");
        }
    } else {
        conflictSeen_ = false;
    }

    if (r_.atoRunning) {
        if (full || paused() || !s_.atoEnabled || atoLocked() || !inputsOk_) {   // frozen floats: stop rather than fill blind
            r_.atoRunning = false;
        } else if (now - atoStart_ >= s_.atoMaxRunS * 1000u) {
            latched_ |= ALM_ATO_TIMEOUT;   // max float never tripped: reservoir empty, float stuck or a leak
            char t[17];
            snprintf(t, sizeof t, "Ran %us: locked", static_cast<unsigned>(s_.atoMaxRunS));
            detail(ALM_ATO_TIMEOUT, t);
            r_.atoRunning = false;
        }
    } else if (inputsOk_ && lowSeen_ && !full && !paused() && s_.atoEnabled && !atoLocked() &&
               now - lowSince_ >= s_.atoLowDelayS * 1000u) {
        r_.atoRunning = true;
        atoStart_ = now;
    }
    r_.atoRunS = r_.atoRunning ? (now - atoStart_) / 1000 : 0;
    hal_.relay(Relay::AtoPump, r_.atoRunning);
    if (wasRunning && !r_.atoRunning) {   // a top-up ended: add what it pumped to the reservoir count, kept across restarts
        s_.atoUsedMl += static_cast<uint32_t>((now - atoStart_) / 60000.0f * s_.atoFlowMlMin + 0.5f);
        hal_.saveSettings(s_);
    }
    const float left = rodiLeftL();
    if (!std::isnan(left) && left < s_.atoReservoirL * 0.15f) {
        live |= ALM_RODI_LOW;
        char t[17];
        snprintf(t, sizeof t, "%.1f L left", left);
        detail(ALM_RODI_LOW, t);
    }
}

void Controller::stopRoller(uint32_t now, bool ok) {
    const int32_t moved = std::abs(hal_.rollerCount() - rollerStartCount_);
    r_.rollerRunning = false;
    rollerIdleSince_ = now;
    const float cpm = rollerCpm_;   // the diameter at the start of the advance (it hardly changes in 30 mm)
    if (cpm > 0) s_.rollUsedMm += static_cast<uint32_t>(moved * 1000.0f / cpm + 0.5f);
    if (ok) {
        ++r_.rollerAdvances;
        ++rollerTries_;
    }
    hal_.saveSettings(s_);   // keeps the fleece used across restarts
}

void Controller::roller(uint32_t now, uint32_t& live) {
    const bool high = hal_.sensor(Sensor::RollerFloat);
    const int32_t count = hal_.rollerCount();
    if (!s_.rollerEnabled) {   // switched off: finish nothing, start nothing
        if (r_.rollerRunning) stopRoller(now, false);
        rollerHighSeen_ = false;
        rollerTries_ = 0;
    } else if (r_.rollerRunning) {
        if (std::abs(count - rollerMoveCount_) >= 10) {
            rollerMoveCount_ = count;
            rollerMoveAt_ = now;
        }
        const int32_t target = static_cast<int32_t>(s_.rollerAdvanceMm * rollerCpm_ / 1000.0f);
        if (std::abs(count - rollerStartCount_) >= target) {
            stopRoller(now, true);
        } else if (now - rollerMoveAt_ >= 1500) {   // motor on, encoder still
            stopRoller(now, false);
            latched_ |= ALM_ROLLER;
            detail(ALM_ROLLER, "Jammed/no encodr");
        }
    } else if (!high) {
        rollerHighSeen_ = false;
        rollerTries_ = 0;
    } else {
        if (!rollerHighSeen_) {
            rollerHighSeen_ = true;
            rollerHighSince_ = now;
        }
        // float high for 1 s, and 3 s since the last advance for the water to drain through
        if (inputsOk_ && now - rollerHighSince_ >= 1000 && now - rollerIdleSince_ >= 3000 && !(latched_ & ALM_ROLLER)) {
            if (rollerTries_ >= s_.rollerMaxRuns) {   // the fleece moves but the water stays up
                latched_ |= ALM_ROLLER;
                detail(ALM_ROLLER, "Roll used up?");
            } else {
                r_.rollerRunning = true;
                rollerCpm_ = countsPerMetre();
                rollerStart_ = rollerMoveAt_ = now;
                rollerStartCount_ = rollerMoveCount_ = count;
            }
        }
    }
    hal_.motor(Motor::Roller, r_.rollerRunning ? 0.6f : 0.0f);

    if (s_.rollLengthM && rollLeftM() < 1.0f) {
        live |= ALM_ROLL_LOW;
        char t[17];
        snprintf(t, sizeof t, "%.1f m left", rollLeftM());
        detail(ALM_ROLL_LOW, t);
    }
}

void Controller::pumps(uint32_t now, uint32_t& live) {
    const GyreTargets g = gyreTargets(s_, now);
    r_.gyrePhase[0] = g.phase[0];
    r_.gyrePhase[1] = g.phase[1];
    // %, gyres ramp smoothly. After a dry run the return pump rests 10 min, then tries again (the sump may have
    // refilled); the alarm stays latched until it's cleared so an overnight dry run still shows.
    if (dryStop_ && now - dryStopAt_ >= 600000u) {
        dryStop_ = false;
        detail(ALM_PUMP_DRY, "Was dry: retried");
    }
    if (dryStop_) {
        const uint32_t left = (600000u - (now - dryStopAt_) + 999) / 1000;
        char t[17];
        snprintf(t, sizeof t, "Dry, retry %u:%02u", static_cast<unsigned>(left / 60), static_cast<unsigned>(left % 60));
        detail(ALM_PUMP_DRY, t);
    }
    const float pumpPct = dryStop_ || !s_.pumpEnabled ? 0.0f : static_cast<float>(s_.pumpPct);
    const float want[kDrives] = {pumpPct, s_.gyresEnabled ? g.pct[0] : 0.0f, s_.gyresEnabled ? g.pct[1] : 0.0f};
    static const Sensor faultIn[kDrives] = {Sensor::FaultP, Sensor::FaultA, Sensor::FaultB};
    static const uint32_t faultBit[kDrives] = {ALM_FAULT_P, ALM_FAULT_A, ALM_FAULT_B};
    static const char* const names[kDrives] = {" P", " A", " B"};
    char noSupply[17] = "No 24V:";

    for (int i = 0; i < kDrives; ++i) {
        const Motor m = static_cast<Motor>(i);
        const float pct = feeding_ ? 0.0f : want[i];
        r_.pct[i] = static_cast<uint8_t>(pct + 0.5f);
        hal_.motor(m, pct / 100.0f);
        r_.rpm[i] = hal_.rpm(m);
        const DriveInfo d = hal_.drive(m);
        r_.drive[i] = d;
        r_.watts[i] = d.monitor ? d.volts * d.amps : NAN;
        DriveRecovery& rc = rec_[i];
        if (!r_.pct[i]) {   // an idle drive's fault line means nothing (it reads faulted without 24 V)
            rc.faulted = false;
            continue;
        }
        if (d.monitor && d.volts < 18.0f) {
            live |= ALM_NO_24V;
            const size_t n = strlen(noSupply);
            snprintf(noSupply + n, sizeof noSupply - n, "%s", names[i]);
            rc.faulted = false;
        } else if (hal_.sensor(faultIn[i]) && d.present && !d.gateFault &&
                   (d.ctrlFault & ~(mcf::CF_CONTROLLER_FAULT | mcf::CF_I2C_CRC)) == 0 && (d.ctrlFault & mcf::CF_I2C_CRC)) {
            // a corrupted I2C packet: the chip dropped it and kept driving (CRC_ERR_MODE report only), but holds nFAULT
            // low until cleared. Not a drive fault: clear it at once, no alarm.
            hal_.clearDriveFault(m);
        } else if (hal_.sensor(faultIn[i])) {
            // Latched, so a stall that sorted itself out overnight still shows. The chip retries lock faults itself
            // (5 s apart, 7 tries); if it is still faulted the firmware clears it, backing off, and keeps trying.
            live |= faultBit[i];
            latched_ |= faultBit[i];
            const char* why = mcf::faultText(d.gateFault, d.ctrlFault);
            detail(faultBit[i], *why ? why : d.present ? "No reason given" : "Chip not found");
            static const uint32_t kClearAfterS[] = {60, 120, 300, 600, 900};   // then every 15 min
            const auto wait = [](uint8_t n) { return 1000u * kClearAfterS[n < 4 ? n : 4]; };
            if (!rc.faulted) {
                rc.faulted = true;
                rc.nextClear = now + wait(rc.clears);
            } else if (reached(now, rc.nextClear)) {
                hal_.clearDriveFault(m);
                if (rc.clears < 255) ++rc.clears;
                rc.nextClear = now + wait(rc.clears);
            }
            rc.okSince = now;
        } else {
            if (rc.faulted && rc.clears) {
                char t[17];
                snprintf(t, sizeof t, "Auto-cleared x%u", static_cast<unsigned>(rc.clears));
                detail(faultBit[i], t);
            }
            rc.faulted = false;
            if (rc.clears && now - rc.okSince >= 600000u) rc.clears = 0;   // 10 min healthy: start the back-off afresh
        }
    }
    if (live & ALM_NO_24V) detail(ALM_NO_24V, noSupply);

    // return flow
    r_.flow = hal_.flowLpm();
    const uint8_t pump = r_.pct[0];
    if (pump >= 20 && r_.flow < 1.0f) {
        if (!noFlowSeen_) {
            noFlowSeen_ = true;
            noFlowSince_ = now;
        }
        if (now - noFlowSince_ >= 15000) {
            live |= ALM_NO_FLOW;
            detail(ALM_NO_FLOW, "Flow < 1 L/min");
        }
    } else {
        noFlowSeen_ = false;
    }

    // dry run: the pump draws much less power with no water (needs Settings::pumpMinWatts set for the pump)
    if (!pump) pumpOnSince_ = now;
    const float w = r_.watts[0];
    if (s_.pumpMinWatts > 0 && pump >= 20 && now - pumpOnSince_ >= 30000 && !std::isnan(w) && w < s_.pumpMinWatts) {
        if (!dryLowSeen_) {
            dryLowSeen_ = true;
            dryLowSince_ = now;
        }
        if (now - dryLowSince_ >= 10000) {   // stop it before it cooks its bearing
            latched_ |= ALM_PUMP_DRY;
            dryStop_ = true;
            dryStopAt_ = now;
            dryLowSeen_ = false;
        }
    } else {
        dryLowSeen_ = false;
    }
}

void Controller::skimmer(uint32_t now, uint32_t& live) {
    // Overflow float at the level where the skimmer would overflow: off at once (1 s against ripples), and back on
    // only after the level has been normal for the skimmer restart delay.
    const bool high = s_.skimmerFloat && inputsOk_ && hal_.sensor(Sensor::SkimmerFloat);
    // a frozen float can't be trusted: cut the skimmer (fail-safe, like an unplugged float) under ALM_INPUTS, and
    // restart it only after the full delay once the inputs are back
    const bool blind = s_.skimmerFloat && !inputsOk_;
    if (blind) skimmerHoldUntil_ = now + s_.skimmerDelayS * 1000u;
    // the return pump switched off: as in feed mode, wait the restart delay once it's back on
    if (!s_.pumpEnabled) skimmerHoldUntil_ = now + s_.skimmerDelayS * 1000u;
    if (high) {
        if (!skimHighSeen_) {
            skimHighSeen_ = true;
            skimHighSince_ = now;
        }
        if (now - skimHighSince_ >= 1000) {
            if (!r_.skimmerHigh) detail(ALM_SKIM_HIGH, "Sump at skim lvl");
            r_.skimmerHigh = true;
            latched_ |= ALM_SKIM_HIGH;
        }
    } else {
        skimHighSeen_ = false;
    }
    if (r_.skimmerHigh) {
        live |= ALM_SKIM_HIGH;
        if (high) skimmerHoldUntil_ = now + s_.skimmerDelayS * 1000u;   // restart delay counts from the last high
        else if (reached(now, skimmerHoldUntil_)) r_.skimmerHigh = false;
    }
    r_.skimmerOn = s_.skimmerEnabled && !paused() && !r_.skimmerHigh && !blind && reached(now, skimmerHoldUntil_);
    r_.skimmerWaitS = (paused() || !s_.skimmerEnabled || r_.skimmerOn) ? 0 : (skimmerHoldUntil_ - now + 999) / 1000;
    hal_.relay(Relay::Skimmer, r_.skimmerOn);
}

void Controller::led(uint32_t now) {
    uint32_t rgb;
    if (alarms()) rgb = (now / 500) % 2 ? 0x400000 : 0;   // blinking red
    else if (feeding_) rgb = 0x000040;                    // blue
    else rgb = 0x001800;                                  // dim green
    if (rgb == ledRgb_) return;
    ledRgb_ = rgb;
    hal_.statusLed(static_cast<uint8_t>(rgb >> 16), static_cast<uint8_t>(rgb >> 8), static_cast<uint8_t>(rgb));
}

}  // namespace reef
