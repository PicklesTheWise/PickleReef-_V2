// PickleReef V2 control board firmware.
#include <Arduino.h>

#include "app.h"
#include "console.h"
#include "hal_esp32.h"

static Esp32Hal hal;
static reef::App app(hal);

void setup() {
    Serial.begin(115200);
    hal.begin();
    app.begin();
    // The loop task on the task watchdog (sdkconfig: 5 s, panic = restart). A hung loop would otherwise freeze every
    // output, heater SSRs included; the restart puts them all off and raises ALM_RESTART. The core feeds it after
    // each loop(); the slowest pass (a drive chip search with a stuck channel) is well under 1 s.
    enableLoopWDT();
    Serial.println("PickleReef V2 control board. Type help for the drive console.");
}

void loop() {
    static uint32_t next = 0;
    hal.poll();
    consolePoll(hal);
    const uint32_t now = millis();
    if (static_cast<int32_t>(now - next) >= 0) {
        next = now + 20;
        app.tick();
    }
    delay(1);
}
