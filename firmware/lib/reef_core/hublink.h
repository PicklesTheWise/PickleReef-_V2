// The controller as a ReefNet module (reefnet.v2, see Projects/ReefNet/SPEC.md). This file only describes it: its
// subsystems with their sensors, settings and alarms, and its commands. The shared ReefNet library builds the frames,
// validates `set` and re-sends everything after a reconnect.
//
// Keys are what the hub and Home Assistant use to name things, so never rename one; labels can change freely.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>

#include "ReefNet.h"
#include "controller.h"
#include "hal.h"
#include "settings.h"

namespace reef {

constexpr const char* kModuleId = "PickleReef.Controller";
constexpr const char* kFirmwareVersion = "0.2.0";

class HubLink : public reefnet::Handler {
public:
    HubLink(Hal& hal, Controller& ctl, Settings& s);
    void tick();   // every app tick
    uint32_t sent() const { return module_ ? module_->framesSent() : 0; }
    size_t helloSize() { return module_ ? module_->helloSize() : 0; }

    // reefnet::Handler
    const char* status(int index, reefnet::Values& out) override;
    bool alarm(int index, char* detail, size_t n) override;
    const char* command(const char* name, const reefnet::Args& args) override;
    const char* checkSettings() override;
    void settingsChanged() override;

private:
    Hal& hal_;
    Controller& ctl_;
    Settings& s_;
    std::unique_ptr<reefnet::Module> module_;   // empty when the HAL has no network

    reefnet::Setting heater_[16], pump_[4], gyres_[10], ato_[5], roller_[7], skimmer_[3], outlet_[1];
    reefnet::Subsystem subsystems_[8];
    reefnet::Description desc_;
};

}  // namespace reef
