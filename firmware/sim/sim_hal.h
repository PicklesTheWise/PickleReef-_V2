// The simulated tank and board (SimHal), shared by the window (gui.cpp), the console view and the self-test
// (sim_main.cpp). Header-only: each file gets its own copy of the helpers.
#pragma once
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
    uint8_t frame_[kFrameBytes] = {};   // the OLED: the UI's last frame (layout in screen.h)
    bool px(int x, int y) const { return (frame_[(y / 8) * kScreenW + x] >> (y % 8)) & 1; }

    // ---- simulated tank
    uint32_t ms = 0;
    double water = 24.6, air = 22.0;   // deg C
    double level = 3.0;                // sump level, mm above the ATO low float
    bool maxUp_ = false;               // max float at 12 mm, with 1 mm of hysteresis like a real float
    double clog = 0.0;                 // fleece: >= 1 backs water up onto the roller float
    double flow = 0.0, encoder = 0.0;  // roller encoder, x4 counts, on the supply roll's shaft
    // the supply roll (the real one: the controller only estimates it). A new one is 30 m, 100 mm across on a 25 mm core.
    static constexpr double kRollMm = 30000.0, kCoreMm = 25.0, kFullMm = 100.0;
    double fleeceMm = kRollMm;         // left on the supply roll (set from the controller's count at the first step)
    double fedMm = 0.0;                // fleece actually pulled through, all time
    bool fleeceSynced = false;
    double rollDiameter() const {
        const double f = std::max(0.0, fleeceMm) / kRollMm;
        return std::sqrt(kCoreMm * kCoreMm + (kFullMm * kFullMm - kCoreMm * kCoreMm) * f);
    }
    double rpm_[3] = {};               // return pump, gyre A, gyre B

    // ---- things the user can break
    int turn_ = 0;      // knob detents not yet read by the UI (+ = clockwise)
    int push_ = 0;      // app ticks left to hold the knob in
    bool minStuckDry = false, maxStuckTripped = false, skimHigh = false, rollEmpty = false, blocked = false;
    bool rodiEmpty = false;   // ATO reservoir empty: the pump runs but adds nothing
    static constexpr double kRodiL = 20.0;
    double rodiL = kRodiL;    // RO/DI in the reservoir: the ATO pump moves 500 mL/min (the controller's default)
    bool jammed = false;      // roller motor stalled: the encoder doesn't move
    bool noSupply = false;    // drive 24 V fuse blown: drives read faulted, INA226 reads ~0 V
    int clears = 0;           // drive fault clears requested by the firmware
    bool faultClears = false; // a clear fixes the fault (a passing jam); false = it comes straight back
    bool fault_[3] = {};    // return pump, gyre A, gyre B
    bool crc_[3] = {};      // a corrupted I2C packet: the chip drops it, keeps driving, holds nFAULT low
    bool unplug_[3] = {};   // heater 1, heater 2, ambient probe
    double probe2Off = 0;   // probe 2 reads this much high (a drifting probe)
    bool deadHeaters = false, welded = false;   // both elements dead / heater 1's SSR welded on
    // mains board fuses, blown = true: F1 live in, F5 GP outlet, F4 skimmer, F2 heater 1, F3 heater 2
    enum Fuse : uint8_t { F1, F5, F4, F2, F3, kFuses };
    bool blown_[kFuses] = {};
    bool linkUnplugged = false;   // the mains link lead is out: the mains board has no 12 V, MAINS_OK reads high
    // The pretend hub passes on the UPS's state (ReefNet command "ups"), as Home Assistant / NUT would: 5 s after a
    // change and once a minute anyway
    bool hubSendsUps = true;
    bool upsOnBattery_ = false, upsSent_ = false;
    uint32_t upsChangeAt_ = 0, upsSentAt_ = 0;
    void hubUps() {
        if (mainsOff != upsOnBattery_ && !upsChangeAt_) upsChangeAt_ = ms;
        if (upsChangeAt_ && ms - upsChangeAt_ >= 5000) {
            upsOnBattery_ = mainsOff;
            upsChangeAt_ = 0;
            upsSent_ = false;
        }
        if (!hubUp || !hubSendsUps || (upsSent_ && ms - upsSentAt_ < 60000)) return;
        upsSent_ = true;
        upsSentAt_ = ms;
        inbox_.push_back(std::string(R"({"protocol":"reefnet.v2","module_id":"PickleReef.Controller","type":"command",)"
                                     R"("payload":{"name":"ups","id":"ups","args":{"on_battery":)") +
                         (upsOnBattery_ ? "true" : "false") + "}}}");
    }
    bool mainsOff = false;   // the mains supply is out (the UPS carries the controller's 24 V, so 12 V stays up)
    // The mains box's front-panel LEDs, left to right from the front: MAINS, 12V, HT1, HT2, SKM, ACC.
    // MAINS is green while there's mains after F1, red without (F1 open or an outage). 12V is always green. The channel LEDs (bicolour, cathode on the
    // channel's ULN output) are green while the channel is commanded; red instead when its fuse is open with mains
    // across it (the AC opto over the fuse steals the green current).
    enum class Lamp : uint8_t { Off, Green, Red };
    Lamp panelLamp(int ch) const {
        if (linkUnplugged) return Lamp::Off;   // the mains board's 12 V comes over the link
        const bool live = !mainsOff && !blown_[F1];
        const bool master = relay_[idx(Relay::HeatMaster)];
        const auto chan = [&](Relay r, bool fed, Fuse f) {
            return !relay_[idx(r)] ? Lamp::Off : fed && blown_[f] ? Lamp::Red : Lamp::Green;
        };
        switch (ch) {
            case 0: return live ? Lamp::Green : Lamp::Red;   // Q1 lights the red with no mains
            case 1: return Lamp::Green;
            case 2: return chan(Relay::Heat1, live && master, F2);
            case 3: return chan(Relay::Heat2, live && master, F3);
            case 4: return chan(Relay::Skimmer, live, F4);
            default: return chan(Relay::Outlet, live, F5);
        }
    }
    bool persist = true;
    bool inputsLost = false;            // the IO expander stops answering: floats and fault lines frozen
    const char* restartWhy = nullptr;   // this boot follows a hang or crash (faultRestart)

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
            case Sensor::MainsOk: return !mainsOff && !blown_[F1] && !linkUnplugged;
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
    bool inputsOk() override { return !inputsLost; }
    const char* faultRestart() override { return restartWhy; }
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
    void display(const uint8_t* frame) override { memcpy(frame_, frame, kFrameBytes); }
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
        double watts = relay_[idx(Relay::HeatMaster)] && !deadHeaters && !blown_[F1] && !mainsOff && !linkUnplugged
                           ? ((relay_[idx(Relay::Heat1)] || welded) && !blown_[F2] ? 150.0 : 0.0) +
                                 (relay_[idx(Relay::Heat2)] && !blown_[F3] ? 150.0 : 0.0)
                           : 0.0;
        watts += 30.0 * motor_[idx(Motor::ReturnPump)];
        water += (watts - 25.0 * (water - air)) / (150.0 * 4186.0) * dt;

        level -= 6.0 / 3600.0 * dt;   // evaporation, 6 mm an hour
        if (level >= 12.0) maxUp_ = true;
        else if (level < 11.0) maxUp_ = false;
        // the ATO pump only runs if the board's Q6 interlock (ATO_MAX) lets it
        if (relay_[idx(Relay::AtoPump)] && !sensor(Sensor::AtoMax) && !rodiEmpty && rodiL > 0) {
            level += 0.4 * dt;
            rodiL -= 0.5 / 60.0 * dt;
        }

        clog += dt / 1200.0;   // the fleece clogs in about 20 minutes
        const double roll = motor_[idx(Motor::Roller)];
        if (roll > 0 && !jammed) {
            // the take-up motor pulls the fleece at about 40 mm/s (at 60 %); the supply roll turns the encoder at
            // 2400 counts per turn, so the counts per mm go up as the roll gets smaller
            const double mm = roll * dt * 65.0;
            encoder += mm * 2400.0 / (3.14159265 * rollDiameter());
            if (!rollEmpty && fleeceMm > 0) {   // 30 mm of clean fleece clears a clogged patch
                fleeceMm -= mm;
                fedMm += mm;
                clog = std::max(0.0, clog - mm / 29.5);
            }
        }

        // the return pump spins up with a 1.5 s lag; the gyres (small, light rotors) follow in about 0.15 s
        const double lag[3] = {1.5, 0.15, 0.15};
        const double maxRpm[3] = {3000.0, 2000.0, 2000.0};
        for (int i = 0; i < 3; ++i) {
            const double k = 1.0 - std::exp(-dt / lag[i]);
            const double target = (fault_[i] || noSupply) ? 0.0 : motor_[i] * maxRpm[i];
            rpm_[i] += (target - rpm_[i]) * k;
        }
        const double flowTarget = blocked ? 0.0 : rpm_[0] / 3000.0 * 25.0;
        flow += (flowTarget - flow) * (1.0 - std::exp(-dt / 1.5));   // follows the return pump
    }

    void step(App& app) {
        if (!fleeceSynced) {   // start the real roll where the controller's saved count says it is
            fleeceSynced = true;
            if (app.settings.rollLengthM) fleeceMm = std::min(kRollMm, app.ctl.rollLeftM() * 1000.0);
        }
        ms += kTickMs;
        hubUps();
        app.tick();
        physics(kTickMs / 1000.0);
        if (push_ > 0) --push_;
    }
};

// ---------------------------------------------------------------- OLED screenshots (PNG, no libraries)
uint32_t crc32(const uint8_t* p, size_t n, uint32_t c = 0) {
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t v = i;
            for (int k = 0; k < 8; ++k) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
            table[i] = v;
        }
    c = ~c;
    for (size_t i = 0; i < n; ++i) c = table[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}

void be32(std::vector<uint8_t>& v, uint32_t x) {
    for (int s = 24; s >= 0; s -= 8) v.push_back(static_cast<uint8_t>(x >> s));
}

void chunk(FILE* f, const char* type, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> c(type, type + 4);
    c.insert(c.end(), data.begin(), data.end());
    std::vector<uint8_t> len;
    be32(len, static_cast<uint32_t>(data.size()));
    std::vector<uint8_t> crc;
    be32(crc, crc32(c.data(), c.size()));
    fwrite(len.data(), 1, 4, f);
    fwrite(c.data(), 1, c.size(), f);
    fwrite(crc.data(), 1, 4, f);
}

// The screen at 4 x, each OLED pixel a 3 x 3 dot with a dark gap (the look of the real panel). Grey scale PNG with
// stored (uncompressed) deflate blocks: no zlib needed.
bool savePng(const SimHal& h, const std::string& path) {
    constexpr int kZoom = 4, W = kScreenW * kZoom, H = kScreenH * kZoom;
    std::vector<uint8_t> raw;
    for (int y = 0; y < H; ++y) {
        raw.push_back(0);   // filter: none
        for (int x = 0; x < W; ++x) {
            const bool gap = x % kZoom == kZoom - 1 || y % kZoom == kZoom - 1;
            raw.push_back(h.px(x / kZoom, y / kZoom) ? (gap ? 70 : 240) : (gap ? 8 : 18));
        }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) a = (a + v) % 65521, b = (b + a) % 65521;
    for (size_t off = 0; off < raw.size();) {
        const size_t n = std::min<size_t>(65535, raw.size() - off);
        z.push_back(off + n == raw.size() ? 1 : 0);
        z.push_back(static_cast<uint8_t>(n));
        z.push_back(static_cast<uint8_t>(n >> 8));
        z.push_back(static_cast<uint8_t>(~n));
        z.push_back(static_cast<uint8_t>(~n >> 8));
        z.insert(z.end(), raw.begin() + off, raw.begin() + off + n);
        off += n;
    }
    be32(z, (b << 16) | a);
    std::vector<uint8_t> ihdr;
    be32(ihdr, W);
    be32(ihdr, H);
    ihdr.insert(ihdr.end(), {8, 0, 0, 0, 0});   // 8-bit grey
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    chunk(f, "IHDR", ihdr);
    chunk(f, "IDAT", z);
    chunk(f, "IEND", {});
    fclose(f);
    return true;
}

// screens\NN-what.png next to the exe; the test prints where each one went
std::string shot(const SimHal& h, const char* what, bool print = true) {
    static int n = 0;
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string dir(exe);
    dir = dir.substr(0, dir.find_last_of("\\/") + 1) + "screens";
    if (n == 0) {   // a fresh set each run
        CreateDirectoryA(dir.c_str(), nullptr);
        WIN32_FIND_DATAA fd;
        HANDLE hf = FindFirstFileA((dir + "\\*.png").c_str(), &fd);
        if (hf != INVALID_HANDLE_VALUE) {
            do DeleteFileA((dir + "\\" + fd.cFileName).c_str());
            while (FindNextFileA(hf, &fd));
            FindClose(hf);
        }
    }
    std::string name(what);
    for (char& c : name)
        if (!isalnum(static_cast<unsigned char>(c))) c = '-';
    char file[16];
    snprintf(file, sizeof file, "%02d-", ++n);
    const std::string path = dir + "\\" + file + name + ".png";
    const bool ok = savePng(h, path);
    if (print) printf("  %-28s %s\n", what, ok ? ("screens\\" + std::string(file) + name + ".png").c_str() : "(not saved)");
    return path;
}

}  // namespace
