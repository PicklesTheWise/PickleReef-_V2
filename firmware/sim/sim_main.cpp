// PickleReef V2 desktop simulator (Windows console).
// Runs the real core firmware (lib/reef_core) against a simple simulated tank:
// heaters warm the water, evaporation drops the sump, the ATO tops it up, the fleece clogs and the roller advances.
//   reefsim          interactive
//   reefsim --test   scripted scenario with checks, exit code 0 = pass
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <conio.h>
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "app.h"
#include "mcf8316_regs.h"

using namespace reef;

namespace {

// the menu knob, as the keyboard and the self-test drive it: one detent clockwise or anticlockwise, or a push
enum class Knob : uint8_t { Cw, Ccw, Push };

constexpr uint32_t kTickMs = 20;   // app tick, virtual time
const char* kSettingsFile = "reefsim-settings.txt";

int idx(Relay r) { return static_cast<int>(r); }
int idx(Motor m) { return static_cast<int>(m); }

class SimHal : public Hal, public reefnet::Link {
public:
    // ---- outputs, as the firmware drives them
    bool relay_[static_cast<int>(Relay::Count)] = {};
    float motor_[static_cast<int>(Motor::Count)] = {};
    uint8_t led_[3] = {};
    char lcd_[2][17] = {"                ", "                "};

    // ---- simulated tank
    uint32_t ms = 0;
    double water = 24.6, air = 22.0;   // deg C
    double level = 3.0;                // sump level, mm above the ATO low float
    bool maxUp_ = false;               // max float at 12 mm, with 1 mm of hysteresis like a real float
    double clog = 0.0;                 // fleece: >= 1 backs water up onto the roller float
    double flow = 0.0, encoder = 0.0;  // roller encoder, x4 counts
    double rpm_[3] = {};               // return pump, gyre A, gyre B

    // ---- things the user can break
    int turn_ = 0;      // knob detents not yet read by the UI (+ = clockwise)
    int push_ = 0;      // app ticks left to hold the knob in
    bool minStuckDry = false, maxStuckTripped = false, skimHigh = false, rollEmpty = false, blocked = false;
    bool rodiEmpty = false;   // ATO reservoir empty: the pump runs but adds nothing
    bool jammed = false;      // roller motor stalled: the encoder doesn't move
    bool noSupply = false;    // drive 24 V fuse blown: drives read faulted, INA226 reads ~0 V
    int clears = 0;           // drive fault clears requested by the firmware
    bool faultClears = false; // a clear fixes the fault (a passing jam); false = it comes straight back
    bool fault_[3] = {};    // return pump, gyre A, gyre B
    bool crc_[3] = {};      // a corrupted I2C packet: the chip drops it, keeps driving, holds nFAULT low
    bool unplug_[3] = {};   // heater 1, heater 2, ambient probe
    double probe2Off = 0;   // probe 2 reads this much high (a drifting probe)
    bool deadHeaters = false, welded = false;   // both elements dead / heater 1's SSR welded on
    bool persist = true;

    uint32_t millis() override { return ms; }
    void relay(Relay r, bool on) override { relay_[idx(r)] = on; }
    void motor(Motor m, float s) override { motor_[idx(m)] = s; }
    bool sensor(Sensor s) override {
        switch (s) {
            case Sensor::AtoMin: return !minStuckDry && level >= 0.0;
            case Sensor::AtoMax: return maxStuckTripped || maxUp_;
            case Sensor::RollerFloat: return clog >= 1.0;
            case Sensor::SkimmerFloat: return skimHigh;
            case Sensor::FaultP: return fault_[0] || crc_[0] || noSupply;   // nFAULT pull-ups run from the chip's own supply
            case Sensor::FaultA: return fault_[1] || crc_[1] || noSupply;
            case Sensor::FaultB: return fault_[2] || crc_[2] || noSupply;
            default: return false;
        }
    }
    int menuTurn() override {
        const int t = turn_;
        turn_ = 0;
        return t;
    }
    bool menuPressed() override { return push_ > 0; }
    float temperature(Probe p) override {
        if (unplug_[static_cast<int>(p)]) return NAN;
        switch (p) {
            case Probe::Heater1: return static_cast<float>(water + 0.03);
            case Probe::Heater2: return static_cast<float>(water - 0.02 + probe2Off);
            default: return static_cast<float>(air);
        }
    }
    float flowLpm() override { return static_cast<float>(flow); }
    uint32_t rpm(Motor m) override { return m == Motor::Roller ? 0 : static_cast<uint32_t>(rpm_[idx(m)] + 0.5); }
    int32_t rollerCount() override { return static_cast<int32_t>(encoder); }
    DriveInfo drive(Motor m) override {
        const int i = idx(m);
        DriveInfo d;
        d.present = !noSupply;   // the chip is unpowered without 24 V
        d.monitor = true;        // the INA226 runs from 3V3
        d.volts = noSupply ? 0.2f : 24.1f;
        const double rated = i == 0 ? 40.0 : 25.0;   // W at full speed
        const double load = rpm_[i] / (i == 0 ? 3000.0 : 2000.0);
        d.amps = static_cast<float>(noSupply ? 0.0 : 0.02 + rated * load * load * load * (blocked && i == 0 ? 0.4 : 1.0) / 24.1);
        if (fault_[i] && !noSupply) {
            d.ctrlFault = mcf::CF_CONTROLLER_FAULT | mcf::CF_MTR_LCK | mcf::CF_ABN_SPEED;
            d.state = mcf::STATE_FAULT;
        } else if (crc_[i] && !noSupply) {
            d.ctrlFault = mcf::CF_CONTROLLER_FAULT | mcf::CF_I2C_CRC;
            d.state = motor_[i] > 0 ? 9 : 0;
        } else {
            d.state = motor_[i] > 0 ? 9 : 0;
        }
        return d;
    }
    void clearDriveFault(Motor m) override {
        ++clears;
        crc_[idx(m)] = false;
        if (faultClears) fault_[idx(m)] = false;
    }
    void lcd(uint8_t row, const char* text) override {
        memcpy(lcd_[row & 1], text, 16);
        lcd_[row & 1][16] = 0;
    }
    void statusLed(uint8_t r, uint8_t g, uint8_t b) override {
        led_[0] = r;
        led_[1] = g;
        led_[2] = b;
    }
    // Key-value store, like NVS: kept in memory, and in interactive mode mirrored to a text file (key hex-bytes).
    std::map<std::string, std::vector<uint8_t>> store_;
    bool storeRead_ = false;
    void readStore() {
        if (storeRead_ || !persist) return;
        storeRead_ = true;
        FILE* f = fopen(kSettingsFile, "r");
        if (!f) return;
        char key[32], hex[80];
        while (fscanf(f, "%31s %79s", key, hex) == 2) {
            std::vector<uint8_t>& v = store_[key];
            for (const char* c = hex; c[0] && c[1]; c += 2) v.push_back(static_cast<uint8_t>(strtoul(std::string(c, 2).c_str(), nullptr, 16)));
        }
        fclose(f);
    }
    bool loadValue(const char* key, void* data, size_t n) override {
        readStore();
        const auto it = store_.find(key);
        if (it == store_.end() || it->second.size() != n) return false;
        memcpy(data, it->second.data(), n);
        return true;
    }
    void saveValue(const char* key, const void* data, size_t n) override {
        readStore();
        const auto* p = static_cast<const uint8_t*>(data);
        store_[key].assign(p, p + n);
        ++saves;
        if (!persist) return;
        if (FILE* f = fopen(kSettingsFile, "w")) {
            for (const auto& kv : store_) {
                fprintf(f, "%s ", kv.first.c_str());
                for (uint8_t b : kv.second) fprintf(f, "%02x", b);
                fprintf(f, "\n");
            }
            fclose(f);
        }
    }
    int saves = 0;   // writes to the store, to check the flash isn't written every tick

    // ReefNet: a pretend hub (this is also the controller's reefnet::Link). Frames the firmware sends are kept (the
    // last 400) and counted; frames to deliver go in inbox_. The wall clock starts unset until a time command arrives.
    bool hubUp = true;
    std::deque<std::string> outbox_, inbox_;
    uint32_t framesSent = 0;
    int64_t unixAtZero_ = -1;   // unix ms at sim time 0, once set
    reefnet::Link* netLink() override { return this; }
    bool connected() override { return hubUp; }
    void send(const char* text) override {
        outbox_.emplace_back(text);
        if (outbox_.size() > 400) outbox_.pop_front();
        ++framesSent;
    }
    bool receive(char* buf, size_t n) override {
        if (inbox_.empty()) return false;
        snprintf(buf, n, "%s", inbox_.front().c_str());
        inbox_.pop_front();
        return true;
    }
    void network(char* ip, size_t n, int& rssi) override {
        snprintf(ip, n, "192.168.4.50");
        rssi = -55;
    }
    bool utcIso(char* out, size_t n) override {
        if (unixAtZero_ < 0) return false;
        const time_t t = static_cast<time_t>((unixAtZero_ + ms) / 1000);
        tm g;
        gmtime_s(&g, &t);
        strftime(out, n, "%Y-%m-%dT%H:%M:%SZ", &g);
        return true;
    }
    void setTime(uint64_t unixMs, int16_t) override { unixAtZero_ = static_cast<int64_t>(unixMs) - ms; }
    // the most recent frame of a type that contains `has`, or "" if none
    std::string lastFrame(const char* type, const char* has = "") const {
        const std::string t = std::string("\"type\":\"") + type + "\"";
        for (auto it = outbox_.rbegin(); it != outbox_.rend(); ++it)
            if (it->find(t) != std::string::npos && it->find(has) != std::string::npos) return *it;
        return "";
    }

    void press(Knob k) {   // one detent, or a 100 ms push
        if (k == Knob::Push) push_ = 5;
        else turn_ += k == Knob::Cw ? 1 : -1;
    }

    // advance the tank by dt seconds
    void physics(double dt) {
        // 150 L of water, 2 x 150 W heaters, 25 W/K loss to the room, pump heat
        double watts = relay_[idx(Relay::HeatMaster)] && !deadHeaters
                           ? (relay_[idx(Relay::Heat1)] || welded ? 150.0 : 0.0) + (relay_[idx(Relay::Heat2)] ? 150.0 : 0.0)
                           : 0.0;
        watts += 30.0 * motor_[idx(Motor::ReturnPump)];
        water += (watts - 25.0 * (water - air)) / (150.0 * 4186.0) * dt;

        level -= 6.0 / 3600.0 * dt;   // evaporation, 6 mm an hour
        if (level >= 12.0) maxUp_ = true;
        else if (level < 11.0) maxUp_ = false;
        // the ATO pump only runs if the board's Q6 interlock (ATO_MAX) lets it
        if (relay_[idx(Relay::AtoPump)] && !sensor(Sensor::AtoMax) && !rodiEmpty) level += 0.4 * dt;

        clog += dt / 1200.0;   // the fleece blinds in about 20 minutes
        const double roll = motor_[idx(Motor::Roller)];
        if (roll > 0 && !jammed) {
            const double counts = roll * dt * 2000.0;
            encoder += counts;
            // 30 mm of clean fleece (about 920 counts) clears a blinded patch, unless the roll has run out
            if (!rollEmpty) clog = std::max(0.0, clog - counts / 900.0);
        }

        const double k = 1.0 - std::exp(-dt / 1.5);   // motors spin up with a 1.5 s lag
        const double maxRpm[3] = {3000.0, 2000.0, 2000.0};
        for (int i = 0; i < 3; ++i) {
            const double target = (fault_[i] || noSupply) ? 0.0 : motor_[i] * maxRpm[i];
            rpm_[i] += (target - rpm_[i]) * k;
        }
        const double flowTarget = blocked ? 0.0 : rpm_[0] / 3000.0 * 25.0;
        flow += (flowTarget - flow) * k;
    }

    void step(App& app) {
        ms += kTickMs;
        app.tick();
        physics(kTickMs / 1000.0);
        if (push_ > 0) --push_;
    }
};

// ---------------------------------------------------------------- console drawing
void at(int row, int col) { printf("\x1b[%d;%dH", row, col); }
const char* onOff(bool on) { return on ? "\x1b[92mON \x1b[0m" : "\x1b[90moff\x1b[0m"; }
void state(bool bad, const char* good, const char* badText) {
    printf(bad ? "\x1b[91m%-8s\x1b[0m" : "\x1b[92m%-8s\x1b[0m", bad ? badText : good);
}

void draw(SimHal& h, App& app, int speed) {
    const uint32_t s = h.ms / 1000;
    at(1, 2);
    printf("\x1b[1mPickleReef V2 simulator\x1b[0m   sim time %2ud %02u:%02u:%02u   speed x%-4d", s / 86400, s / 3600 % 24,
           s / 60 % 60, s % 60, speed);

    // the 1602
    at(3, 4);
    printf("\x1b[38;5;22m+------------------+\x1b[0m");
    for (int r = 0; r < 2; ++r) {
        at(4 + r, 4);
        printf("\x1b[38;5;22m|\x1b[0m\x1b[38;5;16;48;5;113m %s \x1b[0m\x1b[38;5;22m|\x1b[0m", h.lcd_[r]);
    }
    at(6, 4);
    printf("\x1b[38;5;22m+------------------+\x1b[0m");
    at(4, 28);
    printf("Turn knob    arrows (left/up anticlockwise)");
    at(5, 28);
    printf("Push knob    Enter or space");
    at(6, 28);
    printf("Status LED   \x1b[38;2;%d;%d;%dm\xe2\x97\x8f\x1b[0m  ", h.led_[0] ? 255 : 40, h.led_[1] ? 255 : 40,
           h.led_[2] ? 255 : 40);

    int y = 8;
    at(y, 2);
    printf("\x1b[1mOUTPUTS\x1b[0m");
    constexpr int kRight = 50;   // the inputs / keys column (the gyre bars on the left are 43 wide)
    at(y, kRight);
    printf("\x1b[1mINPUTS                     KEYS\x1b[0m");
    const struct {
        const char* name;
        Relay relay;
    } relays[] = {{"Heater master", Relay::HeatMaster}, {"Heater 1 SSR", Relay::Heat1}, {"Heater 2 SSR", Relay::Heat2},
                  {"Skimmer SSR", Relay::Skimmer},      {"GP outlet", Relay::Outlet},   {"ATO pump", Relay::AtoPump}};
    int row = y + 1;
    for (const auto& rl : relays) {
        at(row++, 2);
        printf("%-15s %s", rl.name, onOff(h.relay_[idx(rl.relay)]));
    }
    const char* motors[] = {"Return pump", "Gyre A", "Gyre B"};
    for (int i = 0; i < 3; ++i) {
        const DriveInfo d = h.drive(static_cast<Motor>(i));
        at(row++, 2);
        printf("%-12s %3.0f%% %4.0f rpm %4.1fV %3.0fW", motors[i], h.motor_[i] * 100.0, h.rpm_[i], d.volts,
               d.volts * d.amps);
    }
    at(row++, 2);
    printf("%-12s %3.0f%% enc %-8.0f", "Roller", h.motor_[idx(Motor::Roller)] * 100.0, h.encoder);
    at(row++, 2);
    printf("%-12s %5.2f m left  ", "Fleece", app.ctl.rollLeftM());
    row++;
    at(row++, 2);
    const Settings& st = app.settings;
    printf("\x1b[1mWAVES\x1b[0m  %-10s overlap %3u%%  low %3u%%  ", gyreModeName(static_cast<GyreMode>(st.gyreMode)),
           st.gyreMode == static_cast<uint8_t>(GyreMode::Pulse) ? st.pulseOverlapPct : st.gyreOverlapPct, st.gyreMinPct);
    at(row++, 2);
    char cycle[48];
    snprintf(cycle, sizeof cycle, "ramp %us  hold %us  pause %us", st.gyreRampS, st.gyreHoldS, st.gyrePauseS);
    printf("%-43s", cycle);
    for (int g = 1; g <= 2; ++g) {   // bar graph of each gyre's actual speed
        at(row++, 2);
        const int n = static_cast<int>(h.rpm_[g] / 2000.0 * 30.0 + 0.5);
        printf("Gyre %c %-5s \x1b[96m", g == 1 ? 'A' : 'B', gyrePhaseName(app.ctl.readings().gyrePhase[g - 1]));
        for (int k = 0; k < 30; ++k) printf(k < n ? "\xe2\x96\x88" : "\xc2\xb7");
        printf("\x1b[0m");
    }

    row = y + 1;
    auto in = [&](const char* name, bool bad, const char* good, const char* badText, const char* keys) {
        at(row++, kRight);
        printf("%-15s ", name);
        state(bad, good, badText);
        printf("   %-30s", keys);
    };
    in("ATO low float", !h.sensor(Sensor::AtoMin), "wet", "DRY", h.minStuckDry ? "1 unstick (stuck dry)" : "1 stick dry");
    in("ATO max float", h.sensor(Sensor::AtoMax), "ok", "TRIPPED", h.maxStuckTripped ? "2 unstick" : "2 stick tripped");
    in("Roller float", h.sensor(Sensor::RollerFloat), "ok", "HIGH", h.rollEmpty ? "r clog  R refill roll (EMPTY)" : "r clog  R roll empty");
    in("Roller motor", h.jammed, "free", "JAMMED", "j toggle");
    in("Skimmer float", h.skimHigh, "ok", "HIGH", "4 toggle");
    in("Pump drive", h.fault_[0], "ok", "LOCKED", "p toggle");
    in("Gyre A drive", h.fault_[1], "ok", "LOCKED", "a toggle");
    in("Gyre B drive", h.fault_[2], "ok", "LOCKED", "b toggle");
    in("Drive 24 V", h.noSupply, "ok", "OFF", "v toggle");
    in("ReefNet hub", !h.hubUp, "online", "OFFLINE", "c toggle");
    in("Heaters", h.deadHeaters || h.welded, "ok", h.deadHeaters ? "DEAD" : "WELDED", "h dead  H SSR1 welded");
    const char* probes[] = {"Heater 1 probe", "Heater 2 probe", "Ambient probe"};
    const char* probeKeys[] = {"5 unplug", "6 unplug  o drift +1 C", "7 unplug   [ ] room -/+"};
    for (int i = 0; i < 3; ++i) {
        at(row++, kRight);
        const float t = h.temperature(static_cast<Probe>(i));
        if (std::isnan(t)) printf("%-15s \x1b[91m%-8s\x1b[0m", probes[i], "MISSING");
        else printf("%-15s %5.2f C ", probes[i], t);
        printf("   %-30s", probeKeys[i]);
    }
    at(row++, kRight);
    printf("%-15s %4.1f L/m   %-30s", "Return flow", h.flow, h.blocked ? "n unblock (BLOCKED)" : "n block");
    at(row++, kRight);
    printf("%-15s %+5.1f mm   %-30s", "Sump level", h.level, "e evaporate 5 mm");
    at(row++, kRight);
    printf("%-15s ", "ATO reservoir");
    state(h.rodiEmpty, "full", "EMPTY");
    printf("   %-30s", "w toggle");

    at(row + 1, 2);
    printf("Alarms: \x1b[%sm%-90s\x1b[0m", app.ctl.alarms() ? "91" : "92", app.ctl.alarms() ? "" : "none");
    if (const uint32_t al = app.ctl.alarms()) {
        at(row + 1, 10);
        for (uint32_t bit = 1; bit; bit <<= 1)
            if (al & bit) printf("\x1b[91m%s (%s)  \x1b[0m", alarmText(bit), app.ctl.alarmDetail(bit));
    }
    at(row + 2, 2);
    printf("ReefNet: %-8u frames sent   Home Assistant room heat: %s   ", h.framesSent,
           app.ctl.readings().roomHeatNeeded ? "\x1b[93mREQUESTED\x1b[0m" : "\x1b[90mnot needed\x1b[0m");
    at(row + 3, 2);
    printf("\x1b[90mSpeed + / -   Quit q   (arrows turn the knob, Enter / space pushes it; either drops the speed back to x1)   settings: %s\x1b[0m",
           kSettingsFile);
    fflush(stdout);
}

int interactive() {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    GetConsoleMode(out, &mode);
    SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    SetConsoleOutputCP(CP_UTF8);
    printf("\x1b[?25l\x1b[2J");   // hide the cursor, clear

    SimHal h;
    App app(h);
    app.begin();
    const int speeds[] = {1, 10, 60, 600};
    int si = 0;
    bool run = true;
    for (int frame = 0; run; ++frame) {
        while (_kbhit()) {
            int c = _getch();
            if (c == 0 || c == 224) {
                c = _getch();
                if (c == 72 || c == 75) h.press(Knob::Ccw), si = 0;   // up / left arrow
                if (c == 80 || c == 77) h.press(Knob::Cw), si = 0;    // down / right arrow
                continue;
            }
            switch (c) {
                case 13: case ' ': h.press(Knob::Push); si = 0; break;
                case 'q': case 'Q': case 27: run = false; break;
                case '+': case '=': si = std::min(si + 1, 3); break;
                case '-': case '_': si = std::max(si - 1, 0); break;
                case '1': h.minStuckDry = !h.minStuckDry; break;
                case '2': h.maxStuckTripped = !h.maxStuckTripped; break;
                case '4': h.skimHigh = !h.skimHigh; break;
                case 'j': h.jammed = !h.jammed; break;
                case 'v': h.noSupply = !h.noSupply; break;
                case 'r': h.clog = std::max(h.clog, 1.0); break;
                case 'R': h.rollEmpty = !h.rollEmpty; break;
                case 'p': h.fault_[0] = !h.fault_[0]; break;
                case 'a': h.fault_[1] = !h.fault_[1]; break;
                case 'b': h.fault_[2] = !h.fault_[2]; break;
                case '5': case '6': case '7': h.unplug_[c - '5'] = !h.unplug_[c - '5']; break;
                case '[': h.air -= 1.0; break;
                case ']': h.air += 1.0; break;
                case 'n': h.blocked = !h.blocked; break;
                case 'e': h.level -= 5.0; break;
                case 'w': h.rodiEmpty = !h.rodiEmpty; break;
                case 'h': h.deadHeaters = !h.deadHeaters; break;
                case 'H': h.welded = !h.welded; break;
                case 'o': h.probe2Off = h.probe2Off ? 0.0 : 1.0; break;
                case 'c': h.hubUp = !h.hubUp; break;
            }
        }
        for (int i = 0; i < speeds[si]; ++i) h.step(app);   // 20 ms of virtual time per tick
        if (frame % 5 == 0) draw(h, app, speeds[si]);
        Sleep(kTickMs);
    }
    printf("\x1b[?25h\x1b[0m\x1b[2J\x1b[H");
    return 0;
}

// ---------------------------------------------------------------- scripted test
int failures = 0;
void check(bool ok, const char* what) {
    printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}
void runFor(SimHal& h, App& app, double seconds) {
    for (uint32_t end = h.ms + static_cast<uint32_t>(seconds * 1000); static_cast<int32_t>(h.ms - end) < 0;) h.step(app);
}
void tap(SimHal& h, App& app, Knob b) {
    h.press(b);
    runFor(h, app, 0.3);
}
void lcd(SimHal& h, const char* when) { printf("  %-28s |%s|%s|\n", when, h.lcd_[0], h.lcd_[1]); }

int selfTest() {
    SimHal h;
    h.persist = false;
    App app(h);
    app.begin();
    const Readings& r = app.ctl.readings();

    printf("Warm-up, 1 h\n");
    uint32_t atoStarts = 0;
    bool wasRunning = false;
    for (int i = 0; i < 3600 * 50; ++i) {
        h.step(app);
        if (r.atoRunning && !wasRunning) ++atoStarts;
        wasRunning = r.atoRunning;
    }
    lcd(h, "after 1 h");
    check(h.water > 25.0 && h.water < 25.6, "water heated into the setpoint band (25.3..25.5)");
    check(atoStarts >= 1 && h.level > -1.0, "ATO topped up the evaporation");
    check(r.rollerAdvances >= 2, "roller advanced as the fleece clogged");
    check(app.settings.rollUsedMm >= 60 && app.settings.rollUsedMm < 200, "fleece used is tracked from the encoder");
    check(r.skimmerOn, "skimmer on after its start-up delay");
    check(app.ctl.alarms() == 0, "no alarms");

    printf("PI holds the setpoint, 6 more hours\n");
    {
        double peak = 0, lo = 99, hi = 0;
        int ssrSwitches = 0;
        const int saves0 = h.saves;
        bool was = h.relay_[idx(Relay::Heat1)];
        for (int i = 0; i < 6 * 3600 * 50; ++i) {
            h.step(app);
            peak = std::max(peak, h.water);
            if (i >= 5 * 3600 * 50) lo = std::min(lo, h.water), hi = std::max(hi, h.water);
            if (i < 3600 * 50) ssrSwitches += h.relay_[idx(Relay::Heat1)] != was;
            was = h.relay_[idx(Relay::Heat1)];
            if (i % (3600 * 50) == 3600 * 50 - 1)
                printf("  hour %d: %.2f C, duty %.0f %%, integral %.1f %%, Kp %.1f\n", i / (3600 * 50) + 1, h.water,
                       r.heatDuty, r.heatIntegralPct, app.settings.heaterKp);
        }
        printf("  peak %.2f C; 6th hour %.2f..%.2f C; SSR switches in the 1st hour %d\n", peak, lo, hi, ssrSwitches);
        printf("  store writes in 6 h: %d\n", h.saves - saves0);
        check(h.saves - saves0 < 150, "flash: only changed values are written (integral every 5 min, fleece per advance)");
        check(peak < 25.9, "warm-up overshoot under 0.4 C (integral built during the heat-up)");
        check(lo > 25.35 && hi < 25.65, "settles within 0.15 C of the setpoint");
        check(ssrSwitches <= 2 * 60 + 2, "SSRs switch at most twice per 60 s period");
        check(h.relay_[idx(Relay::HeatMaster)], "master relay stays closed at steady duty");
    }
    lcd(h, "temp page");

    printf("Status pages\n");
    for (int i = 0; i < 9; ++i) {
        lcd(h, "page");
        tap(h, app, Knob::Cw);
    }

    printf("Feed mode from the menu\n");
    tap(h, app, Knob::Push);
    lcd(h, "menu");
    tap(h, app, Knob::Push);
    runFor(h, app, 5);
    lcd(h, "feeding");
    check(app.ctl.feeding() && h.motor_[0] == 0 && !h.relay_[idx(Relay::Skimmer)], "pumps and skimmer stop");
    runFor(h, app, 10 * 60);
    check(!app.ctl.feeding() && h.motor_[0] > 0.7f, "feed mode ends after 10 min, pump back on");
    check(!h.relay_[idx(Relay::Skimmer)], "skimmer waits after feeding");
    runFor(h, app, 125);
    check(h.relay_[idx(Relay::Skimmer)], "skimmer back on after 2 min");

    printf("Gyre modes\n");
    tap(h, app, Knob::Push);
    for (int i = 0; i < 3; ++i) tap(h, app, Knob::Cw);
    lcd(h, "menu");
    tap(h, app, Knob::Push);
    lcd(h, "gyre submenu");
    tap(h, app, Knob::Push);
    tap(h, app, Knob::Cw);
    lcd(h, "editing");
    tap(h, app, Knob::Push);
    check(app.settings.gyreMode == static_cast<uint8_t>(GyreMode::Alternate), "Alternate chosen in the Gyres submenu");
    runFor(h, app, 31);   // menu times out
    {
        // defaults: ramp 10 s, hold 10 s, pause 10 s, overlap 50 %, A and B 50 %, low 20 %: a 40 s cycle,
        // B 15 s behind A. Sample the commanded speeds every 100 ms for two cycles.
        float a[800], b[800];
        for (int t = 0; t < 800; ++t) {
            runFor(h, app, 0.1);
            a[t] = h.motor_[1];
            b[t] = h.motor_[2];
        }
        int riseA = -1, riseB = -1;   // first sample where each starts ramping up from the low level
        for (int t = 1; t < 800; ++t) {
            if (riseA < 0 && a[t - 1] <= 0.2001f && a[t] > 0.2001f) riseA = t;
            if (riseA >= 0 && riseB < 0 && b[t - 1] <= 0.2001f && b[t] > 0.2001f) riseB = t;
        }
        float lo = 1, hi = 0;
        for (float v : a) lo = std::min(lo, v), hi = std::max(hi, v);
        printf("  A starts up at %.1f s, B at %.1f s; A runs %.0f..%.0f %%\n", riseA / 10.0, riseB / 10.0, lo * 100, hi * 100);
        check(riseA >= 0 && riseB - riseA >= 149 && riseB - riseA <= 151, "overlap 50 %: B follows 15 s after A");
        check(riseA >= 0 && riseA + 50 < 800 && std::fabs(a[riseA + 49] - 0.35f) < 0.01f,
              "ramp: halfway up after 5 s (35 %)");
        check(riseA >= 0 && riseA + 400 < 800 && std::fabs(a[riseA + 399] - a[riseA - 1]) < 0.002f, "cycle repeats every 40 s");
        check(std::fabs(lo - 0.2f) < 0.001f && std::fabs(hi - 0.5f) < 0.001f, "between the low 20 % and the gyre's 50 %");
    }
    lcd(h, "wave page");
    app.settings.gyreOverlapPct = 100;
    runFor(h, app, 1);
    check(h.motor_[1] == h.motor_[2], "overlap 100 %: together");
    app.settings.gyreOverlapPct = 50;
    app.settings.gyreMode = static_cast<uint8_t>(GyreMode::Pulse);
    {
        int same = 0, high = 0;
        for (int t = 0; t < 80; ++t) {   // 2 samples a second for a 40 s cycle
            runFor(h, app, 0.5);
            same += h.motor_[1] == h.motor_[2];
            high += h.motor_[1] > 0.499f;
        }
        check(same == 80 && high >= 18 && high <= 22, "pulse (overlap 100 %): both together, at full for the 10 s hold");
    }
    app.settings.pulseOverlapPct = 0;
    {
        int both = 0, aOnly = 0, bOnly = 0;
        for (int t = 0; t < 160; ++t) {   // two 40 s cycles
            runFor(h, app, 0.5);
            const bool a = h.motor_[1] > 0.499f, b = h.motor_[2] > 0.499f;
            both += a && b;
            aOnly += a && !b;
            bOnly += b && !a;
        }
        check(both == 0 && aOnly >= 36 && bOnly >= 36, "pulse overlap 0 %: A pulses, then B");
    }
    app.settings.pulseOverlapPct = 100;
    check(app.settings.gyreOverlapPct == 50, "alternate keeps its own overlap");
    app.settings.gyreMode = static_cast<uint8_t>(GyreMode::Constant);
    runFor(h, app, 1);
    check(h.motor_[1] == 0.5f && h.motor_[2] == 0.5f, "constant: both at their own %");

    printf("Change the setpoint to 26.0 (Heater submenu)\n");
    tap(h, app, Knob::Push);
    tap(h, app, Knob::Cw);
    tap(h, app, Knob::Push);
    lcd(h, "heater submenu");
    tap(h, app, Knob::Push);
    for (int i = 0; i < 5; ++i) tap(h, app, Knob::Cw);
    lcd(h, "editing");
    tap(h, app, Knob::Push);
    check(std::fabs(app.settings.setpoint - 26.0f) < 0.01f, "setpoint saved as 26.0");
    for (int i = 0; i < 5; ++i) tap(h, app, Knob::Cw);
    lcd(h, "menu");
    tap(h, app, Knob::Push);
    tap(h, app, Knob::Cw);
    tap(h, app, Knob::Push);
    check(!app.settings.oneProbeStart, "1-probe start (on by default) switched off in the menu");
    app.settings.oneProbeStart = true;
    runFor(h, app, 31);
    lcd(h, "menu timed out");

    // over the next `seconds`, did each SSR come on (with the master relay closed)?
    struct Seen {
        bool ssr1 = false, ssr2 = false;
    };
    auto watch = [](SimHal& hh, App& aa, double seconds) {
        Seen s;
        for (uint32_t end = hh.ms + static_cast<uint32_t>(seconds * 1000); static_cast<int32_t>(hh.ms - end) < 0;) {
            hh.step(aa);
            const bool m = hh.relay_[idx(Relay::HeatMaster)];
            s.ssr1 |= m && hh.relay_[idx(Relay::Heat1)];
            s.ssr2 |= m && hh.relay_[idx(Relay::Heat2)];
        }
        return s;
    };

    printf("Heaters (PI on the colder probe; setpoint 26.0, band 0.2)\n");
    {
        SimHal h2;   // a fresh power-up with probe 2 dead, 1-probe start off
        h2.persist = false;
        h2.unplug_[1] = true;
        App a2(h2);
        a2.begin();
        a2.settings.oneProbeStart = false;
        const Seen s = watch(h2, a2, 120);
        check(!s.ssr1 && !s.ssr2 && (a2.ctl.alarms() & ALM_PROBE2), "power-up: no heat until both probes have read once");
        h2.unplug_[1] = false;
        const Seen t = watch(h2, a2, 61);
        check(t.ssr1 && t.ssr2, "both probes read: both heaters heat together");
    }
    {
        SimHal h3;   // the same with 1-probe start on
        h3.persist = false;
        h3.unplug_[1] = true;
        App a3(h3);
        a3.begin();
        const Seen s = watch(h3, a3, 120);
        check(s.ssr1 && s.ssr2 && (a3.ctl.alarms() & ALM_PROBE2), "1-probe start: both heaters heat on probe 1 after 45 s");
    }
    auto heating = [&] { return h.relay_[idx(Relay::HeatMaster)] && h.relay_[idx(Relay::Heat1)] && h.relay_[idx(Relay::Heat2)]; };
    auto stopped = [&] {
        return (app.ctl.alarms() & ALM_HEAT_STOP) && !h.relay_[idx(Relay::HeatMaster)] && !h.relay_[idx(Relay::Heat1)] &&
               !h.relay_[idx(Relay::Heat2)];
    };
    h.water = 23.0;   // 3 C cold: the PI saturates at 100 %, so the SSRs stay on through each period
    runFor(h, app, 61);
    check(heating() && r.heatDuty > 99.9f, "3 C below: 100 % duty, both heaters on");
    lcd(h, "heat page");
    h.unplug_[0] = true;
    runFor(h, app, 30);
    check(!(app.ctl.alarms() & ALM_PROBE1) && heating(), "probe 1 silent 30 s: not offline yet, still heating");
    runFor(h, app, 20);
    lcd(h, "probe 1 offline");
    check((app.ctl.alarms() & ALM_PROBE1) && heating() && std::fabs(r.tControl - (h.water - 0.02)) < 0.01,
          "probe 1 offline after 45 s: alarm, both heaters carry on with probe 2");
    h.unplug_[0] = false;
    h.probe2Off = 4.0;   // probe 2 drifts 4 C high: it reads over the setpoint, probe 1 well under
    runFor(h, app, 61);
    check((app.ctl.alarms() & ALM_PROBE_DIFF) && heating() && std::fabs(r.tControl - (h.water + 0.03)) < 0.01,
          "probes 4 C apart: alarm, the PI follows the colder probe");
    h.probe2Off = 0;
    runFor(h, app, 1);
    check(!(app.ctl.alarms() & (ALM_PROBE1 | ALM_PROBE_DIFF)), "probe alarms clear themselves");

    h.water = 27.6;
    runFor(h, app, 1);
    lcd(h, "over the ceiling");
    check(stopped() && !strcmp(app.ctl.alarmDetail(ALM_HEAT_STOP), "Over 27.5C"), "over 27.5 C: instant heat stop");
    h.water = 23.0;
    runFor(h, app, 10);
    lcd(h, "cause gone");
    check(stopped() && r.heatRetryS > 280 && r.heatRetryS <= 291, "stays stopped, auto-reset counts down from 5 min");
    runFor(h, app, 5 * 60 + 61);
    check(heating() && !(app.ctl.alarms() & ALM_HEAT_STOP), "auto-reset after 5 min all-clear: heating again");

    h.air = h.water = 27.2;   // a hot room holds the tank over setpoint + band/2 + 1 C
    runFor(h, app, 14 * 60);
    check(!(app.ctl.alarms() & ALM_HEAT_STOP) && r.heatDuty == 0 && !h.relay_[idx(Relay::Heat1)],
          "over 27.1 C for 14 min: duty 0, no stop yet");
    runFor(h, app, 2 * 60);
    check(stopped() && !strcmp(app.ctl.alarmDetail(ALM_HEAT_STOP), "Runaway >27.1C"), "runaway: stop after the 15 min soak");
    h.air = 22.0;
    h.water = 23.0;
    runFor(h, app, 6 * 60);
    check(stopped() && r.heatRetryS > 0, "second stop: the reset backs off to 10 min");
    runFor(h, app, 5 * 60);
    runFor(h, app, 61);
    check(heating(), "auto-reset after 10 min");

    h.unplug_[0] = h.unplug_[1] = true;
    runFor(h, app, 50);
    check(stopped() && !strcmp(app.ctl.alarmDetail(ALM_HEAT_STOP), "Both probes off"), "both probes offline: heat stop");
    app.ctl.clearAlarms();
    runFor(h, app, 1);
    check(stopped(), "Clear alarms can't reset it while the cause is there");
    h.unplug_[0] = h.unplug_[1] = false;
    runFor(h, app, 2);
    app.ctl.clearAlarms();
    runFor(h, app, 61);
    check(heating(), "probes back: Clear alarms resets it at once");

    h.water = 26.0;
    h.welded = true;   // SSR 1 stuck on: only the master relay can cut it
    {
        double peak = 0;
        uint32_t found = 0;
        for (uint32_t t = 0; t < 6 * 3600 * 50 && !found; ++t) {
            h.step(app);
            peak = std::max(peak, h.water);
            if (app.ctl.alarms() & ALM_SSR_STUCK) found = t / 50;
        }
        printf("  welded SSR 1: alarm after %u min (peak %.2f C), detail \"%s\"\n", static_cast<unsigned>(found / 60), peak,
               app.ctl.alarmDetail(ALM_SSR_STUCK));
        lcd(h, "ssr stuck");
        check(found > 0 && r.relayMode && !(app.ctl.alarms() & ALM_HEAT_STOP), "welded SSR: SSR stuck alarm, relay mode");
        double lo = 99, hi = 0;
        int clicks = 0;
        bool was = h.relay_[idx(Relay::HeatMaster)];
        for (int t = 0; t < 2 * 3600 * 50; ++t) {
            h.step(app);
            if (t >= 3600 * 50) lo = std::min(lo, h.water), hi = std::max(hi, h.water);
            clicks += h.relay_[idx(Relay::HeatMaster)] != was;
            was = h.relay_[idx(Relay::HeatMaster)];
        }
        tap(h, app, Knob::Cw);
        lcd(h, "heat page");
        printf("  relay mode, 2nd hour %.2f..%.2f C, master relay switched %d times in 2 h\n", lo, hi, clicks);
        check(lo > 25.8 && hi < 26.2 && !(app.ctl.alarms() & ALM_HEAT_STOP), "relay mode holds the band, heat never stops");
    }
    h.welded = false;
    app.ctl.clearAlarms();
    runFor(h, app, 2);
    check(!r.relayMode, "Clear alarms ends relay mode");

    app.settings.stallMin = 30;   // 4 h by default, shortened for the test
    h.water = 26.5;   // duty 0 first, so the stall timer starts fresh
    runFor(h, app, 61);
    check(!(app.ctl.alarms() & ALM_LOW_TEMP), "warm again: low temp alarm cleared");
    h.deadHeaters = true;
    h.water = 23.0;
    runFor(h, app, 9 * 60);
    check(!(app.ctl.alarms() & ALM_LOW_TEMP), "3 C under for 9 min: no low temp alarm yet");
    runFor(h, app, 2 * 60);
    check(app.ctl.alarms() & ALM_LOW_TEMP, "3 C under for 10 min: low temp alarm");
    lcd(h, "low temp");
    runFor(h, app, 18 * 60);
    check(!(app.ctl.alarms() & ALM_HEAT_STALL), "dead elements, 29 min at 100 %: no alarm yet");
    runFor(h, app, 3 * 60);
    lcd(h, "no heat rise");
    check((app.ctl.alarms() & ALM_HEAT_STALL) && heating(), "30 min flat out with no rise: alarm, heaters still on");
    h.deadHeaters = false;
    app.settings.stallMin = 240;
    h.water = 26.0;
    app.ctl.clearAlarms();
    runFor(h, app, 2);
    check(!(app.ctl.alarms() & (ALM_HEAT_STALL | ALM_HEAT_STOP)), "heater alarms cleared");

    tap(h, app, Knob::Push);
    tap(h, app, Knob::Cw);
    tap(h, app, Knob::Push);
    for (int i = 0; i < 6; ++i) tap(h, app, Knob::Cw);
    tap(h, app, Knob::Push);
    check(app.settings.heatIntegral == 0 && app.ctl.readings().heatIntegralPct > -1e9f, "Reset integral from the menu");
    runFor(h, app, 31);

    printf("ATO max run from the menu\n");
    tap(h, app, Knob::Push);
    for (int i = 0; i < 4; ++i) tap(h, app, Knob::Cw);
    tap(h, app, Knob::Push);
    for (int i = 0; i < 6; ++i) tap(h, app, Knob::Cw);   // 120 s in 30 s steps
    lcd(h, "editing");
    tap(h, app, Knob::Push);
    check(app.settings.atoMaxRunS == 300, "ATO max run set to 300 s");
    tap(h, app, Knob::Push);
    for (int i = 0; i < 40; ++i) tap(h, app, Knob::Ccw);
    tap(h, app, Knob::Push);
    check(app.settings.atoMaxRunS == 10, "it stops at 10 s");
    tap(h, app, Knob::Push);
    for (int i = 0; i < 12; ++i) tap(h, app, Knob::Cw);   // 10 -> 60 in 5 s steps, then 90, 120
    tap(h, app, Knob::Push);
    check(app.settings.atoMaxRunS == 120, "and back to 120 s");
    runFor(h, app, 31);

    printf("ATO fill band\n");
    {
        h.level = -0.3;   // just below the low float
        runFor(h, app, 6);
        const bool started = h.relay_[idx(Relay::AtoPump)];
        runFor(h, app, 5);
        const bool pastMin = h.relay_[idx(Relay::AtoPump)] && h.sensor(Sensor::AtoMin);
        runFor(h, app, 40);
        const bool stoppedAtMax = !h.relay_[idx(Relay::AtoPump)] && h.level >= 11.9 && h.level < 12.5;
        printf("  started %d, still running above the low float %d, stopped at %.1f mm\n", started, pastMin, h.level);
        check(started && pastMin && stoppedAtMax, "low float starts it, it runs past the low float and stops at max");
        uint32_t starts = 0;
        bool was = false;
        for (int i = 0; i < 60 * 60 * 50; ++i) {   // an hour: evaporation takes it from 12 mm down to 6 mm
            h.step(app);
            starts += h.relay_[idx(Relay::AtoPump)] && !was;
            was = h.relay_[idx(Relay::AtoPump)];
        }
        check(starts == 0 && app.ctl.alarms() == 0, "no top-up until the low float goes dry again");
        h.level = 3.0;
    }

    printf("Faults\n");
    h.rodiEmpty = true;
    h.level = -1.0;
    runFor(h, app, 130);
    check((app.ctl.alarms() & ALM_ATO_TIMEOUT) && !h.relay_[idx(Relay::AtoPump)], "empty reservoir: ATO timeout, pump locked out");
    lcd(h, "alarm shown");
    h.rodiEmpty = false;
    app.ctl.clearAlarms();
    h.minStuckDry = true;
    runFor(h, app, 60);
    const bool conflict = (app.ctl.alarms() & ALM_ATO_FLOATS) && app.ctl.atoLocked() && h.level >= 11.9;
    runFor(h, app, 15 * 60);   // the level drops back below the max float: the ATO must stay off
    check(conflict && app.ctl.atoLocked() && !h.relay_[idx(Relay::AtoPump)] && h.level < 11.0,
          "stuck low float: fills to max, then float conflict locks the ATO out");
    lcd(h, "alarm shown");
    h.minStuckDry = false;
    app.ctl.clearAlarms();
    h.maxStuckTripped = true;   // max float unplugged: reads tripped
    h.level = -0.5;
    runFor(h, app, 10);
    check((app.ctl.alarms() & ALM_ATO_FLOATS) && h.level < 0.0, "max float unplugged: float conflict, no top-up");
    h.maxStuckTripped = false;
    h.level = 5.0;
    app.ctl.clearAlarms();
    h.blocked = true;
    runFor(h, app, 20);
    check(app.ctl.alarms() & ALM_NO_FLOW, "blocked return: no-flow alarm");
    h.blocked = false;
    h.rollEmpty = true;
    h.clog = 1.0;
    runFor(h, app, 60);
    check(app.ctl.alarms() & ALM_ROLLER, "roll used up: roller alarm after 5 tries");
    h.rollEmpty = false;
    h.jammed = true;
    app.ctl.clearAlarms();
    runFor(h, app, 10);
    check((app.ctl.alarms() & ALM_ROLLER) && !strcmp(app.ctl.alarmDetail(ALM_ROLLER), "Jammed/no encodr") &&
              h.motor_[idx(Motor::Roller)] == 0,
          "roller jam: encoder still, motor stopped, alarm");
    h.jammed = false;
    app.ctl.clearAlarms();
    runFor(h, app, 10);
    check(!(app.ctl.alarms() & ALM_ROLLER) && h.clog < 1.0, "roller recovers after clearing");

    printf("Drives\n");
    h.fault_[0] = true;
    runFor(h, app, 2);
    lcd(h, "pump drive locked");
    check((app.ctl.alarms() & ALM_FAULT_P) && !strcmp(app.ctl.alarmDetail(ALM_FAULT_P), "Locked (speed)"),
          "pump drive fault shows the chip's reason");
    {   // the fault stays: the chip's own retries come first, then the firmware clears it, backing off
        const int c0 = h.clears;
        runFor(h, app, 57);
        const bool waited = h.clears == c0;
        runFor(h, app, 2);
        check(waited && h.clears == c0 + 1, "still faulted after 1 min: the firmware clears the drive");
        runFor(h, app, 115);
        const bool backedOff = h.clears == c0 + 1;
        runFor(h, app, 5);
        check(backedOff && h.clears == c0 + 2, "second clear 2 min later");
        h.faultClears = true;   // the jam has passed: the next clear (5 min later) sticks
        runFor(h, app, 300);
        lcd(h, "pump recovered");
        check(h.clears == c0 + 3 && !h.fault_[0] && h.motor_[0] > 0.7f && (app.ctl.alarms() & ALM_FAULT_P) &&
                  !strcmp(app.ctl.alarmDetail(ALM_FAULT_P), "Auto-cleared x3"),
              "third clear sticks: pump running, alarm kept (latched) so you see it happened");
        h.faultClears = false;
        app.ctl.clearAlarms();
        runFor(h, app, 2);
        check(!(app.ctl.alarms() & ALM_FAULT_P), "Clear alarms clears the drive alarm");
    }
    h.fault_[0] = false;
    h.crc_[1] = true;   // noise corrupts one I2C packet to Gyre A
    runFor(h, app, 2);
    check(!h.crc_[1] && !(app.ctl.alarms() & ALM_FAULT_A) && h.motor_[1] > 0.0f,
          "I2C CRC error: cleared at once, no drive alarm, gyre keeps running");
    h.noSupply = true;
    runFor(h, app, 2);
    lcd(h, "drive fuse blown");
    check((app.ctl.alarms() & ALM_NO_24V) && !(app.ctl.alarms() & (ALM_FAULT_A | ALM_FAULT_B | ALM_FAULT_P)) &&
              !strcmp(app.ctl.alarmDetail(ALM_NO_24V), "No 24V: P A B"),
          "no 24 V: one supply alarm instead of three drive faults");
    h.noSupply = false;
    app.ctl.clearAlarms();
    check(h.clears > 0, "clear alarms also clears the drive chips");
    runFor(h, app, 10);
    app.settings.pumpMinWatts = 30;   // the simulated pump draws about 20 W at 80 %
    runFor(h, app, 15);
    lcd(h, "dry run");
    check((app.ctl.alarms() & ALM_PUMP_DRY) && h.motor_[0] == 0 && !(app.ctl.alarms() & ALM_NO_FLOW),
          "pump power below the dry-run threshold: alarm, pump stopped (no no-flow alarm)");
    runFor(h, app, 9 * 60);
    lcd(h, "resting");
    check(h.motor_[0] == 0, "rests 10 min");
    runFor(h, app, 65);
    check(h.motor_[0] > 0.7f, "retries after 10 min");
    runFor(h, app, 45);
    check(h.motor_[0] == 0 && (app.ctl.alarms() & ALM_PUMP_DRY), "still dry: stops again within 40 s");
    app.settings.pumpMinWatts = 0;   // the sump has refilled
    runFor(h, app, 11 * 60);
    lcd(h, "retried");
    check(h.motor_[0] > 0.7f && (app.ctl.alarms() & ALM_PUMP_DRY) &&
              !strcmp(app.ctl.alarmDetail(ALM_PUMP_DRY), "Was dry: retried"),
          "water back: the next retry keeps running, alarm kept so you see it happened");
    app.ctl.clearAlarms();
    runFor(h, app, 2);
    check(h.motor_[0] > 0.7f && !(app.ctl.alarms() & ALM_PUMP_DRY), "Clear alarms clears it");

    printf("Skimmer overflow float\n");
    h.skimHigh = true;
    runFor(h, app, 1.5);
    check(!h.relay_[idx(Relay::Skimmer)] && (app.ctl.alarms() & ALM_SKIM_HIGH), "float high: skimmer cut within 1.5 s");
    lcd(h, "skimmer cut");
    h.skimHigh = false;
    runFor(h, app, 60);
    check(!h.relay_[idx(Relay::Skimmer)], "still off 1 min after the level drops");
    runFor(h, app, 70);
    check(h.relay_[idx(Relay::Skimmer)] && (app.ctl.alarms() & ALM_SKIM_HIGH), "back on after the restart delay, alarm kept");

    printf("Skimmer float switched off (J22 free)\n");
    app.ctl.clearAlarms();
    tap(h, app, Knob::Push);
    for (int i = 0; i < 6; ++i) tap(h, app, Knob::Cw);
    lcd(h, "menu");
    tap(h, app, Knob::Push);
    tap(h, app, Knob::Cw);
    lcd(h, "editing");
    tap(h, app, Knob::Push);
    h.skimHigh = true;
    runFor(h, app, 5);
    check(!app.settings.skimmerFloat && h.relay_[idx(Relay::Skimmer)] && !(app.ctl.alarms() & ALM_SKIM_HIGH),
          "float off in the menu: an open J22 no longer cuts the skimmer");
    h.skimHigh = false;
    app.settings.skimmerFloat = true;
    runFor(h, app, 31);

    printf("Roll length\n");
    app.settings.rollUsedMm = 29500;
    runFor(h, app, 1);
    check(app.ctl.alarms() & ALM_ROLL_LOW, "under 1 m left: roll low alarm");
    tap(h, app, Knob::Push);
    for (int i = 0; i < 7; ++i) tap(h, app, Knob::Cw);
    lcd(h, "menu");
    tap(h, app, Knob::Push);
    lcd(h, "after New roll");
    check(app.settings.rollUsedMm == 0, "New roll from the menu resets it");

    printf("ReefNet (reefnet.v2)\n");
    {
        auto count = [&](const char* type) {
            int n = 0;
            const std::string t = std::string("\"type\":\"") + type + "\"";
            for (const auto& f : h.outbox_) n += f.find(t) != std::string::npos;
            return n;
        };
        // a command frame from the hub: payload is {"name": ..., "id": ..., "args": ...}
        auto command = [&](const char* payload) {
            h.inbox_.push_back(std::string(R"({"protocol":"reefnet.v2","module_id":"PickleReef.Controller","type":"command","payload":)") +
                               payload + "}");
        };
        auto ack = [&](const char* id) { return h.lastFrame("ack", (std::string("\"id\":\"") + id + "\"").c_str()); };
        const size_t helloBytes = app.net.helloSize();
        printf("  hello frame: %u bytes\n", static_cast<unsigned>(helloBytes));
        check(helloBytes > 0, "the hello frame fits the buffer");
        check(h.framesSent > 1000 && !h.lastFrame("status", "\"module_id\":\"PickleReef.Controller\"").empty() &&
                  !h.lastFrame("status", "\"protocol\":\"reefnet.v2\"").empty(),
              "v2 status frames flowing since power-up");
        check(h.lastFrame("status", "\"sent_at\"").empty(), "no sent_at until the hub sets the clock");
        command(R"({"name":"time","args":{"unix_ms":1765000000000,"utc_offset_min":0}})");
        runFor(h, app, 1.1);
        check(!h.lastFrame("status", "\"sent_at\":\"2025-12-06T05:46:4").empty(), "time sets the clock: sent_at in UTC");
        h.outbox_.clear();
        runFor(h, app, 10);
        check(count("status") >= 9 && count("status") <= 11 && count("config") == 0, "status once a second, no config spam");
        const std::string st = h.lastFrame("status");
        check(st.find("\"heater\":{\"values\":{\"probe1\":") != std::string::npos && st.find("\"state\":") != std::string::npos &&
                  st.find("\"alarms\":[") != std::string::npos && st.find("\"label\"") == std::string::npos,
              "status: values keyed by sensor key, a state word, the alarm list, no labels");

        h.outbox_.clear();
        command(R"({"name":"config","id":"1"})");
        command(R"({"name":"hello"})");
        command(R"({"name":"status","id":2})");
        runFor(h, app, 0.1);
        check(count("config") == 1 && count("hello") == 1 && count("status") == 1 && !ack("1").empty() &&
                  ack("1").find("\"ok\":true") != std::string::npos && !ack("2").empty(),
              "answers config, hello and status; acks only commands with an id");

        const Settings saved = app.settings;
        h.outbox_.clear();
        command(R"({"name":"set","id":"s1","args":{"return_pump.speed":73,"heater.setpoint":25.84}})");
        runFor(h, app, 0.1);
        check(ack("s1").find("\"ok\":true") != std::string::npos && app.settings.pumpPct == 75 &&
                  std::fabs(app.settings.setpoint - 25.8f) < 0.001f && !h.lastFrame("config", "\"return_pump.speed\":75").empty(),
              "set: rounds to the step (73 -> 75 %, 25.84 -> 25.8 C), saves and sends config");
        h.outbox_.clear();
        command(R"({"name":"set","id":"s2","args":{"return_pump.speed":50,"heater.setpoint":35}})");
        command(R"({"name":"set","id":"s3","args":{"heater.nonsense":1}})");
        command(R"({"name":"set","id":"s4","args":{"heater.autotune":1}})");
        command(R"({"name":"set","id":"s5","args":{"heater.setpoint":27.4}})");   // ceiling 27.5 is too close
        runFor(h, app, 0.1);
        check(ack("s2").find("above the maximum") != std::string::npos && ack("s3").find("unknown setting") != std::string::npos &&
                  ack("s4").find("true or false") != std::string::npos && ack("s5").find("over_temp") != std::string::npos &&
                  app.settings.pumpPct == 75 && std::fabs(app.settings.setpoint - 25.8f) < 0.001f && count("config") == 0,
              "set: all or nothing; range, unknown key, type and the ceiling rule refused, nothing changed");
        printf("  refused: %s\n", ack("s5").c_str());
        command(R"({"name":"set","id":"s6","args":{"gyres.mode":"pulse","outlet.on":true}})");
        runFor(h, app, 0.1);
        check(app.settings.gyreMode == static_cast<uint8_t>(GyreMode::Pulse) && app.settings.outletOn &&
                  !h.lastFrame("config", "\"gyres.mode\":\"pulse\"").empty(),
              "set: an enum by name and a switch");
        app.settings.gyreMode = saved.gyreMode;
        app.settings.outletOn = saved.outletOn;
        app.settings.pumpPct = saved.pumpPct;
        app.settings.setpoint = saved.setpoint;
        command(R"({"name":"feed_start","id":"f1"})");
        runFor(h, app, 0.1);
        check(app.ctl.feeding() && ack("f1").find("\"ok\":true") != std::string::npos, "module command: feed_start");
        command(R"({"name":"feed_stop"})");
        command(R"({"name":"launch_rockets","id":"x1"})");
        command(R"({"name":"feed_start","id":"x2","args":{"minutes":5}})");
        h.inbox_.push_back("this is not json {{{");
        h.inbox_.push_back(R"({"protocol":"reefnet.v2","module_id":"PickleDose.Doser","type":"command","payload":{"name":"feed_start","id":"x3"}})");
        runFor(h, app, 0.1);
        check(!app.ctl.feeding() && ack("x1").find("unknown command") != std::string::npos &&
                  ack("x2").find("unknown argument") != std::string::npos && ack("x3").empty(),
              "feed_stop; unknown command and argument refused; junk and other modules' frames ignored");

        h.outbox_.clear();
        app.settings.pumpPct = 70;   // changed on the controller itself (front panel)
        runFor(h, app, 0.2);
        check(!h.lastFrame("config", "\"return_pump.speed\":70").empty(), "a front-panel change sends a fresh config");
        app.settings.pumpPct = saved.pumpPct;
        h.unplug_[0] = true;
        runFor(h, app, 50);
        check(h.lastFrame("alarm", "\"code\":\"probe1_offline\"").find("\"active\":true") != std::string::npos &&
                  h.lastFrame("status").find("\"alarms\":[\"probe1_offline\"]") != std::string::npos,
              "alarm frame when an alarm comes on, and it's in the status alarm list");
        printf("  %s\n", h.lastFrame("alarm").c_str());
        h.unplug_[0] = false;
        runFor(h, app, 2);
        check(h.lastFrame("alarm", "\"code\":\"probe1_offline\"").find("\"active\":false") != std::string::npos,
              "and when it clears");
        command(R"({"name":"hello","id":"h1"})");
        runFor(h, app, 0.1);
        if (FILE* f = fopen("reefnet-sample.jsonl", "w")) {   // one of each, for checking with a JSON parser
            for (const char* t : {"hello", "config", "status", "alarm", "ack"}) fprintf(f, "%s\n", h.lastFrame(t).c_str());
            fclose(f);
        }

        h.water = 26.0;
        runFor(h, app, 15 * 60);   // settle at the setpoint first
        h.air = 10.0;   // a cold night: the heaters can't keep up
        uint32_t onAfter = 0;
        for (uint32_t t = 0; t < 60 * 60 * 50 && !r.roomHeatNeeded; ++t) {
            h.step(app);
            onAfter = t / 50;
        }
        runFor(h, app, 1.1);   // the next status frame
        printf("  room 10 C: room heat requested after %u min, water %.2f C, duty %.0f %%\n", static_cast<unsigned>(onAfter / 60),
               h.water, r.heatDuty);
        check(r.roomHeatNeeded && onAfter <= 45 * 60 && h.water > 25.3 &&
                  !h.lastFrame("status", "\"room_heat_needed\":true").empty(),
              "heaters flat out: heater.room_heat_needed true in the status (a binary_sensor in HA)");
        h.air = 22.0;   // Home Assistant turns the room heating on
        runFor(h, app, 20 * 60);
        check(r.roomHeatNeeded, "still requested 20 min later (30 min under 60 % duty to release)");
        uint32_t offAfter = 20 * 60;
        for (uint32_t t = 0; t < 3 * 3600 * 50 && r.roomHeatNeeded; ++t) {
            h.step(app);
            offAfter = 20 * 60 + t / 50;
        }
        printf("  room back to 22 C: released after %u min\n", static_cast<unsigned>(offAfter / 60));
        check(!r.roomHeatNeeded, "released once the duty has stayed under 60 % for 30 min");

        h.water = 24.0;   // a warm-up (e.g. after a water change): flat out, but rising, so no request
        runFor(h, app, 40 * 60);
        printf("  warm-up from 24.0 C: water %.2f C after 40 min\n", h.water);
        check(!r.roomHeatNeeded, "a normal warm-up doesn't ask for room heat");
        h.water = 26.0;
        h.hubUp = false;
        const uint32_t before = h.framesSent;
        runFor(h, app, 5);
        check(h.framesSent == before, "hub down: nothing sent, the controller carries on");
        h.outbox_.clear();
        h.hubUp = true;
        runFor(h, app, 0.1);
        check(count("hello") == 1 && count("config") == 1 && count("status") == 1, "hub back: hello, config, status");
    }

    printf("Restart keeps settings and latches\n");
    {
        SimHal h4;
        h4.persist = false;   // in-memory store only, like NVS across a reboot
        {
            App a4(h4);
            a4.begin();
            a4.settings.setpoint = 26.3f;
            h4.saveSettings(a4.settings);
            h4.rodiEmpty = true;
            h4.level = -1.0;
            runFor(h4, a4, 130);
            h4.water = 27.6;
            runFor(h4, a4, 1);
            check((a4.ctl.alarms() & ALM_ATO_TIMEOUT) && a4.ctl.readings().heatStopped, "before: ATO locked out, heat stopped");
        }
        h4.store_["pumpPct"] = {1, 2};       // wrong size (a changed type): ignored, default used
        h4.store_["oldSetting"] = {1, 2, 3}; // a key this firmware doesn't know: ignored
        h4.water = 25.0;                     // the cause has gone while it was off
        const float pumpBefore = h4.motor_[0], gyreBefore = h4.motor_[1];
        App a5(h4);                          // power back on
        a5.begin();
        check(pumpBefore > 0.5f && h4.motor_[0] == pumpBefore && h4.motor_[1] == gyreBefore,
              "a restart doesn't stop the return pump or gyres (they keep their speed until the first tick)");
        runFor(h4, a5, 2);
        lcd(h4, "after restart");
        check(std::fabs(a5.settings.setpoint - 26.3f) < 0.001f && a5.settings.pumpPct == 80, "settings kept; a bad key falls back to its default");
        check((a5.ctl.alarms() & ALM_ATO_TIMEOUT) && a5.ctl.atoLocked() && !strcmp(a5.ctl.alarmDetail(ALM_ATO_TIMEOUT), "Before restart"),
              "ATO lockout survives the restart");
        check(a5.ctl.readings().heatStopped && !h4.relay_[idx(Relay::HeatMaster)] && a5.ctl.readings().heatRetryS > 290,
              "heat stop survives the restart and waits the full 5 min again");
        a5.ctl.clearAlarms();
        runFor(h4, a5, 1);
        App a6(h4);
        a6.begin();
        runFor(h4, a6, 1);
        check(!(a6.ctl.alarms() & ALM_ATO_TIMEOUT) && !a6.ctl.readings().heatStopped, "cleared alarms stay cleared after a restart");
    }

    app.ctl.clearAlarms();
    runFor(h, app, 5);
    check(app.ctl.alarms() == 0, "alarms clear");

    printf("%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "--test") == 0) return selfTest();
    return interactive();
}
