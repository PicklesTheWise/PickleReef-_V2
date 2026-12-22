// Gyre wave patterns: turn the settings and the time into a speed for each gyre. New modes go here.
//
// Alternate and Pulse run each gyre through the same cycle:
//   ramp up (low % -> its own %) | hold | ramp down | pause at the low %   ... repeat
// Gyre B runs the same cycle as A, started later by (100 % - overlap) of A's active time (ramp + hold + ramp).
// Overlap 0 %: B starts as A finishes; 100 %: together. Alternate and Pulse keep their own overlap
// (defaults 50 % and 100 %, so Pulse starts out with both gyres together).
#pragma once
#include <cstdint>

#include "settings.h"

namespace reef {

enum class GyreMode : uint8_t { Constant, Alternate, Pulse, Count };
const char* gyreModeName(GyreMode m);   // at most 10 characters

enum class GyrePhase : uint8_t { Steady, Up, Hold, Down, Pause };
const char* gyrePhaseName(GyrePhase p);   // at most 5 characters

struct GyreTargets {
    float pct[2] = {};   // gyre A, gyre B, 0..100
    GyrePhase phase[2] = {GyrePhase::Steady, GyrePhase::Steady};
};

GyreTargets gyreTargets(const Settings& s, uint32_t nowMs);

}  // namespace reef
