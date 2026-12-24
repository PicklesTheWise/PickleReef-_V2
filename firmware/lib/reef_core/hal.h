// Hardware abstraction: everything the core logic is allowed to touch. The ESP32 build implements it with the real
// pins (src/hal_esp32.cpp); the desktop simulator implements it with a simulated tank (sim/sim_main.cpp).
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "ReefNet.h"
#include "settings.h"

namespace reef {

enum class Relay : uint8_t { HeatMaster, Heat1, Heat2, Skimmer, Outlet, AtoPump, Count };
enum class Motor : uint8_t { ReturnPump, GyreA, GyreB, Roller, Count };   // speed 0..1; the first three are drives
constexpr int kDrives = 3;
enum class Sensor : uint8_t {
    AtoMin,       // true = water at or above the ATO low float (false = top up)
    AtoMax,       // true = overfill float tripped (the hardware also cuts the ATO pump)
    RollerFloat,  // true = water backed up behind the roller: advance the fleece
    SkimmerFloat, // true = sump up at the skimmer's overflow level (J22): skimmer off
    FaultA,       // true = gyre A drive reports a fault (nFAULT low)
    FaultB,
    FaultP,       // return pump drive
    MainsOk,      // true = mains present on the mains board, after its F1 (MAINS_OK, mains link pin 8, low there)
    Count
};
enum class Probe : uint8_t { Heater1, Heater2, Ambient, Count };

// One brushless drive block: MCF8316D plus the INA226 on its supply
struct DriveInfo {
    bool present = false;         // the MCF8316D answers on its mux channel
    bool monitor = false;         // the INA226 answers
    float volts = NAN, amps = NAN;
    uint32_t gateFault = 0;       // MCF8316D GATE_DRIVER_FAULT_STATUS
    uint32_t ctrlFault = 0;       // MCF8316D CONTROLLER_FAULT_STATUS
    uint16_t state = 0;           // MCF8316D ALGORITHM_STATE
};

class Hal {
public:
    virtual ~Hal() = default;
    virtual uint32_t millis() = 0;
    virtual void relay(Relay r, bool on) = 0;
    virtual void motor(Motor m, float speed) = 0;
    virtual bool sensor(Sensor s) = 0;               // logical state, polarity already applied
    virtual int menuTurn() = 0;                      // menu knob: detents turned since the last call (+ = clockwise)
    virtual bool menuPressed() = 0;                  // menu knob pushed in: true while held
    virtual float temperature(Probe p) = 0;          // deg C, NAN when the probe is missing
    virtual float flowLpm() = 0;                     // return flow, L/min
    virtual uint32_t rpm(Motor m) = 0;               // from the drive's FG output; 0 for the roller
    virtual int32_t rollerCount() = 0;               // roller encoder, x4 quadrature counts (sign = direction)
    virtual bool inputsOk() { return true; }        // the float / fault inputs are fresh (IO expander answering)
    virtual const char* faultRestart() { return nullptr; }   // why this boot followed a hang or a crash, else nullptr
    virtual DriveInfo drive(Motor m) = 0;            // ReturnPump, GyreA or GyreB
    virtual void clearDriveFault(Motor m) = 0;       // CLR_FLT on one drive chip (harmless on a healthy one)
    void clearDriveFaults() {
        for (int i = 0; i < kDrives; ++i) clearDriveFault(static_cast<Motor>(i));
    }
    // A finished 128 x 64 frame for the OLED (layout in screen.h), sent only when it changed. The ESP32 copies it and
    // sends the changed parts; the simulator draws it.
    virtual void display(const uint8_t* frame) = 0;
    virtual void statusLed(uint8_t r, uint8_t g, uint8_t b) = 0;

    // The ReefNet link to the hub (the shared ReefNet library; reefnet.cpp describes the controller to it).
    // nullptr = no network: the controller runs exactly the same.
    virtual reefnet::Link* netLink() { return nullptr; }

    // Persistent key-value store (NVS on the ESP32). loadValue is true only if the key holds exactly n bytes.
    virtual bool loadValue(const char* key, void* data, size_t n) = 0;
    virtual void saveValue(const char* key, const void* data, size_t n) = 0;

    // Settings, one key each (hal.cpp): load fills every key that's stored and leaves the rest at their defaults;
    // save writes only the values that changed since the last load or save.
    void loadSettings(Settings& s);
    void saveSettings(const Settings& s);

private:
    Settings stored_;   // what the store holds
};

}  // namespace reef
