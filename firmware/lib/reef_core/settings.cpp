// Storage keys for the settings (see settings.h). Never reuse a key for a different meaning or type.
#include "settings.h"

namespace reef {

#define F(member, key)                                                                     \
    SettingField {                                                                         \
        key, static_cast<uint16_t>(offsetof(Settings, member)),                            \
            static_cast<uint8_t>(sizeof(Settings::member))                                 \
    }
static_assert(sizeof(Settings) < 65536, "offsets are 16 bit");

namespace {
constexpr SettingField kFields[] = {
    F(setpoint, "setpoint"),
    F(bandC, "bandC"),
    F(heaterKp, "heaterKp"),
    F(heaterKi, "heaterKi"),
    F(ctrlPeriodS, "ctrlPeriodS"),
    F(heaterAutotune, "heaterAutotune"),
    F(oneProbeStart, "oneProbeStart"),
    F(heatIntegral, "heatIntegral"),
    F(overTemp, "overTemp"),
    F(runawayDeltaC, "runawayDeltaC"),
    F(runawayMin, "runawayMin"),
    F(lowTempDeltaC, "lowTempDeltaC"),
    F(lowTempMin, "lowTempMin"),
    F(probeTolC, "probeTolC"),
    F(probeTimeoutS, "probeTimeoutS"),
    F(stallMin, "stallMin"),
    F(pumpPct, "pumpPct"),
    F(gyreAPct, "gyreAPct"),
    F(gyreBPct, "gyreBPct"),
    F(gyreMode, "gyreMode"),
    F(gyreRampS, "gyreRampS"),
    F(gyreHoldS, "gyreHoldS"),
    F(gyrePauseS, "gyrePauseS"),
    F(gyreOverlapPct, "gyreOverlap"),
    F(pulseOverlapPct, "pulseOverlap"),
    F(gyreMinPct, "gyreMinPct"),
    F(feedMinutes, "feedMinutes"),
    F(pumpMinWatts, "pumpMinWatts"),
    F(atoMaxRunS, "atoMaxRunS"),
    F(atoLowDelayS, "atoLowDelayS"),
    F(skimmerDelayS, "skimmerDelayS"),
    F(atoReservoirL, "atoReservoirL"),
    F(atoFlowMlMin, "atoFlowMlMin"),
    F(atoUsedMl, "atoUsedMl"),
    F(rollerAdvanceMm, "rollerAdvMm"),
    F(rollerMaxRuns, "rollerMaxRuns"),
    F(rollerCountsPerRev, "rollerCntPerRev"),
    F(rollCoreMm, "rollCoreMm"),
    F(rollFullMm, "rollFullMm"),
    F(rollLengthM, "rollLengthM"),
    F(rollUsedMm, "rollUsedMm"),
    F(heatersEnabled, "heatersEnabled"),
    F(pumpEnabled, "pumpEnabled"),
    F(gyresEnabled, "gyresEnabled"),
    F(atoEnabled, "atoEnabled"),
    F(skimmerEnabled, "skimmerEnabled"),
    F(rollerEnabled, "rollerEnabled"),
    F(outletOn, "outletOn"),
    F(skimmerFloat, "skimmerFloat"),
};
#undef F
constexpr int len(const char* k) {
    int n = 0;
    while (k[n]) ++n;
    return n;
}
constexpr bool same(const char* a, const char* b) {
    int i = 0;
    for (; a[i] && a[i] == b[i]; ++i) {}
    return a[i] == b[i];
}
constexpr bool keysOk() {
    constexpr int n = sizeof kFields / sizeof kFields[0];
    for (int i = 0; i < n; ++i) {
        if (len(kFields[i].key) == 0 || len(kFields[i].key) > 15) return false;   // NVS key limit
        for (int j = i + 1; j < n; ++j)
            if (same(kFields[i].key, kFields[j].key)) return false;
    }
    return true;
}
static_assert(keysOk(), "a settings key is empty, longer than 15 characters or used twice");
}  // namespace

const SettingField* const kSettingFields = kFields;
const int kSettingFieldCount = sizeof kFields / sizeof kFields[0];

}  // namespace reef
