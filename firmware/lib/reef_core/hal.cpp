#include "hal.h"

#include <cstring>

namespace reef {

void Hal::loadSettings(Settings& s) {
    auto* bytes = reinterpret_cast<uint8_t*>(&s);
    for (int i = 0; i < kSettingFieldCount; ++i) {
        const SettingField& f = kSettingFields[i];
        uint8_t v[8];
        if (f.size <= sizeof v && loadValue(f.key, v, f.size)) memcpy(bytes + f.offset, v, f.size);
    }
    stored_ = s;   // a key that isn't stored yet is written the first time its value changes
}

void Hal::saveSettings(const Settings& s) {
    const auto* now = reinterpret_cast<const uint8_t*>(&s);
    auto* was = reinterpret_cast<uint8_t*>(&stored_);
    for (int i = 0; i < kSettingFieldCount; ++i) {
        const SettingField& f = kSettingFields[i];
        if (memcmp(now + f.offset, was + f.offset, f.size) == 0) continue;   // unchanged: no flash write
        saveValue(f.key, now + f.offset, f.size);
        memcpy(was + f.offset, now + f.offset, f.size);
    }
}

}  // namespace reef
