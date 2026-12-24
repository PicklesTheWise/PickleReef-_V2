// PickleReef V2 desktop simulator (Windows).
// Runs the real core firmware (lib/reef_core) against a simple simulated tank:
// heaters warm the water, evaporation drops the sump, the ATO tops it up, the fleece clogs and the roller advances.
//   reefsim             the simulator window (gui.cpp): the OLED, the knob, every input and live charts
//   reefsim --console   the same in the console (keyboard only)
//   reefsim --test      scripted scenario with checks, exit code 0 = pass
#include "sim_hal.h"

int runGui();   // gui.cpp

namespace {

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

    // the OLED: each braille character is 2 x 4 pixels, so the 128 x 64 screen is 64 x 16 characters
    at(3, 3);
    printf("\x1b[90m\xe2\x94\x8c");
    for (int i = 0; i < kScreenW / 2; ++i) printf("\xe2\x94\x80");
    printf("\xe2\x94\x90\x1b[0m");
    static const uint8_t kDot[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
    for (int row = 0; row < kScreenH / 4; ++row) {
        at(4 + row, 3);
        printf("\x1b[90m\xe2\x94\x82\x1b[97;40m");
        for (int col = 0; col < kScreenW / 2; ++col) {
            uint8_t bits = 0;
            for (int dy = 0; dy < 4; ++dy)
                for (int dx = 0; dx < 2; ++dx)
                    if (h.px(col * 2 + dx, row * 4 + dy)) bits |= kDot[dy][dx];
            printf("\xe2%c%c", 0xA0 + (bits >> 6), 0x80 + (bits & 0x3F));   // U+2800 + bits
        }
        printf("\x1b[0m\x1b[90m\xe2\x94\x82\x1b[0m");
    }
    at(4 + kScreenH / 4, 3);
    printf("\x1b[90m\xe2\x94\x94");
    for (int i = 0; i < kScreenW / 2; ++i) printf("\xe2\x94\x80");
    printf("\xe2\x94\x98\x1b[0m");
    at(5, 72);
    printf("Turn knob    arrows (left/up anticlockwise)");
    at(6, 72);
    printf("Push knob    Enter or space");
    at(7, 72);
    printf("Screenshot   s (PNG in screens\\)");
    at(9, 72);
    printf("Status LED   \x1b[38;2;%d;%d;%dm\xe2\x97\x8f\x1b[0m  ", h.led_[0] ? 255 : 40, h.led_[1] ? 255 : 40,
           h.led_[2] ? 255 : 40);

    int y = 6 + kScreenH / 4;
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
    printf("%-15s %4.1f L    %-30s", "RO/DI", h.rodiEmpty ? 0.0 : h.rodiL, h.rodiEmpty ? "w (EMPTY)  W refill" : "w empty  W refill");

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
                case 'W': h.rodiL = SimHal::kRodiL; break;
                case 'h': h.deadHeaters = !h.deadHeaters; break;
                case 'H': h.welded = !h.welded; break;
                case 'o': h.probe2Off = h.probe2Off ? 0.0 : 1.0; break;
                case 'c': h.hubUp = !h.hubUp; break;
                case 's': shot(h, "snapshot", false); break;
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
// turn to a status page by its title (from the status pages, not from inside a settings list)
bool goPage(SimHal& h, App& app, const char* title) {
    for (int i = 0; i < 10 && strcmp(app.ui.pageTitle(), title) != 0; ++i) tap(h, app, Knob::Cw);
    const bool ok = !app.ui.inSettings() && strcmp(app.ui.pageTitle(), title) == 0;
    if (!ok) check(false, (std::string("reach the ") + title + " page").c_str());
    return ok;
}
// open the shown page's settings (unless already in them), turn to an item by name and push it
bool pick(SimHal& h, App& app, const char* item) {
    if (!app.ui.inSettings()) tap(h, app, Knob::Push);
    for (int i = 0; i < 12 && strcmp(app.ui.selectedItem(), item) != 0; ++i) tap(h, app, Knob::Cw);
    const bool ok = strcmp(app.ui.selectedItem(), item) == 0;
    if (!ok) check(false, (std::string("find \"") + item + "\" in the " + app.ui.pageTitle() + " settings").c_str());
    tap(h, app, Knob::Push);
    return ok;
}

int selfTest() {
    SimHal h;
    h.persist = false;
    App app(h);
    app.begin();
    const Readings& r = app.ctl.readings();

    printf("Splash screen\n");
    runFor(h, app, 1);
    shot(h, "splash");
    check(app.ui.splashing(), "the PickleReef splash shows at power-up");
    runFor(h, app, 4.5);
    check(!app.ui.splashing(), "the splash ends after 5 s");
    shot(h, "home");

    printf("Warm-up, 1 h\n");
    uint32_t atoStarts = 0;
    bool wasRunning = false;
    for (int i = 0; i < 3600 * 50; ++i) {
        h.step(app);
        if (r.atoRunning && !wasRunning) ++atoStarts;
        wasRunning = r.atoRunning;
    }
    shot(h, "after 1 h");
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
    shot(h, "temp page");

    printf("Status pages\n");
    {
        std::string seen;
        for (int i = 0; i < 7; ++i) {
            shot(h, app.ui.pageTitle());
            seen += std::string(app.ui.pageTitle()) + " ";
            tap(h, app, Knob::Cw);
        }
        check(seen == "HOME TEMPERATURE RETURN PUMP WAVES LEVEL ROLLER ALARMS " && !strcmp(app.ui.pageTitle(), "HOME"),
              "the knob scrolls Home, Temperature, Return pump, Waves, Level, Roller, Alarms and round again");
    }

    printf("Feed mode from Home's settings\n");
    tap(h, app, Knob::Push);
    shot(h, "home settings");
    check(app.ui.inSettings() && !strcmp(app.ui.selectedItem(), "Feed mode"), "a push on Home opens its settings");
    tap(h, app, Knob::Push);
    runFor(h, app, 5);
    shot(h, "feeding");
    check(app.ctl.feeding() && h.motor_[0] == 0 && !h.relay_[idx(Relay::Skimmer)], "pumps and skimmer stop");
    runFor(h, app, 10 * 60);
    check(!app.ctl.feeding() && h.motor_[0] > 0.7f, "feed mode ends after 10 min, pump back on");
    check(!h.relay_[idx(Relay::Skimmer)], "skimmer waits after feeding");
    runFor(h, app, 125);
    check(h.relay_[idx(Relay::Skimmer)], "skimmer back on after 2 min");

    printf("Gyre modes\n");
    goPage(h, app, "WAVES");
    tap(h, app, Knob::Push);
    shot(h, "waves settings");
    pick(h, app, "Gyre mode");
    tap(h, app, Knob::Cw);
    shot(h, "editing");
    tap(h, app, Knob::Push);
    check(app.settings.gyreMode == static_cast<uint8_t>(GyreMode::Alternate), "Alternate chosen in the Waves settings");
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
    shot(h, "wave page");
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

    printf("Change the setpoint to 26.0 (Temperature settings)\n");
    goPage(h, app, "TEMPERATURE");
    shot(h, "temperature graph");
    tap(h, app, Knob::Push);
    shot(h, "temperature settings");
    pick(h, app, "Temp setpoint");
    for (int i = 0; i < 5; ++i) tap(h, app, Knob::Cw);
    shot(h, "editing");
    tap(h, app, Knob::Push);
    check(std::fabs(app.settings.setpoint - 26.0f) < 0.01f, "setpoint saved as 26.0");
    pick(h, app, "1-probe start");
    tap(h, app, Knob::Cw);
    tap(h, app, Knob::Push);
    check(!app.settings.oneProbeStart, "1-probe start (on by default) switched off in the menu");
    app.settings.oneProbeStart = true;
    runFor(h, app, 31);
    shot(h, "menu timed out");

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
    shot(h, "heat page");
    h.unplug_[0] = true;
    runFor(h, app, 30);
    check(!(app.ctl.alarms() & ALM_PROBE1) && heating(), "probe 1 silent 30 s: not offline yet, still heating");
    runFor(h, app, 20);
    shot(h, "probe 1 offline");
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
    shot(h, "over the ceiling");
    check(stopped() && !strcmp(app.ctl.alarmDetail(ALM_HEAT_STOP), "Over 27.5C"), "over 27.5 C: instant heat stop");
    h.water = 23.0;
    runFor(h, app, 10);
    shot(h, "cause gone");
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
        shot(h, "ssr stuck");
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
        goPage(h, app, "TEMPERATURE");
        shot(h, "relay mode");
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
    shot(h, "low temp");
    runFor(h, app, 18 * 60);
    check(!(app.ctl.alarms() & ALM_HEAT_STALL), "dead elements, 29 min at 100 %: no alarm yet");
    runFor(h, app, 3 * 60);
    shot(h, "no heat rise");
    check((app.ctl.alarms() & ALM_HEAT_STALL) && heating(), "30 min flat out with no rise: alarm, heaters still on");
    h.deadHeaters = false;
    app.settings.stallMin = 240;
    h.water = 26.0;
    app.ctl.clearAlarms();
    runFor(h, app, 2);
    check(!(app.ctl.alarms() & (ALM_HEAT_STALL | ALM_HEAT_STOP)), "heater alarms cleared");

    goPage(h, app, "TEMPERATURE");
    pick(h, app, "Reset integral");
    check(app.settings.heatIntegral == 0 && app.ctl.readings().heatIntegralPct > -1e9f, "Reset integral from the menu");
    runFor(h, app, 31);

    printf("ATO max run from the Level settings\n");
    goPage(h, app, "LEVEL");
    shot(h, "level page");
    pick(h, app, "ATO max run");
    for (int i = 0; i < 6; ++i) tap(h, app, Knob::Cw);   // 120 s in 30 s steps
    shot(h, "editing");
    tap(h, app, Knob::Push);
    check(app.settings.atoMaxRunS == 300, "ATO max run set to 300 s");
    pick(h, app, "ATO max run");
    for (int i = 0; i < 40; ++i) tap(h, app, Knob::Ccw);
    tap(h, app, Knob::Push);
    check(app.settings.atoMaxRunS == 10, "it stops at 10 s");
    pick(h, app, "ATO max run");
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
    shot(h, "alarm shown");
    h.rodiEmpty = false;
    app.ctl.clearAlarms();
    h.minStuckDry = true;
    runFor(h, app, 60);
    const bool conflict = (app.ctl.alarms() & ALM_ATO_FLOATS) && app.ctl.atoLocked() && h.level >= 11.9;
    runFor(h, app, 15 * 60);   // the level drops back below the max float: the ATO must stay off
    check(conflict && app.ctl.atoLocked() && !h.relay_[idx(Relay::AtoPump)] && h.level < 11.0,
          "stuck low float: fills to max, then float conflict locks the ATO out");
    shot(h, "alarm shown");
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
    {   // the encoder is on the supply roll: an advance must feed 30 mm on a full roll and on a nearly empty one
        auto advance = [&](double leftMm) {
            h.fleeceMm = leftMm;
            app.settings.rollUsedMm = static_cast<uint32_t>(app.settings.rollLengthM * 1000.0 - leftMm);
            const double fed = h.fedMm;
            h.clog = 1.0;
            runFor(h, app, 3);
            return h.fedMm - fed;
        };
        const double full = advance(SimHal::kRollMm), empty = advance(1500.0);
        printf("  one advance: %.1f mm off a full roll, %.1f mm off a nearly empty one\n", full, empty);
        check(std::fabs(full - 30.0) < 2.0 && std::fabs(empty - 30.0) < 2.0, "an advance is 30 mm, full roll or nearly empty");
        app.settings.rollUsedMm = 0;
        h.fleeceMm = SimHal::kRollMm;
        app.ctl.clearAlarms();
    }

    printf("Drives\n");
    h.fault_[0] = true;
    runFor(h, app, 2);
    shot(h, "pump drive locked");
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
        shot(h, "pump recovered");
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
    shot(h, "drive fuse blown");
    check((app.ctl.alarms() & ALM_NO_24V) && !(app.ctl.alarms() & (ALM_FAULT_A | ALM_FAULT_B | ALM_FAULT_P)) &&
              !strcmp(app.ctl.alarmDetail(ALM_NO_24V), "No 24V: P A B"),
          "no 24 V: one supply alarm instead of three drive faults");
    h.noSupply = false;
    app.ctl.clearAlarms();
    check(h.clears > 0, "clear alarms also clears the drive chips");
    runFor(h, app, 10);
    app.settings.pumpMinWatts = 30;   // the simulated pump draws about 20 W at 80 %
    runFor(h, app, 15);
    shot(h, "dry run");
    check((app.ctl.alarms() & ALM_PUMP_DRY) && h.motor_[0] == 0 && !(app.ctl.alarms() & ALM_NO_FLOW),
          "pump power below the dry-run threshold: alarm, pump stopped (no no-flow alarm)");
    runFor(h, app, 9 * 60);
    shot(h, "resting");
    check(h.motor_[0] == 0, "rests 10 min");
    runFor(h, app, 65);
    check(h.motor_[0] > 0.7f, "retries after 10 min");
    runFor(h, app, 45);
    check(h.motor_[0] == 0 && (app.ctl.alarms() & ALM_PUMP_DRY), "still dry: stops again within 40 s");
    app.settings.pumpMinWatts = 0;   // the sump has refilled
    runFor(h, app, 11 * 60);
    shot(h, "retried");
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
    shot(h, "skimmer cut");
    h.skimHigh = false;
    runFor(h, app, 60);
    check(!h.relay_[idx(Relay::Skimmer)], "still off 1 min after the level drops");
    runFor(h, app, 70);
    check(h.relay_[idx(Relay::Skimmer)] && (app.ctl.alarms() & ALM_SKIM_HIGH), "back on after the restart delay, alarm kept");

    printf("Skimmer float switched off (no float fitted yet)\n");
    app.ctl.clearAlarms();
    goPage(h, app, "LEVEL");
    tap(h, app, Knob::Push);
    tap(h, app, Knob::Cw);
    tap(h, app, Knob::Cw);
    shot(h, "level settings");
    pick(h, app, "Skimmer float");
    tap(h, app, Knob::Cw);
    shot(h, "editing");
    tap(h, app, Knob::Push);
    h.skimHigh = true;
    runFor(h, app, 5);
    check(!app.settings.skimmerFloat && h.relay_[idx(Relay::Skimmer)] && !(app.ctl.alarms() & ALM_SKIM_HIGH),
          "float off in the menu (none fitted): an open J22 no longer cuts the skimmer");
    h.skimHigh = false;
    app.settings.skimmerFloat = true;
    runFor(h, app, 31);
    goPage(h, app, "LEVEL");
    pick(h, app, "Skimmer delay");
    tap(h, app, Knob::Ccw);   // 120 -> 90 -> 60 s
    tap(h, app, Knob::Ccw);
    shot(h, "skimmer delay");
    tap(h, app, Knob::Push);
    check(app.settings.skimmerDelayS == 60, "skimmer restart delay set from the Level settings");
    app.settings.skimmerDelayS = 120;
    runFor(h, app, 31);

    printf("On / off switches\n");
    {
        goPage(h, app, "RETURN PUMP");
        pick(h, app, "Return pump");   // edit: ON
        tap(h, app, Knob::Cw);         // -> off
        tap(h, app, Knob::Push);       // asks first
        const bool asked = app.ui.confirming();
        shot(h, "pump off confirm");
        tap(h, app, Knob::Push);       // "No" is selected
        check(asked && !app.ui.confirming() && app.settings.pumpEnabled && app.ui.inSettings(),
              "return pump off asks first, and No keeps it running");
        pick(h, app, "Return pump");
        tap(h, app, Knob::Cw);
        tap(h, app, Knob::Push);
        tap(h, app, Knob::Cw);         // -> Yes
        tap(h, app, Knob::Push);
        runFor(h, app, 20);
        check(!app.settings.pumpEnabled && h.motor_[0] == 0 && !h.relay_[idx(Relay::Skimmer)] &&
                  !(app.ctl.alarms() & (ALM_NO_FLOW | ALM_PUMP_DRY)),
              "Yes: pump stopped, skimmer held, no flow alarm");
        runFor(h, app, 31);
        shot(h, "home, pump off");
        goPage(h, app, "RETURN PUMP");
        pick(h, app, "Return pump");
        tap(h, app, Knob::Cw);         // -> ON, no question
        tap(h, app, Knob::Push);
        runFor(h, app, 3);
        check(app.settings.pumpEnabled && !app.ui.confirming() && h.motor_[0] > 0.7f && !h.relay_[idx(Relay::Skimmer)],
              "pump back on at once (no question); the skimmer waits its restart delay");
        runFor(h, app, 125);
        check(h.relay_[idx(Relay::Skimmer)], "skimmer back on after the delay");

        goPage(h, app, "TEMPERATURE");
        pick(h, app, "Heaters");
        tap(h, app, Knob::Cw);
        tap(h, app, Knob::Push);
        const bool heatAsked = app.ui.confirming();
        tap(h, app, Knob::Cw);
        tap(h, app, Knob::Push);
        runFor(h, app, 2);
        check(heatAsked && !app.settings.heatersEnabled && !h.relay_[idx(Relay::HeatMaster)] &&
                  !h.relay_[idx(Relay::Heat1)] && !h.relay_[idx(Relay::Heat2)],
              "heaters off (after Yes): master relay and both SSRs off at once");
        app.settings.heatersEnabled = true;
        runFor(h, app, 31);   // the menu times out to Home

        goPage(h, app, "WAVES");
        pick(h, app, "Gyres");
        tap(h, app, Knob::Cw);
        tap(h, app, Knob::Push);
        runFor(h, app, 1);
        check(!app.ui.confirming() && !app.settings.gyresEnabled && h.motor_[1] == 0 && h.motor_[2] == 0,
              "gyres off: no question, both stopped");
        app.settings.gyresEnabled = true;
        runFor(h, app, 31);
    }

    printf("IO expander lost\n");
    app.ctl.clearAlarms();
    runFor(h, app, 130);
    h.level = -1.0;   // the sump wants a top-up as the inputs go
    h.inputsLost = true;
    runFor(h, app, 10);
    shot(h, "inputs lost");
    check((app.ctl.alarms() & ALM_INPUTS) && !h.relay_[idx(Relay::Skimmer)] && !h.relay_[idx(Relay::AtoPump)],
          "expander silent: alarm, skimmer cut (fail-safe), no top-up on frozen floats");
    h.inputsLost = false;
    runFor(h, app, 2);
    check(!(app.ctl.alarms() & (ALM_INPUTS | ALM_SKIM_HIGH)), "expander back: the alarm clears by itself, no overflow alarm left");
    runFor(h, app, 130);
    check(h.relay_[idx(Relay::Skimmer)], "skimmer back after its restart delay");

    printf("Mains sense\n");
    {
        app.ctl.clearAlarms();
        runFor(h, app, 65);   // the hub has told the controller the UPS is on mains
        check(app.ctl.readings().ups == 0 && app.ctl.readings().mainsOk && !(app.ctl.alarms() & (ALM_MAINS_OUT | ALM_MAINS_BOX)),
              "mains on, UPS on mains: no mains alarm");
        h.mainsOff = true;
        runFor(h, app, 10);
        shot(h, "mains outage");
        check((app.ctl.alarms() & ALM_MAINS_OUT) && !(app.ctl.alarms() & ALM_MAINS_BOX) && !app.ctl.readings().mainsOk,
              "outage: the UPS goes on battery, a mains outage alarm, not a mains box fault");
        h.mainsOff = false;
        runFor(h, app, 10);
        check(!(app.ctl.alarms() & (ALM_MAINS_OUT | ALM_MAINS_BOX)) && app.ctl.readings().mainsOk, "mains back: it clears");
        h.blown_[SimHal::F1] = true;
        runFor(h, app, 30);
        check(!(app.ctl.alarms() & ALM_MAINS_BOX), "F1 blown: nothing for the first minute (the UPS report may be on its way)");
        runFor(h, app, 35);
        shot(h, "mains box fault");
        check((app.ctl.alarms() & ALM_MAINS_BOX) && !(app.ctl.alarms() & ALM_MAINS_OUT) &&
                  !strcmp(app.ctl.alarmDetail(ALM_MAINS_BOX), "F1 or lead?") && h.panelLamp(0) == SimHal::Lamp::Red,
              "F1 blown with the UPS on mains: mains box alarm \"F1 or lead?\", MAINS LED red");
        h.blown_[SimHal::F1] = false;
        runFor(h, app, 5);
        check(!(app.ctl.alarms() & ALM_MAINS_BOX), "new fuse: it clears");
        h.hubSendsUps = false;
        runFor(h, app, 11 * 60);
        check(app.ctl.readings().ups == -1, "no UPS report for 10 min: unknown");
        h.linkUnplugged = true;
        runFor(h, app, 65);
        check((app.ctl.alarms() & ALM_MAINS_BOX) && !strcmp(app.ctl.alarmDetail(ALM_MAINS_BOX), "No mains: F1?"),
              "lead unplugged, UPS unknown: mains box alarm (it fails to \"no mains\")");
        h.linkUnplugged = false;
        h.hubSendsUps = true;
        runFor(h, app, 65);
        check(!(app.ctl.alarms() & (ALM_MAINS_OUT | ALM_MAINS_BOX)) && app.ctl.readings().ups == 0, "all back");
        runFor(h, app, 31);   // the alarm page times out
    }

    printf("Roll length\n");
    app.settings.rollUsedMm = 29500;
    runFor(h, app, 1);
    check(app.ctl.alarms() & ALM_ROLL_LOW, "under 1 m left: roll low alarm");
    runFor(h, app, 31);   // the roll low alarm opened the Alarms page; back to the pages
    goPage(h, app, "ROLLER");
    shot(h, "roller page");
    pick(h, app, "New roll");
    shot(h, "after New roll");
    check(app.settings.rollUsedMm == 0, "New roll from the menu resets it");

    printf("RO/DI reservoir\n");
    {
        app.settings.atoUsedMl = 0;
        const double before = h.rodiL;
        h.level = -1.0;   // a top-up, timed here
        uint32_t onMs = 0;
        for (int i = 0; i < 90 * 50; ++i) {
            h.step(app);
            if (h.relay_[idx(Relay::AtoPump)]) onMs += kTickMs;
        }
        const double expectMl = onMs / 60000.0 * app.settings.atoFlowMlMin;
        printf("  pump on %.1f s: counted %u mL, expected %.0f, the sim reservoir lost %.0f mL\n", onMs / 1000.0,
               static_cast<unsigned>(app.settings.atoUsedMl), expectMl, (before - h.rodiL) * 1000.0);
        check(onMs > 0 && std::fabs(app.settings.atoUsedMl - expectMl) < 20.0, "a top-up is counted off the reservoir");
        app.settings.atoUsedMl = 17500;   // 2.5 L of 20 left
        runFor(h, app, 1);
        check((app.ctl.alarms() & ALM_RODI_LOW) && strcmp(app.ui.pageTitle(), "ALARMS") == 0,
              "under 15 % left: RO/DI low, Alarms page shown");
        shot(h, "RO/DI low");
        tap(h, app, Knob::Push);
        tap(h, app, Knob::Cw);
        tap(h, app, Knob::Cw);
        shot(h, "alarms list");
        pick(h, app, "RO/DI refill");   // from the alarm screen's list
        runFor(h, app, 1);
        shot(h, "after RO/DI refilled");
        check(app.settings.atoUsedMl == 0 && !(app.ctl.alarms() & ALM_RODI_LOW) && !app.ui.inSettings(),
              "RO/DI refill on the Alarms page resets it and clears the alarm");
        app.settings.rollUsedMm = 29500;
        runFor(h, app, 1);
        pick(h, app, "New roll");
        runFor(h, app, 1);
        check(app.settings.rollUsedMm == 0 && !(app.ctl.alarms() & ALM_ROLL_LOW), "New roll on the Alarms page as well");
        runFor(h, app, 31);

        // the resets are listed only while their alarm is up: an ATO timeout shows RO/DI refill, not New roll
        h.rodiEmpty = true;
        h.level = -1.0;
        runFor(h, app, 130);
        tap(h, app, Knob::Push);
        std::string items;
        for (int i = 0; i < 6; ++i) {
            items += std::string(app.ui.selectedItem()) + ", ";
            tap(h, app, Knob::Cw);
        }
        printf("  Alarms list with an ATO timeout: %s\n", items.c_str());
        check((app.ctl.alarms() & ALM_ATO_TIMEOUT) && items.find("RO/DI refill") != std::string::npos &&
                  items.find("New roll") == std::string::npos,
              "Alarms list: only the reset for the alarm that's up");
        shot(h, "alarms list, ATO timeout");
        h.rodiEmpty = false;
        pick(h, app, "RO/DI refill");
        runFor(h, app, 60);   // 5 s low-float delay, then about 32 s to fill from -1 mm to the max float
        check(!(app.ctl.alarms() & ALM_ATO_TIMEOUT) && !app.ctl.atoLocked() && h.relay_[idx(Relay::AtoPump)] == false &&
                  h.sensor(Sensor::AtoMax),
              "RO/DI refill clears the ATO timeout and the ATO tops up again");
        runFor(h, app, 31);

        // a reset or clear on the Alarms page goes back to the screen the alarm interrupted
        goPage(h, app, "LEVEL");
        tap(h, app, Knob::Push);
        tap(h, app, Knob::Cw);
        tap(h, app, Knob::Cw);
        const std::string was = app.ui.selectedItem();
        app.settings.rollUsedMm = 29500;   // roll low: the Alarms page takes over
        runFor(h, app, 1);
        const bool jumped = strcmp(app.ui.pageTitle(), "ALARMS") == 0 && !app.ui.inSettings();
        pick(h, app, "New roll");
        check(jumped && strcmp(app.ui.pageTitle(), "LEVEL") == 0 && app.ui.inSettings() && was == app.ui.selectedItem(),
              "New roll on the Alarms page: back in the Level settings on the same item");
        tap(h, app, Knob::Ccw);   // to "Back" via the top of the list, then out to the page
        pick(h, app, "Back");
        goPage(h, app, "RETURN PUMP");
        h.jammed = true;
        h.clog = 1.0;
        runFor(h, app, 5);
        const bool jammedShown = strcmp(app.ui.pageTitle(), "ALARMS") == 0;
        h.jammed = false;
        pick(h, app, "Clear alarms");
        check(jammedShown && strcmp(app.ui.pageTitle(), "RETURN PUMP") == 0 && !app.ui.inSettings(),
              "Clear alarms: back on the Return pump page");
        runFor(h, app, 5);
    }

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
        shot(h4, "restart splash");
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
        h4.restartWhy = "Loop hung: WDT";   // the watchdog fired
        App a7(h4);
        a7.begin();
        runFor(h4, a7, 1);
        check((a7.ctl.alarms() & ALM_RESTART) && !strcmp(a7.ctl.alarmDetail(ALM_RESTART), "Loop hung: WDT"),
              "a watchdog or crash restart raises a latched alarm with the reason");
        runFor(h4, a7, 5);
        shot(h4, "after watchdog restart");
        check(!a7.ui.splashing(), "after the splash the restart alarm is on screen");
        h4.restartWhy = nullptr;
        a7.ctl.clearAlarms();
        runFor(h4, a7, 1);
        check(!(a7.ctl.alarms() & ALM_RESTART), "Clear alarms clears it");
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
    if (argc > 1 && strcmp(argv[1], "--console") == 0) return interactive();
    return runGui();
}
