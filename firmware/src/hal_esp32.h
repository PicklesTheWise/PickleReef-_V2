// The control board behind reef::Hal.
#pragma once
#include <Arduino.h>
#include <DallasTemperature.h>
#include <OneWire.h>

#include "drive_chips.h"
#include "hal.h"
#include "oled.h"
#include "ReefNetWiFi.h"

class Esp32Hal : public reef::Hal {
public:
    void begin();
    void poll();   // call every loop: expander, drives, temperatures, pulse rates, display retry

    uint32_t millis() override { return ::millis(); }
    void relay(reef::Relay r, bool on) override;
    void motor(reef::Motor m, float speed) override;
    bool sensor(reef::Sensor s) override;
    int menuTurn() override;
    bool menuPressed() override;
    float temperature(reef::Probe p) override { return temps_[static_cast<int>(p)]; }
    float flowLpm() override { return flowLpm_; }
    uint32_t rpm(reef::Motor m) override;
    int32_t rollerCount() override;
    bool inputsOk() override { return ::millis() - lastExpanderOk_ < 1000; }
    const char* faultRestart() override;
    reef::DriveInfo drive(reef::Motor m) override;
    void clearDriveFault(reef::Motor m) override;
    void display(const uint8_t* frame) override;
    void statusLed(uint8_t r, uint8_t g, uint8_t b) override;
    bool loadValue(const char* key, void* data, size_t n) override;
    void saveValue(const char* key, const void* data, size_t n) override;
    reefnet::Link* netLink() override { return &link_; }   // ReefNet: Wi-Fi + hub WebSocket, in its own task

    // for the serial console
    struct Drive {
        Mcf8316 mcf;
        Ina226 ina;
        reef::DriveInfo info;
        bool configured = false;   // the reliability profile (mcf::kProfile) is in the chip's shadow registers
        bool commanded = false;    // the controller has set a speed since boot: until then the chip keeps its own
        uint32_t lastFind = 0, lastIna = 0, lastCheck = 0;
        float speed = 0;
    };
    Drive& driveBlock(int i) { return drives_[i]; }   // indexed by Motor: 0 return pump, 1 gyre A, 2 gyre B
    bool driveConfigure(int i);                         // the reliability profile (+ FG divider) into the shadow registers
    bool profileOk(int i, int& bad);                    // every profile field as wanted? bad = first wrong entry

private:
    bool readExpander();
    bool writeExpanderOutputs();   // outlet relay and roller direction (expander P14 / P15)
    void pollDrive(int i, uint32_t now);
    bool port(uint8_t b) const { return (ports_ >> b) & 1u; }

    uint16_t ports_ = 0xFFFF;   // TCA9555 inputs, last good read (all high = nothing pressed, no faults)
    uint32_t lastExpanderOk_ = 0;   // when ports_ was last read
    uint16_t expOut_ = 0;           // expander output bits (pins::EXP_OUTLET, EXP_ROLLER_DIR)
    uint32_t lastExpOut_ = 0;
    uint32_t lastExpander_ = 0, lastTemps_ = 0, lastRates_ = 0, lastLcdTry_ = 0, lastDrive_ = 0;
    uint32_t lastKnob_ = 0;   // last menu knob turn or press: the display dims after a long idle
    int nextDrive_ = 0;

    OneWire ow_[3];
    DallasTemperature ds_[3];
    float temps_[3] = {NAN, NAN, NAN};

    float flowLpm_ = 0;
    uint32_t rpm_[3] = {};
    int menuUsed_ = 0;   // menu encoder counts already turned into detents
    uint32_t lastTach_[3] = {};
    int lastFlow_ = 0;

    Drive drives_[3] = {{Mcf8316(2), Ina226(2)}, {Mcf8316(0), Ina226(0)}, {Mcf8316(1), Ina226(1)}};

    Oled lcd_;
    reefnet::WiFiLink link_;
    uint8_t frame_[1024] = {};   // the UI's last frame, re-sent if the display is plugged in late
    bool haveFrame_ = false;
};
