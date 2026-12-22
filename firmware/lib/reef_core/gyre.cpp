#include "gyre.h"

namespace reef {

const char* gyreModeName(GyreMode m) {
    switch (m) {
        case GyreMode::Constant: return "Constant";
        case GyreMode::Alternate: return "Alternate";
        case GyreMode::Pulse: return "Pulse";
        default: return "?";
    }
}

const char* gyrePhaseName(GyrePhase p) {
    switch (p) {
        case GyrePhase::Up: return "up";
        case GyrePhase::Hold: return "hold";
        case GyrePhase::Down: return "down";
        case GyrePhase::Pause: return "pause";
        default: return "on";
    }
}

namespace {

// one gyre's speed at time t (ms) into its cycle
float cycle(uint32_t t, uint32_t ramp, uint32_t hold, float low, float high, GyrePhase& phase) {
    if (t < ramp) {
        phase = GyrePhase::Up;
        return low + (high - low) * t / ramp;
    }
    t -= ramp;
    if (t < hold) {
        phase = GyrePhase::Hold;
        return high;
    }
    t -= hold;
    if (t < ramp) {
        phase = GyrePhase::Down;
        return high - (high - low) * t / ramp;
    }
    phase = GyrePhase::Pause;
    return low;
}

}  // namespace

GyreTargets gyreTargets(const Settings& s, uint32_t nowMs) {
    GyreTargets t;
    const float high[2] = {static_cast<float>(s.gyreAPct), static_cast<float>(s.gyreBPct)};
    const GyreMode mode = static_cast<GyreMode>(s.gyreMode);
    const uint32_t ramp = s.gyreRampS * 1000u, hold = s.gyreHoldS * 1000u, pause = s.gyrePauseS * 1000u;
    const uint32_t active = 2 * ramp + hold, period = active + pause;

    if ((mode != GyreMode::Alternate && mode != GyreMode::Pulse) || period == 0) {
        t.pct[0] = high[0];
        t.pct[1] = high[1];
        return t;
    }
    // B's delay behind A
    uint32_t overlap = mode == GyreMode::Alternate ? s.gyreOverlapPct : s.pulseOverlapPct;
    if (overlap > 100) overlap = 100;
    const uint32_t delay = static_cast<uint32_t>(static_cast<uint64_t>(active) * (100 - overlap) / 100);
    const uint32_t start[2] = {0, delay % period};
    for (int i = 0; i < 2; ++i) {
        const float low = s.gyreMinPct < high[i] ? s.gyreMinPct : high[i];   // never above the gyre's own %
        const uint32_t into = static_cast<uint32_t>((static_cast<uint64_t>(nowMs) + period - start[i]) % period);
        t.pct[i] = cycle(into, ramp, hold, low, high[i], t.phase[i]);
    }
    return t;
}

}  // namespace reef
