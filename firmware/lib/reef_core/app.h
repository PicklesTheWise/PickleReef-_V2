// The whole controller: settings + control logic + LCD menu, running on any Hal.
#pragma once
#include "controller.h"
#include "hal.h"
#include "hublink.h"
#include "settings.h"
#include "ui.h"

namespace reef {

class App {
public:
    explicit App(Hal& hal) : hal_(hal), ctl(hal, settings), ui(hal, ctl, settings), net(hal, ctl, settings) {}
    void begin() {
        hal_.loadSettings(settings);
        ctl.begin();
        ui.begin();
    }
    void tick() {   // every ~20 ms
        ctl.tick();
        ui.tick();
        net.tick();
    }

private:
    Hal& hal_;

public:
    Settings settings;
    Controller ctl;
    Ui ui;
    HubLink net;
};

}  // namespace reef
