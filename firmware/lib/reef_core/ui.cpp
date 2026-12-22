#include "ui.h"

#include <cstdio>
#include <cstring>

#include "gyre.h"

namespace reef {

namespace {
constexpr uint32_t kRepeatDelay = 600, kRepeatEvery = 120;   // hold Up/Down to repeat
constexpr uint32_t kMenuTimeout = 30000;                       // idle menu falls back to the status pages
constexpr uint32_t kRefresh = 250;

enum Item {
    I_FEED, I_SETPOINT, I_PUMP, I_GYRES, I_ATO_TIMEOUT, I_OUTLET, I_SKIM_FLOAT, I_NEW_ROLL, I_CLEAR, I_BACK,
    I_GYRE_MODE, I_GYRE_A, I_GYRE_B, I_GYRE_RAMP, I_GYRE_HOLD, I_GYRE_PAUSE, I_GYRE_OVERLAP, I_GYRE_MIN, I_GYRE_BACK,
    I_HEATER, I_KP, I_KI, I_PERIOD, I_AUTOTUNE, I_ONE_PROBE, I_RESET_INT, I_HEAT_BACK
};
const uint8_t kMain[] = {I_FEED,       I_HEATER,   I_PUMP,  I_GYRES, I_ATO_TIMEOUT,
                         I_OUTLET,     I_SKIM_FLOAT, I_NEW_ROLL, I_CLEAR, I_BACK};
const uint8_t kGyres[] = {I_GYRE_MODE,  I_GYRE_A,       I_GYRE_B,   I_GYRE_RAMP, I_GYRE_HOLD,
                          I_GYRE_PAUSE, I_GYRE_OVERLAP, I_GYRE_MIN, I_GYRE_BACK};
struct Menu {
    const uint8_t* items;
    int count;
};
const uint8_t kHeater[] = {I_SETPOINT, I_KP,        I_KI,        I_PERIOD,
                           I_AUTOTUNE, I_ONE_PROBE, I_RESET_INT, I_HEAT_BACK};
const Menu kMenus[] = {{kMain, sizeof kMain}, {kGyres, sizeof kGyres}, {kHeater, sizeof kHeater}};

enum Page { P_TEMP, P_HEAT, P_PUMP, P_WAVE, P_GYRE, P_LEVEL, P_ROLLER, P_POWER, P_ALARM, P_COUNT };

bool isSeconds(int id) { return id == I_GYRE_RAMP || id == I_GYRE_HOLD || id == I_GYRE_PAUSE || id == I_ATO_TIMEOUT; }
bool isOnOff(int id) { return id == I_OUTLET || id == I_SKIM_FLOAT || id == I_AUTOTUNE || id == I_ONE_PROBE; }

// copy into a 16-character row, padded with spaces
void row(char* out, const char* in) {
    size_t n = strlen(in);
    if (n > 16) n = 16;
    memcpy(out, in, n);
    memset(out + n, ' ', 16 - n);
    out[16] = 0;
}

void temp(char* out, float t) {   // 4 characters
    if (std::isnan(t)) snprintf(out, 5, " -- ");
    else snprintf(out, 5, "%4.1f", t);
}

void watts(char* out, float w) {   // 4 characters
    if (std::isnan(w)) snprintf(out, 5, " --W");
    else snprintf(out, 5, "%3.0fW", w);
}

float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

int popcount(uint32_t v) {
    int n = 0;
    for (; v; v &= v - 1) ++n;
    return n;
}
}  // namespace

void Ui::begin() { lastKey_ = hal_.millis(); }

bool Ui::press(Button b, bool repeat, uint32_t now) {
    Key& k = keys_[static_cast<int>(b)];
    const bool down = hal_.button(b);
    bool fire = false;
    if (down && !k.held) {
        k.held = true;
        k.next = now + kRepeatDelay;
        fire = true;
    } else if (down && repeat && static_cast<int32_t>(now - k.next) >= 0) {
        k.next = now + kRepeatEvery;
        fire = true;
    } else if (!down) {
        k.held = false;
    }
    if (fire) {
        lastKey_ = now;
        dirty_ = true;
    }
    return fire;
}

int Ui::itemId(int index) const { return kMenus[menu_].items[index]; }
int Ui::menuLength() const { return kMenus[menu_].count; }

void Ui::tick() {
    const uint32_t now = hal_.millis();
    const bool up = press(Button::Up, true, now);
    const bool dn = press(Button::Down, true, now);
    const bool ent = press(Button::Enter, false, now);

    const uint32_t al = ctl_.alarms();
    if (al & ~seenAlarms_) {   // a new alarm: show it
        mode_ = Mode::Status;
        page_ = P_ALARM;
        dirty_ = true;
    }
    seenAlarms_ = al;

    switch (mode_) {
        case Mode::Status:
            if (up) page_ = (page_ + P_COUNT - 1) % P_COUNT;
            if (dn) page_ = (page_ + 1) % P_COUNT;
            if (ent) {
                mode_ = Mode::Menu;
                menu_ = 0;
                item_ = 0;
            }
            break;
        case Mode::Menu: {
            const int n = menuLength();
            if (up) item_ = (item_ + n - 1) % n;
            if (dn) item_ = (item_ + 1) % n;
            if (ent) select();
            break;
        }
        case Mode::Edit:
            if (up) adjust(+1);
            if (dn) adjust(-1);
            if (ent) commit();
            break;
    }
    if (mode_ != Mode::Status && now - lastKey_ > kMenuTimeout) {   // an unsaved edit is dropped
        mode_ = Mode::Status;
        page_ = P_TEMP;
        dirty_ = true;
    }
    if (dirty_ || now - lastDraw_ >= kRefresh) draw(now);
}

const char* Ui::itemName(int id) const {
    switch (id) {
        case I_FEED: return ctl_.feeding() ? "Stop feeding" : "Feed mode";
        case I_HEATER: return "Heater >";
        case I_SETPOINT: return "Temp setpoint";
        case I_KP: return "Kp (%/C)";
        case I_KI: return "Ki (%/C s)";
        case I_PERIOD: return "Control period";
        case I_AUTOTUNE: return "Kp autotune";
        case I_ONE_PROBE: return "1-probe start";
        case I_RESET_INT: return "Reset integral";
        case I_PUMP: return "Return pump";
        case I_GYRES: return "Gyres >";
        case I_ATO_TIMEOUT: return "ATO max run";
        case I_OUTLET: return "Outlet";
        case I_SKIM_FLOAT: return "Skimmer float";
        case I_NEW_ROLL: return "New roll";
        case I_CLEAR: return "Clear alarms";
        case I_GYRE_MODE: return "Gyre mode";
        case I_GYRE_A: return "Gyre A %";
        case I_GYRE_B: return "Gyre B %";
        case I_GYRE_RAMP: return "Ramp time";
        case I_GYRE_HOLD: return "Hold time";
        case I_GYRE_PAUSE: return "Pause time";
        case I_GYRE_OVERLAP: return "Overlap";
        case I_GYRE_MIN: return "Low %";
        default: return "Back";
    }
}

void Ui::select() {
    const int id = itemId(item_);
    switch (id) {
        case I_FEED:
            if (ctl_.feeding()) ctl_.stopFeed();
            else ctl_.startFeed();
            mode_ = Mode::Status;
            page_ = P_TEMP;
            return;
        case I_NEW_ROLL:
            ctl_.newRoll();
            mode_ = Mode::Status;
            page_ = P_ROLLER;
            return;
        case I_CLEAR:
            ctl_.clearAlarms();
            mode_ = Mode::Status;
            page_ = P_ALARM;
            return;
        case I_BACK:
            mode_ = Mode::Status;
            return;
        case I_GYRES:
            menu_ = 1;
            item_ = 0;
            return;
        case I_GYRE_BACK:
            menu_ = 0;
            item_ = 3;   // back on "Gyres >"
            return;
        case I_HEATER:
            menu_ = 2;
            item_ = 0;
            return;
        case I_HEAT_BACK:
            menu_ = 0;
            item_ = 1;   // back on "Heater >"
            return;
        case I_RESET_INT:
            ctl_.resetHeatIntegral();
            mode_ = Mode::Status;
            page_ = P_HEAT;
            return;
        case I_KP: edit_ = s_.heaterKp; break;
        case I_KI: edit_ = s_.heaterKi; break;
        case I_PERIOD: edit_ = s_.ctrlPeriodS; break;
        case I_AUTOTUNE: edit_ = s_.heaterAutotune ? 1.0f : 0.0f; break;
        case I_ONE_PROBE: edit_ = s_.oneProbeStart ? 1.0f : 0.0f; break;
        case I_SETPOINT: edit_ = s_.setpoint; break;
        case I_PUMP: edit_ = s_.pumpPct; break;
        case I_ATO_TIMEOUT: edit_ = s_.atoMaxRunS; break;
        case I_OUTLET: edit_ = s_.outletOn ? 1.0f : 0.0f; break;
        case I_SKIM_FLOAT: edit_ = s_.skimmerFloat ? 1.0f : 0.0f; break;
        case I_GYRE_MODE: edit_ = s_.gyreMode; break;
        case I_GYRE_A: edit_ = s_.gyreAPct; break;
        case I_GYRE_B: edit_ = s_.gyreBPct; break;
        case I_GYRE_RAMP: edit_ = s_.gyreRampS; break;
        case I_GYRE_HOLD: edit_ = s_.gyreHoldS; break;
        case I_GYRE_PAUSE: edit_ = s_.gyrePauseS; break;
        case I_GYRE_OVERLAP:   // the overlap of the mode in use
            edit_ = s_.gyreMode == static_cast<uint8_t>(GyreMode::Pulse) ? s_.pulseOverlapPct : s_.gyreOverlapPct;
            break;
        case I_GYRE_MIN: edit_ = s_.gyreMinPct; break;
    }
    mode_ = Mode::Edit;
}

void Ui::adjust(int dir) {
    const int id = itemId(item_);
    if (id == I_SETPOINT) {
        edit_ += 0.1f * dir;
        if (edit_ < 20.0f) edit_ = 20.0f;
        if (edit_ > 30.0f) edit_ = 30.0f;
        edit_ = static_cast<float>(static_cast<int>(edit_ * 10.0f + 0.5f)) / 10.0f;
    } else if (id == I_KP) {
        edit_ = clampf(static_cast<float>(static_cast<int>(edit_ + 0.5f) + dir), 1.0f, 200.0f);
    } else if (id == I_KI) {   // 0.001 steps
        edit_ = clampf(static_cast<float>(static_cast<int>(edit_ * 1000.0f + 0.5f) + dir) / 1000.0f, 0.0f, 0.5f);
    } else if (id == I_PERIOD) {
        edit_ = clampf(edit_ + 15.0f * dir, 15.0f, 300.0f);
    } else if (isOnOff(id)) {
        edit_ = edit_ > 0.5f ? 0.0f : 1.0f;
    } else if (id == I_GYRE_MODE) {
        const int n = static_cast<int>(GyreMode::Count);
        edit_ = static_cast<float>((static_cast<int>(edit_) + dir + n) % n);
    } else if (isSeconds(id)) {
        // 1 s steps up to 10 s, 5 s up to 60 s, then 30 s; gyre times 0 to 600 s, ATO 10 s to 30 min
        const int v = static_cast<int>(edit_);
        const int step = (dir > 0 ? v >= 60 : v > 60) ? 30 : (dir > 0 ? v >= 10 : v > 10) ? 5 : 1;
        const int lo = id == I_ATO_TIMEOUT ? 10 : 0, hi = id == I_ATO_TIMEOUT ? 1800 : 600;
        int next = v + step * dir;
        if (next < lo) next = lo;
        if (next > hi) next = hi;
        edit_ = static_cast<float>(next);
    } else {   // percentages
        edit_ += 5.0f * dir;
        if (edit_ < 0.0f) edit_ = 0.0f;
        if (edit_ > 100.0f) edit_ = 100.0f;
    }
}

void Ui::commit() {
    const auto u8 = [this] { return static_cast<uint8_t>(edit_); };
    const auto u16 = [this] { return static_cast<uint16_t>(edit_); };
    switch (itemId(item_)) {
        case I_SETPOINT: s_.setpoint = edit_; break;
        case I_KP: s_.heaterKp = edit_; break;
        case I_KI: s_.heaterKi = edit_; break;
        case I_PERIOD: s_.ctrlPeriodS = u16(); break;
        case I_AUTOTUNE: s_.heaterAutotune = edit_ > 0.5f; break;
        case I_ONE_PROBE: s_.oneProbeStart = edit_ > 0.5f; break;
        case I_PUMP: s_.pumpPct = u8(); break;
        case I_ATO_TIMEOUT: s_.atoMaxRunS = u16(); break;
        case I_OUTLET: s_.outletOn = edit_ > 0.5f; break;
        case I_SKIM_FLOAT: s_.skimmerFloat = edit_ > 0.5f; break;
        case I_GYRE_MODE: s_.gyreMode = u8(); break;
        case I_GYRE_A: s_.gyreAPct = u8(); break;
        case I_GYRE_B: s_.gyreBPct = u8(); break;
        case I_GYRE_RAMP: s_.gyreRampS = u16(); break;
        case I_GYRE_HOLD: s_.gyreHoldS = u16(); break;
        case I_GYRE_PAUSE: s_.gyrePauseS = u16(); break;
        case I_GYRE_OVERLAP:
            (s_.gyreMode == static_cast<uint8_t>(GyreMode::Pulse) ? s_.pulseOverlapPct : s_.gyreOverlapPct) = u8();
            break;
        case I_GYRE_MIN: s_.gyreMinPct = u8(); break;
    }
    hal_.saveSettings(s_);
    mode_ = Mode::Menu;
}

void Ui::statusPage(uint32_t now, char* a, char* b) {
    const Readings& r = ctl_.readings();
    char t1[5], t2[5], t3[5], w[5];
    if (ctl_.feeding() && page_ != P_ALARM) {
        const uint32_t s = ctl_.feedRemainingS();
        snprintf(a, 17, "FEED MODE");
        snprintf(b, 17, "%2u:%02u left", static_cast<unsigned>(s / 60), static_cast<unsigned>(s % 60));
        return;
    }
    switch (page_) {
        case P_TEMP:
            temp(t1, r.t1);
            temp(t2, r.t2);
            temp(t3, r.tAir);
            snprintf(a, 17, "T1 %s T2 %s", t1, t2);
            if (r.heatStopped) snprintf(b, 17, "Air %s STOPPED", t3);
            else snprintf(b, 17, "Air%s Duty%3.0f%%", t3, r.heatDuty);
            break;
        case P_HEAT:
            if (r.heatStopped) snprintf(a, 17, "Heat STOPPED");
            else if (r.relayMode) snprintf(a, 17, "Relay mode %s", r.heatMaster ? "ON" : "off");
            else snprintf(a, 17, "Duty%4.0f%% SSR%c%c", r.heatDuty, r.heat1 ? '1' : '-', r.heat2 ? '2' : '-');
            snprintf(b, 17, "Kp%5.1f I%5.1f%%", s_.heaterKp, r.heatIntegralPct);
            break;
        case P_PUMP:
            watts(w, r.watts[0]);
            snprintf(a, 17, "Return %3u%% %4u", r.pct[0], static_cast<unsigned>(r.rpm[0]));
            snprintf(b, 17, "Flow %4.1f  %s", r.flow, w);
            break;
        case P_WAVE: {
            const GyreMode m = static_cast<GyreMode>(s_.gyreMode);
            snprintf(a, 17, "Gyres %s", gyreModeName(m));
            if (m == GyreMode::Constant) snprintf(b, 17, "A %u%%  B %u%%", s_.gyreAPct, s_.gyreBPct);
            else snprintf(b, 17, "A %-5s B %s", gyrePhaseName(r.gyrePhase[0]), gyrePhaseName(r.gyrePhase[1]));
            break;
        }
        case P_GYRE:
            watts(w, r.watts[1]);
            snprintf(a, 17, "A %3u%% %4u %s", r.pct[1], static_cast<unsigned>(r.rpm[1]), w);
            watts(w, r.watts[2]);
            snprintf(b, 17, "B %3u%% %4u %s", r.pct[2], static_cast<unsigned>(r.rpm[2]), w);
            break;
        case P_LEVEL:
            if (ctl_.atoLocked()) snprintf(a, 17, "ATO LOCKED OUT");
            else if (r.atoRunning) snprintf(a, 17, "ATO filling %3us", static_cast<unsigned>(r.atoRunS));
            else snprintf(a, 17, "ATO idle  lvl %s", r.atoMinWet ? "OK" : "lo");
            if (!s_.skimmerFloat) snprintf(b, 17, "Skim float off");
            else snprintf(b, 17, "Skim float %s", r.skimmerHigh ? "HIGH" : "OK");
            break;
        case P_ROLLER:
            if (r.rollerRunning) snprintf(a, 17, "Roller advancing");
            else snprintf(a, 17, "Roller idle %4u", static_cast<unsigned>(r.rollerAdvances % 10000));
            if (s_.rollLengthM) snprintf(b, 17, "Roll %4.1fm left", ctl_.rollLeftM());
            else snprintf(b, 17, "Used %6.1f m", s_.rollUsedMm / 1000.0f);
            break;
        case P_POWER:
            if (r.skimmerHigh) snprintf(a, 17, "Skimmer CUT");
            else if (r.skimmerOn) snprintf(a, 17, "Skimmer ON");
            else snprintf(a, 17, "Skimmer off %3us", static_cast<unsigned>(r.skimmerWaitS));
            snprintf(b, 17, "Outlet %s", r.outletOn ? "ON" : "off");
            break;
        default: {
            const uint32_t al = ctl_.alarms();
            const int n = popcount(al);
            if (!n) {
                snprintf(a, 17, "PickleReef V2");
                snprintf(b, 17, "All OK");
                break;
            }
            const int show = static_cast<int>((now / 2000) % n);   // cycle through them
            int i = 0;
            uint32_t bit = 1;
            for (; bit; bit <<= 1) {
                if ((al & bit) && i++ == show) break;
            }
            snprintf(a, 17, "%d/%d %s", show + 1, n, alarmText(bit));
            snprintf(b, 17, "%s", ctl_.alarmDetail(bit));
        }
    }
}

void Ui::draw(uint32_t now) {
    char a[17] = "", b[17] = "", lines[2][17];
    switch (mode_) {
        case Mode::Status: statusPage(now, a, b); break;
        case Mode::Menu:
            snprintf(a, 17, ">%s", itemName(itemId(item_)));
            snprintf(b, 17, " %s", itemName(itemId((item_ + 1) % menuLength())));
            break;
        case Mode::Edit: {
            const int id = itemId(item_);
            snprintf(a, 17, "%s", itemName(id));
            if (id == I_SETPOINT) snprintf(b, 17, "  < %4.1f C >", edit_);
            else if (id == I_KP) snprintf(b, 17, "  < %5.1f >", edit_);
            else if (id == I_KI) snprintf(b, 17, "  < %5.3f >", edit_);
            else if (id == I_PERIOD) snprintf(b, 17, "  < %4d s >", static_cast<int>(edit_));
            else if (id == I_GYRE_MODE) snprintf(b, 17, "< %s >", gyreModeName(static_cast<GyreMode>(static_cast<int>(edit_))));
            else if (isSeconds(id)) snprintf(b, 17, "  < %4d s >", static_cast<int>(edit_));
            else if (isOnOff(id)) snprintf(b, 17, "  < %s >", edit_ > 0.5f ? "ON" : "off");
            else snprintf(b, 17, "  < %3d %% >", static_cast<int>(edit_));
            break;
        }
    }
    row(lines[0], a);
    row(lines[1], b);
    for (uint8_t i = 0; i < 2; ++i) {
        if (memcmp(lines[i], shown_[i], 16) != 0) {   // only send rows that changed
            memcpy(shown_[i], lines[i], 17);
            hal_.lcd(i, lines[i]);
        }
    }
    dirty_ = false;
    lastDraw_ = now;
}

}  // namespace reef
