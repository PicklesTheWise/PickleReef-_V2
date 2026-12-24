#include "hal_esp32.h"

#include <Preferences.h>
#include <esp_system.h>
#include <driver/pulse_cnt.h>

#include "i2c_bus.h"
#include "mcf8316_regs.h"
#include "pins.h"

using namespace reef;

namespace {

// tach (FG) counters: return pump, gyre A, gyre B (indexed by Motor). The two encoders and the flow use PCNT units.
volatile uint32_t gTach[3] = {};
void IRAM_ATTR countPulse(void* arg) {
    volatile uint32_t* c = static_cast<volatile uint32_t*>(arg);
    *c = *c + 1;
}

pcnt_unit_handle_t gEncoder = nullptr, gMenu = nullptr, gFlow = nullptr;

// a PCNT unit that keeps counting past its limits (accum_count)
pcnt_unit_handle_t pcntUnit() {
    pcnt_unit_config_t cfg = {};
    cfg.low_limit = -30000;
    cfg.high_limit = 30000;
    cfg.flags.accum_count = 1;
    pcnt_unit_handle_t u = nullptr;
    if (pcnt_new_unit(&cfg, &u) != ESP_OK) return nullptr;
    pcnt_unit_add_watch_point(u, cfg.low_limit);
    pcnt_unit_add_watch_point(u, cfg.high_limit);
    pcnt_glitch_filter_config_t f = {};
    f.max_glitch_ns = 1000;
    pcnt_unit_set_glitch_filter(u, &f);
    return u;
}

void pcntStart(pcnt_unit_handle_t u) {
    pcnt_unit_enable(u);
    pcnt_unit_clear_count(u);
    pcnt_unit_start(u);
}

pcnt_unit_handle_t setupQuadrature(uint8_t pinA, uint8_t pinB) {   // x4 quadrature counter
    pcnt_unit_handle_t u = pcntUnit();
    if (!u) return nullptr;
    pcnt_chan_config_t a = {}, b = {};
    a.edge_gpio_num = pinA;
    a.level_gpio_num = pinB;
    b.edge_gpio_num = pinB;
    b.level_gpio_num = pinA;
    pcnt_channel_handle_t ca = nullptr, cb = nullptr;
    pcnt_new_channel(u, &a, &ca);
    pcnt_new_channel(u, &b, &cb);
    pcnt_channel_set_edge_action(ca, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
    pcnt_channel_set_level_action(ca, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
    pcnt_channel_set_edge_action(cb, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE);
    pcnt_channel_set_level_action(cb, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
    pcntStart(u);
    return u;
}

void setupFlow() {   // falling edges on PUMP_FLOW
    gFlow = pcntUnit();
    if (!gFlow) return;
    pcnt_chan_config_t c = {};
    c.edge_gpio_num = pins::PUMP_FLOW;
    c.level_gpio_num = -1;
    pcnt_channel_handle_t ch = nullptr;
    pcnt_new_channel(gFlow, &c, &ch);
    pcnt_channel_set_edge_action(ch, PCNT_CHANNEL_EDGE_ACTION_HOLD, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
    pcntStart(gFlow);
}

int pcntCount(pcnt_unit_handle_t u) {
    int v = 0;
    if (u) pcnt_unit_get_count(u, &v);
    return v;
}

// native outputs, indexed by Relay; the outlet is on the IO expander (kOnExpander)
constexpr uint8_t kOnExpander = 0xFF;
constexpr uint8_t kRelayPin[] = {pins::HEAT_MASTER, pins::HEAT_SSR1, pins::HEAT_SSR2,
                                 pins::SKIMMER_CMD, kOnExpander,     pins::ATO_ON};
constexpr uint8_t kMotorPin[] = {pins::PUMP_PWM, pins::GYRE_A_PWM, pins::GYRE_B_PWM, pins::ROLLER_PWM};
constexpr uint8_t kTachPin[] = {pins::PUMP_TACH, pins::GYRE_A_TACH, pins::GYRE_B_TACH};
constexpr uint32_t kPwmHz = 20000;
constexpr uint8_t kPwmBits = 10;
constexpr float kDriveMinVolts = 18.0f;   // below this a drive block counts as unpowered

Preferences prefs;

}  // namespace

void Esp32Hal::begin() {
    for (uint8_t p : kRelayPin) {
        if (p == kOnExpander) continue;
        digitalWrite(p, LOW);
        pinMode(p, OUTPUT);
    }
    // The SPEED pins start at 0 %, but the drives don't stop: each chip runs from the speed written into it over
    // I2C (mcf::SPEED_OVERRIDE) until the controller's first tick commands it again. The pin only matters after the
    // chip itself restarts (24 V dip), and motor() keeps it at the same speed from then on.
    for (uint8_t p : kMotorPin) {
        ledcAttach(p, kPwmHz, kPwmBits);
        ledcWrite(p, 0);
    }
    pinMode(pins::EXP_INT, INPUT);
    bus.begin();
    // expander outputs: outlet off, roller direction low (one direction only; swap the motor leads if it winds
    // backwards). Written before the ports are made outputs, so they never drive high.
    expOut_ = 0;
    writeExpanderOutputs();
    readExpander();

    for (int i = 0; i < 3; ++i) {
        pinMode(kTachPin[i], INPUT);
        attachInterruptArg(kTachPin[i], countPulse, (void*)&gTach[i], FALLING);
    }
    gEncoder = setupQuadrature(pins::ENC_A, pins::ENC_B);   // roller encoder: pulled up on the board (R12 / R13)
    pinMode(pins::MENU_A, INPUT_PULLUP);   // the menu encoder module has its own 10 k pull-ups; these hold the pins
    pinMode(pins::MENU_B, INPUT_PULLUP);   // when it is unplugged
    gMenu = setupQuadrature(pins::MENU_A, pins::MENU_B);
    setupFlow();

    const uint8_t owPins[3] = {pins::OW_HEATER1, pins::OW_HEATER2, pins::OW_AMBIENT};
    for (int i = 0; i < 3; ++i) {
        ow_[i].begin(owPins[i]);
        ds_[i].setOneWire(&ow_[i]);
        ds_[i].begin();
        ds_[i].setWaitForConversion(false);   // poll() collects the result a second later
        ds_[i].requestTemperatures();
    }
    lastTemps_ = ::millis();

    for (int i = 0; i < 3; ++i) pollDrive(i, ::millis());   // find the drive chips before the first tick

    if (bus.select(pins::MUX_CH_LCD)) lcd_.begin(bus.wire(), pins::ADDR_OLED);
    lastLcdTry_ = ::millis();
    statusLed(0, 0, 0);
    link_.begin();   // ReefNet: Wi-Fi + hub WebSocket, in its own task
}

void Esp32Hal::poll() {
    const uint32_t now = ::millis();
    // the inputs have their own RC filter; poll every 10 ms, or at once when the expander flags a change
    if (now - lastExpander_ >= 10 || !digitalRead(pins::EXP_INT)) {
        lastExpander_ = now;
        readExpander();
    }
    if (now - lastExpOut_ >= 1000) {   // rewrite the outputs once a second: back on if the chip reset (glitch)
        lastExpOut_ = now;
        writeExpanderOutputs();
    }
    if (now - lastDrive_ >= 100) {   // one drive block every 100 ms
        lastDrive_ = now;
        pollDrive(nextDrive_, now);
        nextDrive_ = (nextDrive_ + 1) % 3;
    }
    if (now - lastTemps_ >= 1000) {   // 12-bit conversion takes 750 ms
        lastTemps_ = now;
        for (int i = 0; i < 3; ++i) {
            const float t = ds_[i].getTempCByIndex(0);
            temps_[i] = (t == DEVICE_DISCONNECTED_C || t == 85.0f) ? NAN : t;   // 85 = power-on value, not a reading
            ds_[i].requestTemperatures();
        }
    }
    if (now - lastRates_ >= 1000) {
        const float secs = (now - lastRates_) / 1000.0f;
        lastRates_ = now;
        const int flow = pcntCount(gFlow);
        flowLpm_ = (flow - lastFlow_) / secs * 60.0f / pins::FLOW_PULSES_PER_LITRE;
        lastFlow_ = flow;
        for (int i = 0; i < 3; ++i) {
            const uint32_t c = gTach[i];
            rpm_[i] = static_cast<uint32_t>((c - lastTach_[i]) / secs * 60.0f / pins::FG_PULSES_PER_REV);
            lastTach_[i] = c;
        }
    }
    // OLED pixels wear with use: dim after 10 min with no knob activity, full brightness again on the next turn or push
    const bool idle = now - lastKnob_ >= 600000u;
    if (lcd_.ok() && idle != lcd_.dimmed() && bus.select(pins::MUX_CH_LCD)) lcd_.dim(idle);   // select only to change
    if (!lcd_.ok() && now - lastLcdTry_ >= 5000) {   // display unplugged at boot: keep trying
        lastLcdTry_ = now;
        if (bus.select(pins::MUX_CH_LCD) && lcd_.begin(bus.wire(), pins::ADDR_OLED) && haveFrame_)
            lcd_.show(frame_);   // plugged in late: the screen the UI last drew
    }
}

// ---------------------------------------------------------------- drive blocks

void Esp32Hal::pollDrive(int i, uint32_t now) {
    Drive& d = drives_[i];
    DriveInfo& info = d.info;

    if (!d.ina.present() && now - d.lastIna >= 5000) {
        d.lastIna = now;
        d.ina.begin();
    }
    float v = NAN, a = NAN;
    info.monitor = d.ina.present() && d.ina.read(v, a);
    info.volts = info.monitor ? v : NAN;
    info.amps = info.monitor ? a : NAN;

    const bool powered = !info.monitor || info.volts >= kDriveMinVolts;
    if (!powered) {
        d.mcf.lost();   // the chip resets without 24 V: find and configure it again when the supply returns
        d.configured = false;
    } else if (!d.mcf.present() && now - d.lastFind >= 5000) {
        d.lastFind = now;
        d.configured = false;
        d.mcf.find();
    }

    info.present = d.mcf.present();
    if (!info.present) {
        info.gateFault = info.ctrlFault = 0;
        info.state = 0;
        return;
    }
    if (!d.mcf.read32(mcf::GATE_DRIVER_FAULT_STATUS, info.gateFault) ||
        !d.mcf.read32(mcf::CONTROLLER_FAULT_STATUS, info.ctrlFault) || !d.mcf.read16(mcf::ALGORITHM_STATE, info.state)) {
        d.mcf.lost();
        info.present = false;
        return;
    }
    // re-check the profile every 5 s: a chip power-up reloads the shadow registers from EEPROM
    if (!d.configured || now - d.lastCheck >= 5000) {
        d.lastCheck = now;
        d.configured = driveConfigure(i);
    }
    // the speed, over I2C (the override is RAM only: rewritten every pass, ~300 ms, so a chip restart picks it up)
    if (d.configured && d.commanded) {
        const uint32_t dig = static_cast<uint32_t>(d.speed * mcf::DIGITAL_SPEED_MAX + 0.5f);
        d.mcf.write32(mcf::ALGO_DEBUG1, mcf::SPEED_OVERRIDE | (dig << mcf::DIGITAL_SPEED_SHIFT));
    }
}

namespace {
// the profile entry for one register, with this drive's FG divider folded into CLOSED_LOOP1
void wanted(int entry, int drive, uint32_t& mask, uint32_t& value) {
    mask = mcf::kProfile[entry].mask;
    value = mcf::kProfile[entry].value;
    const uint8_t div = pins::DRIVE_FG_DIV[drive];
    if (mcf::kProfile[entry].reg == mcf::CLOSED_LOOP1 && div) {
        mask |= mcf::FG_DIV_MASK;
        value |= static_cast<uint32_t>(div) << mcf::FG_DIV_SHIFT;
    }
}
}  // namespace

bool Esp32Hal::driveConfigure(int i) {
    Mcf8316& c = drives_[i].mcf;
    for (int e = 0; e < mcf::kProfileCount; ++e) {
        uint32_t mask, value, v = 0;
        wanted(e, i, mask, value);
        if (!c.read32(mcf::kProfile[e].reg, v)) return false;
        const uint32_t want = (v & ~mask) | value;
        if (want != v && !c.write32(mcf::kProfile[e].reg, want)) return false;
    }
    return true;
}

bool Esp32Hal::profileOk(int i, int& bad) {
    Mcf8316& c = drives_[i].mcf;
    for (int e = 0; e < mcf::kProfileCount; ++e) {
        uint32_t mask, value, v = 0;
        wanted(e, i, mask, value);
        if (!c.read32(mcf::kProfile[e].reg, v) || (v & mask) != value) {
            bad = e;
            return false;
        }
    }
    bad = -1;
    return true;
}

const char* Esp32Hal::faultRestart() {
    switch (esp_reset_reason()) {
        case ESP_RST_TASK_WDT: return "Loop hung: WDT";
        case ESP_RST_INT_WDT:
        case ESP_RST_WDT: return "Watchdog reset";
        case ESP_RST_PANIC: return "Crashed: reset";
        default: return nullptr;   // power-up, brownout (a slow supply ramp), reset button, firmware update
    }
}

DriveInfo Esp32Hal::drive(Motor m) {
    const int i = static_cast<int>(m);
    return i < 3 ? drives_[i].info : DriveInfo{};
}

void Esp32Hal::clearDriveFault(Motor m) {
    const int i = static_cast<int>(m);
    if (i < 3 && drives_[i].mcf.present()) drives_[i].mcf.write32(mcf::ALGO_CTRL1, mcf::CMD_CLEAR_FAULTS);
}

// ---------------------------------------------------------------- the rest

bool Esp32Hal::readExpander() {
    TwoWire& w = bus.wire();
    w.beginTransmission(pins::ADDR_EXPANDER);
    w.write(0x00);   // input port 0, then port 1; reading clears INT
    bool ok = w.endTransmission(false) == 0 && w.requestFrom(pins::ADDR_EXPANDER, static_cast<uint8_t>(2)) == 2;
    if (ok) {
        const uint8_t lo = static_cast<uint8_t>(w.read()), hi = static_cast<uint8_t>(w.read());
        ports_ = static_cast<uint16_t>(lo | (hi << 8));
        lastExpanderOk_ = ::millis();
    }
    bus.result(ok);
    return ok;
}

// TCA9555 output port 1 (P10-P17) then its direction register (0 = output): only P14 / P15 are outputs
bool Esp32Hal::writeExpanderOutputs() {
    TwoWire& w = bus.wire();
    const uint8_t out1 = static_cast<uint8_t>(expOut_ >> 8);
    const uint8_t dir1 = static_cast<uint8_t>(~(pins::EXP_OUTPUTS >> 8));
    w.beginTransmission(pins::ADDR_EXPANDER);
    w.write(0x03);   // output port 1
    w.write(out1);
    bool ok = w.endTransmission() == 0;
    w.beginTransmission(pins::ADDR_EXPANDER);
    w.write(0x07);   // configuration port 1
    w.write(dir1);
    ok = w.endTransmission() == 0 && ok;
    bus.result(ok);
    return ok;
}

void Esp32Hal::relay(Relay r, bool on) {
    const uint8_t pin = kRelayPin[static_cast<int>(r)];
    if (pin != kOnExpander) {
        digitalWrite(pin, on ? HIGH : LOW);
        return;
    }
    const uint16_t bit = 1u << pins::EXP_OUTLET;
    const uint16_t next = on ? (expOut_ | bit) : (expOut_ & ~bit);
    if (next == expOut_) return;   // called every tick: only write a change
    expOut_ = next;
    writeExpanderOutputs();
}

void Esp32Hal::motor(Motor m, float speed) {
    if (speed < 0) speed = 0;
    if (speed > 1) speed = 1;
    const int i = static_cast<int>(m);
    if (i < 3) {
        drives_[i].speed = speed;   // pollDrive() writes it into the chip over I2C
        drives_[i].commanded = true;
    }
    // the SPEED pin mirrors it: the chip's fallback if it restarts and loses the I2C speed
    ledcWrite(kMotorPin[i], static_cast<uint32_t>(speed * ((1u << kPwmBits) - 1) + 0.5f));
}

bool Esp32Hal::sensor(Sensor s) {
    switch (s) {
        case Sensor::AtoMin: return port(pins::EXP_ATO_MIN) == pins::ATO_MIN_WET_LEVEL;
        case Sensor::AtoMax: return port(pins::EXP_ATO_MAX);
        case Sensor::RollerFloat: return port(pins::EXP_FLOAT_ROLLER) == pins::ROLLER_HIGH_LEVEL;
        case Sensor::SkimmerFloat: return port(pins::EXP_FLOAT_SKIMMER) == pins::SKIMMER_HIGH_LEVEL;
        case Sensor::FaultA: return !port(pins::EXP_FLT_A);
        case Sensor::FaultB: return !port(pins::EXP_FLT_B);
        case Sensor::FaultP: return !port(pins::EXP_FLT_P);
        case Sensor::MainsOk: return !port(pins::EXP_MAINS_OK);
        default: return false;
    }
}

bool Esp32Hal::menuPressed() {
    const bool down = !port(pins::EXP_MENU_SW);
    if (down) lastKnob_ = ::millis();
    return down;
}

int Esp32Hal::menuTurn() {   // whole detents since the last call; a part-turned detent waits for the rest
    const int count = pcntCount(gMenu);
    const int steps = (count - menuUsed_) / pins::MENU_COUNTS_PER_DETENT;
    menuUsed_ += steps * pins::MENU_COUNTS_PER_DETENT;
    if (steps) lastKnob_ = ::millis();
    return pins::MENU_REVERSED ? -steps : steps;
}

uint32_t Esp32Hal::rpm(Motor m) { return m == Motor::Roller ? 0 : rpm_[static_cast<int>(m)]; }

int32_t Esp32Hal::rollerCount() { return pcntCount(gEncoder); }

void Esp32Hal::display(const uint8_t* frame) {
    memcpy(frame_, frame, sizeof frame_);
    haveFrame_ = true;
    if (lcd_.ok() && bus.select(pins::MUX_CH_LCD)) lcd_.show(frame_);
}

void Esp32Hal::statusLed(uint8_t r, uint8_t g, uint8_t b) { rgbLedWrite(pins::STATUS_LED, r, g, b); }

// NVS namespace "reef", opened once and left open. One key per setting / saved state value.
static bool prefsOpen() {
    static bool open = false;
    if (!open) {
        open = prefs.begin("reef", false);
        if (open && prefs.isKey("settings")) prefs.remove("settings");   // the old single-block settings format
    }
    return open;
}

bool Esp32Hal::loadValue(const char* key, void* data, size_t n) {
    if (!prefsOpen() || !prefs.isKey(key) || prefs.getBytesLength(key) != n) return false;
    return prefs.getBytes(key, data, n) == n;
}

void Esp32Hal::saveValue(const char* key, const void* data, size_t n) {
    if (prefsOpen()) prefs.putBytes(key, data, n);
}
