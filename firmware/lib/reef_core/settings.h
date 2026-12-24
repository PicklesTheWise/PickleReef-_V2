// User settings. Each one is stored under its own key (NVS on the ESP32, a file in the simulator; see kSettingFields
// in settings.cpp), so a firmware update keeps every value it still knows and new ones start at their defaults.
#pragma once
#include <cstddef>
#include <cstdint>

namespace reef {

struct Settings {
    // Heaters (PickleHeat logic): both heaters run as one unit on the colder of the two redundant probes, driven by
    // a PI loop that time-proportions the SSRs.
    float setpoint = 25.5f;        // deg C, the PI target
    float bandC = 0.2f;            // tolerance band around the setpoint (not a switch point): runaway, stall, auto-tune
    float heaterKp = 40.0f;        // % duty per deg C of error (auto-tuned when heaterAutotune is on)
    float heaterKi = 0.02f;        // % duty per deg C second
    uint16_t ctrlPeriodS = 60;     // PI update and time-proportioning window
    bool heaterAutotune = true;    // nudge Kp down after an overshoot, up after a settle with none
    bool oneProbeStart = true;     // power-up: heat on one probe if the other hasn't read by the probe timeout
    float heatIntegral = 0;        // PI integral (deg C s), saved every 5 min so a restart doesn't relearn it
    float overTemp = 27.5f;        // the hotter probe at or above this: instant heat stop (absolute ceiling)
    float runawayDeltaC = 1.0f;    // the hotter probe above setpoint + band/2 + this ...
    uint8_t runawayMin = 15;       // ... for this long: heat stop (a welded SSR, or the room heating the tank)
    float lowTempDeltaC = 1.0f;    // the colder probe this far under the setpoint ...
    uint8_t lowTempMin = 10;       // ... for this long: low temp alarm (clears 0.2 C above that)
    float probeTolC = 0.7f;       // probes further apart than this: mismatch alarm (heating carries on)
    uint8_t probeTimeoutS = 45;    // no reading from a probe this long: it's offline and its heater SSR is off
    uint16_t stallMin = 240;       // duty over 80 % this long without a 0.15 C rise: "no heat rise" alarm

    uint8_t pumpPct = 80;          // return pump speed
    uint8_t gyreAPct = 50;
    uint8_t gyreBPct = 50;
    uint8_t gyreMode = 0;          // GyreMode (gyre.h): constant, alternate, pulse
    // alternate / pulse cycle: ramp up, hold, ramp down, pause at the low % before repeating
    uint16_t gyreRampS = 10;
    uint16_t gyreHoldS = 10;
    uint16_t gyrePauseS = 10;
    uint8_t gyreOverlapPct = 50;   // alternate: B starts after (100 - overlap) % of A's ramp + hold + ramp
    uint8_t pulseOverlapPct = 100; // the same for pulse: 100 % pulses both together, lower pulses A then B
    uint8_t gyreMinPct = 20;       // the low level (above 0 so the motors don't stop and restart every cycle)
    uint8_t feedMinutes = 10;      // feed mode pauses the pumps and the skimmer this long
    float pumpMinWatts = 0;        // return pump drawing less than this while running: dry-run alarm (0 = off)

    uint16_t atoMaxRunS = 120;     // a top-up (low float dry -> max float) longer than this locks the ATO out
    uint16_t atoLowDelayS = 5;     // ATO_MIN must read low this long before a top-up starts (ripples)
    // RO/DI reservoir: the litres pumped are worked out from the ATO run time at atoFlowMlMin (time the pump filling
    // a jug to set it); under 15 % left raises "RO/DI low". "ATO refilled" in the menu starts it again from full.
    uint16_t atoReservoirL = 20;   // reservoir size (0 = don't track)
    uint16_t atoFlowMlMin = 500;   // ATO pump delivery
    uint32_t atoUsedMl = 0;        // pumped since "ATO refilled"
    uint16_t skimmerDelayS = 120;  // skimmer stays off this long after power-up or feed mode

    // roller: advances by a length of fleece measured on the encoder. The encoder is on the supply roll's shaft, so the
    // fleece per revolution shrinks as the roll empties: the roll's diameter is worked out from the fleece left,
    // between rollFullMm (a new roll) and rollCoreMm (empty). With no roll length set it uses the full diameter, which
    // can only under-feed (the float then asks again) rather than waste fleece.
    uint16_t rollerAdvanceMm = 30;      // one advance
    uint8_t rollerMaxRuns = 5;          // float still high after this many advances in a row: alarm (roll used up?)
    uint16_t rollerCountsPerRev = 2400; // 600 p/r encoder, x4 quadrature
    uint16_t rollCoreMm = 25;           // outside diameter of the empty core
    uint16_t rollFullMm = 100;          // outside diameter of a new roll (measure one)
    uint16_t rollLengthM = 30;          // length of a new roll (0 = don't track)
    uint32_t rollUsedMm = 0;            // fleece used since "New roll"

    // on / off switches (front-panel settings, saved so a pump stopped for maintenance stays stopped through a
    // power cut). Return pump off pauses the skimmer and ATO as feed mode does (the sump rises with the return off).
    bool heatersEnabled = true;    // off: master relay open, PI frozen; the temperature alarms still watch
    bool pumpEnabled = true;
    bool gyresEnabled = true;
    bool atoEnabled = true;
    bool skimmerEnabled = true;
    bool rollerEnabled = true;

    bool outletOn = false;         // general-purpose outlet
    bool skimmerFloat = true;      // J22 skimmer overflow float in use; off only until it is fitted (unplugged = tripped)
};

// Where each setting is stored. Keys are at most 15 characters and must never be reused for something else: to change
// a setting's meaning or type, give it a new key (the old value is then ignored).
struct SettingField {
    const char* key;
    uint16_t offset;
    uint8_t size;
};
extern const SettingField* const kSettingFields;
extern const int kSettingFieldCount;

}  // namespace reef
