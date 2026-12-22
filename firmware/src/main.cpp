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
