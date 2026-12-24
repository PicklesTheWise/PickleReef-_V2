#include "ui.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gyre.h"
#include "logo.h"

namespace reef {

namespace {
constexpr uint32_t kMenuTimeout = 30000;   // idle in a list or an edit: back to Home
constexpr uint32_t kRefresh = 250;         // redraw at least this often (live values, the splash bar, alarm flash)

enum Item {
    I_FEED, I_SETPOINT, I_PUMP, I_ATO_TIMEOUT, I_OUTLET, I_SKIM_FLOAT, I_NEW_ROLL, I_CLEAR, I_BACK,
    I_GYRE_MODE, I_GYRE_A, I_GYRE_B, I_GYRE_RAMP, I_GYRE_HOLD, I_GYRE_PAUSE, I_GYRE_OVERLAP, I_GYRE_MIN,
    I_KP, I_KI, I_PERIOD, I_AUTOTUNE, I_ONE_PROBE, I_RESET_INT, I_ATO_REFILL, I_RODI_SIZE, I_ATO_FLOW, I_ROLL_LEN,
    I_ROLL_FULL, I_ROLL_CORE, I_SKIM_DELAY,
    I_HEAT_EN, I_PUMP_EN, I_GYRES_EN, I_ATO_EN, I_SKIM_EN, I_ROLLER_EN   // on / off switches
};

// The status pages, in knob order, each with the settings a push on it opens
enum Page { P_HOME, P_TEMP, P_PUMP, P_WAVES, P_LEVEL, P_ROLLER, P_ALARM, P_COUNT };
const uint8_t kHomeItems[] = {I_FEED, I_OUTLET, I_CLEAR, I_BACK};
const uint8_t kTempItems[] = {I_HEAT_EN, I_SETPOINT, I_KP, I_KI, I_PERIOD, I_AUTOTUNE, I_ONE_PROBE, I_RESET_INT, I_BACK};
const uint8_t kPumpItems[] = {I_PUMP_EN, I_PUMP, I_FEED, I_BACK};
const uint8_t kWaveItems[] = {I_GYRES_EN,  I_GYRE_MODE,  I_GYRE_A,       I_GYRE_B,   I_GYRE_RAMP,
                              I_GYRE_HOLD, I_GYRE_PAUSE, I_GYRE_OVERLAP, I_GYRE_MIN, I_BACK};
const uint8_t kLevelItems[] = {I_ATO_EN,  I_ATO_REFILL, I_ATO_TIMEOUT, I_RODI_SIZE,  I_ATO_FLOW,
                               I_SKIM_EN, I_SKIM_FLOAT, I_SKIM_DELAY,  I_BACK};
const uint8_t kRollerItems[] = {I_ROLLER_EN, I_NEW_ROLL, I_ROLL_LEN, I_ROLL_FULL, I_ROLL_CORE, I_BACK};
// Alarms: the consumable resets are listed only while their alarm is up (see Ui::itemId), and a reset clears it
const uint8_t kAlarmItems[] = {I_CLEAR, I_NEW_ROLL, I_ATO_REFILL, I_BACK};
constexpr uint32_t kRollAlarms = ALM_ROLLER | ALM_ROLL_LOW, kRodiAlarms = ALM_RODI_LOW | ALM_ATO_TIMEOUT;
struct PageDef {
    const char* title;
    const uint8_t* items;
    int count;
};
const PageDef kPages[P_COUNT] = {
    {"HOME", kHomeItems, sizeof kHomeItems},         {"TEMPERATURE", kTempItems, sizeof kTempItems},
    {"RETURN PUMP", kPumpItems, sizeof kPumpItems},  {"WAVES", kWaveItems, sizeof kWaveItems},
    {"LEVEL", kLevelItems, sizeof kLevelItems},      {"ROLLER", kRollerItems, sizeof kRollerItems},
    {"ALARMS", kAlarmItems, sizeof kAlarmItems},
};

bool isSeconds(int id) {
    return id == I_GYRE_RAMP || id == I_GYRE_HOLD || id == I_GYRE_PAUSE || id == I_ATO_TIMEOUT || id == I_SKIM_DELAY;
}
bool isOnOff(int id) {
    return id == I_OUTLET || id == I_SKIM_FLOAT || id == I_AUTOTUNE || id == I_ONE_PROBE || id == I_HEAT_EN ||
           id == I_PUMP_EN || id == I_GYRES_EN || id == I_ATO_EN || id == I_SKIM_EN || id == I_ROLLER_EN;
}
// switching these off asks first: a stopped return pump or cold heaters put livestock at risk
bool needsConfirm(int id) { return id == I_PUMP_EN || id == I_HEAT_EN; }
bool isPercent(int id) {
    return id == I_PUMP || id == I_GYRE_A || id == I_GYRE_B || id == I_GYRE_OVERLAP || id == I_GYRE_MIN;
}

float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

int popcount(uint32_t v) {
    int n = 0;
    for (; v; v &= v - 1) ++n;
    return n;
}

int wrap(int v, int n) { return ((v % n) + n) % n; }

// ---- drawing. Fonts: small 5x7 (labels, header), body 6x10 (rows), titles helvB10 / helvB12, big digits
// logisoso22 (numbers only). Thin int wrappers: U8g2's coordinates are 8-bit on a screen this size.
const uint8_t* const kSmall = u8g2_font_5x7_tf;
const uint8_t* const kTiny = u8g2_font_4x6_tf;   // graph axis labels
const uint8_t* const kBody = u8g2_font_6x10_tf;
const uint8_t* const kTitle = u8g2_font_helvB10_tf;
const uint8_t* const kName = u8g2_font_helvB12_tf;
const uint8_t* const kBig = u8g2_font_logisoso22_tn;
using U = u8g2_uint_t;

void color(u8g2_t* g, int c) { u8g2_SetDrawColor(g, static_cast<uint8_t>(c)); }
void font(u8g2_t* g, const uint8_t* f) { u8g2_SetFont(g, f); }
void box(u8g2_t* g, int x, int y, int w, int h) { u8g2_DrawBox(g, U(x), U(y), U(w), U(h)); }
void frame(u8g2_t* g, int x, int y, int w, int h) { u8g2_DrawFrame(g, U(x), U(y), U(w), U(h)); }
void hline(u8g2_t* g, int x, int y, int w) { u8g2_DrawHLine(g, U(x), U(y), U(w)); }
void vline(u8g2_t* g, int x, int y, int h) { u8g2_DrawVLine(g, U(x), U(y), U(h)); }
void line(u8g2_t* g, int x0, int y0, int x1, int y1) { u8g2_DrawLine(g, U(x0), U(y0), U(x1), U(y1)); }
void pixel(u8g2_t* g, int x, int y) { u8g2_DrawPixel(g, U(x), U(y)); }
void circle(u8g2_t* g, int x, int y, int r, uint8_t parts = U8G2_DRAW_ALL) { u8g2_DrawCircle(g, U(x), U(y), U(r), parts); }
void disc(u8g2_t* g, int x, int y, int r) { u8g2_DrawDisc(g, U(x), U(y), U(r), U8G2_DRAW_ALL); }
void tri(u8g2_t* g, int x0, int y0, int x1, int y1, int x2, int y2) {
    u8g2_DrawTriangle(g, static_cast<int16_t>(x0), static_cast<int16_t>(y0), static_cast<int16_t>(x1),
                      static_cast<int16_t>(y1), static_cast<int16_t>(x2), static_cast<int16_t>(y2));
}
int width(u8g2_t* g, const char* s) { return u8g2_GetStrWidth(g, s); }
void left(u8g2_t* g, int x, int y, const char* s) { u8g2_DrawStr(g, U(x), U(y), s); }
void right(u8g2_t* g, int xr, int y, const char* s) { left(g, xr - width(g, s), y, s); }
void centre(u8g2_t* g, int y, const char* s, int x0 = 0, int x1 = kScreenW) { left(g, x0 + (x1 - x0 - width(g, s)) / 2, y, s); }

// The header band (rows 0-9): a title on the left in the small font, a rule under it; inverted = a solid bar.
void header(u8g2_t* g, const char* title, bool inverted, const char* rightText = nullptr) {
    font(g, kSmall);
    if (inverted) {
        box(g, 0, 0, kScreenW, 10);
        color(g, 0);
    }
    left(g, inverted ? 2 : 0, 8, title);
    if (rightText) right(g, kScreenW - (inverted ? 2 : 0), 8, rightText);
    color(g, 1);
    if (!inverted) hline(g, 0, 10, kScreenW);
}

// one body-font row, dark on a light bar when bad (so a problem stands out from across the room)
void statusRow(u8g2_t* g, int x, int x1, int base, const char* s, bool bad) {
    font(g, kBody);
    if (bad) {
        box(g, x - 1, base - 8, x1 - x + 1, 10);
        color(g, 0);
    }
    left(g, x, base, s);
    color(g, 1);
}

// a horizontal bar: outline, filled to frac
void bar(u8g2_t* g, int x, int y, int w, int h, float frac) {
    frac = clampf(frac, 0.0f, 1.0f);
    frame(g, x, y, w, h);
    const int fill = static_cast<int>((w - 4) * frac + 0.5f);
    if (fill > 0) box(g, x + 2, y + 2, fill, h - 4);
}

// One segment of a dotted polyline: every other pixel along the path (Bresenham), so steep and flat parts look the
// same. The count carries on from segment to segment; the first pixel is skipped as the last segment drew it.
void dottedSegment(u8g2_t* g, int x0, int y0, int x1, int y1, int& count, bool first) {
    const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (bool start = true;; start = false) {
        if (!start || first) {
            if (count % 2 == 0) pixel(g, x0, y0);
            ++count;
        }
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * err;
        if (e2 >= dy) err += dy, x0 += sx;
        if (e2 <= dx) err += dx, y0 += sy;
    }
}

void dashedH(u8g2_t* g, int x0, int x1, int y, int on, int off) {
    for (int x = x0; x <= x1; ++x)
        if ((x - x0) % (on + off) < on) pixel(g, x, y);
}

void watts(char* out, int n, float w) {
    if (std::isnan(w)) snprintf(out, n, "-- W");
    else snprintf(out, n, "%.0f W", w);
}
}  // namespace

void Ui::begin() {
    lastKey_ = splashStart_ = hal_.millis();
    splash_ = true;
    dirty_ = true;
}

bool Ui::pushed(uint32_t now) {
    const bool down = hal_.menuPressed();
    const bool fire = down && !held_;
    held_ = down;
    if (fire) {
        lastKey_ = now;
        dirty_ = true;
    }
    return fire;
}

bool Ui::listed(int id) const {
    if (page_ != P_ALARM) return true;
    if (id == I_NEW_ROLL) return (ctl_.alarms() & kRollAlarms) != 0;
    if (id == I_ATO_REFILL) return (ctl_.alarms() & kRodiAlarms) != 0;
    return true;
}

int Ui::itemId(int index) const {
    const PageDef& p = kPages[page_];
    for (int i = 0; i < p.count; ++i)
        if (listed(p.items[i]) && index-- == 0) return p.items[i];
    return I_BACK;
}

int Ui::menuLength() const {
    const PageDef& p = kPages[page_];
    int n = 0;
    for (int i = 0; i < p.count; ++i) n += listed(p.items[i]);
    return n;
}
const char* Ui::pageTitle() const { return kPages[page_].title; }
const char* Ui::selectedItem() const { return mode_ == Mode::Menu ? itemName(itemId(item_)) : ""; }

void Ui::tick() {
    const uint32_t now = hal_.millis();
    const Readings& r = ctl_.readings();
    temp_.sample(now, r.tControl, r.heatDuty);

    int turn = hal_.menuTurn();   // + = clockwise
    if (turn) {
        lastKey_ = now;
        dirty_ = true;
    }
    bool ent = pushed(now);

    if (splash_) {   // the logo while everything starts; a turn or push skips it (and is used up doing so)
        if (!turn && !ent && now - splashStart_ < kSplashMs) {
            if (dirty_ || now - lastDraw_ >= kRefresh) draw(now);
            return;
        }
        splash_ = false;
        dirty_ = true;
        turn = 0;
        ent = false;
    }

    const uint32_t al = ctl_.alarms();
    if (al & ~seenAlarms_) {   // a new alarm (or one already there at the end of the splash): show it
        if (page_ != P_ALARM && !back_.valid) back_ = {true, mode_, page_, item_, edit_};
        mode_ = Mode::Status;
        page_ = P_ALARM;
        dirty_ = true;
    }
    seenAlarms_ = al;

    switch (mode_) {
        case Mode::Status:
            if (turn) back_.valid = false;   // turned off the Alarms page: wherever that leads is where they are
            page_ = wrap(page_ + turn, P_COUNT);
            if (ent) {   // this page's settings
                mode_ = Mode::Menu;
                item_ = 0;
            }
            break;
        case Mode::Menu:
            if (item_ >= menuLength()) item_ = menuLength() - 1;   // an alarm's reset left the list as it cleared
            item_ = wrap(item_ + turn, menuLength());
            if (ent) select();
            break;
        case Mode::Edit:
            for (int i = turn; i > 0; --i) adjust(+1);   // one step per detent, so spinning moves faster
            for (int i = turn; i < 0; ++i) adjust(-1);
            if (ent) commit();
            break;
        case Mode::Confirm:   // clockwise = Yes, anticlockwise = No; a push acts on the one selected
            if (turn) confirmYes_ = turn > 0;
            if (ent) {
                if (confirmYes_) {
                    if (itemId(item_) == I_PUMP_EN) s_.pumpEnabled = false;
                    else s_.heatersEnabled = false;
                    hal_.saveSettings(s_);
                }
                mode_ = Mode::Menu;
            }
            break;
    }
    if (mode_ != Mode::Status && now - lastKey_ > kMenuTimeout) {   // an unsaved edit is dropped
        back_.valid = false;
        mode_ = Mode::Status;
        page_ = P_HOME;
        dirty_ = true;
    }
    if (dirty_ || now - lastDraw_ >= kRefresh) draw(now);
}

const char* Ui::itemName(int id) const {
    switch (id) {
        case I_FEED: return ctl_.feeding() ? "Stop feeding" : "Feed mode";
        case I_SETPOINT: return "Temp setpoint";
        case I_KP: return "Kp (%/C)";
        case I_KI: return "Ki (%/C s)";
        case I_PERIOD: return "Control period";
        case I_AUTOTUNE: return "Kp autotune";
        case I_ONE_PROBE: return "1-probe start";
        case I_RESET_INT: return "Reset integral";
        case I_PUMP: return "Pump speed";
        case I_ATO_TIMEOUT: return "ATO max run";
        case I_OUTLET: return "Outlet";
        case I_SKIM_FLOAT: return "Skimmer float";
        case I_SKIM_DELAY: return "Skimmer delay";
        case I_HEAT_EN: return "Heaters";
        case I_PUMP_EN: return "Return pump";
        case I_GYRES_EN: return "Gyres";
        case I_ATO_EN: return "ATO";
        case I_SKIM_EN: return "Skimmer";
        case I_ROLLER_EN: return "Roller";
        case I_NEW_ROLL: return "New roll";
        case I_ATO_REFILL: return "RO/DI refill";
        case I_RODI_SIZE: return "RO/DI size";
        case I_ATO_FLOW: return "ATO flow";
        case I_ROLL_LEN: return "Roll length";
        case I_ROLL_FULL: return "New roll dia";
        case I_ROLL_CORE: return "Core dia";
        case I_CLEAR: return "Clear alarms";
        case I_GYRE_MODE: return "Gyre mode";
        case I_GYRE_A: return "Gyre A";
        case I_GYRE_B: return "Gyre B";
        case I_GYRE_RAMP: return "Ramp time";
        case I_GYRE_HOLD: return "Hold time";
        case I_GYRE_PAUSE: return "Pause time";
        case I_GYRE_OVERLAP: return "Overlap";
        case I_GYRE_MIN: return "Low level";
        default: return "Back";
    }
}

float Ui::current(int id) const {
    switch (id) {
        case I_KP: return s_.heaterKp;
        case I_KI: return s_.heaterKi;
        case I_PERIOD: return s_.ctrlPeriodS;
        case I_AUTOTUNE: return s_.heaterAutotune ? 1.0f : 0.0f;
        case I_ONE_PROBE: return s_.oneProbeStart ? 1.0f : 0.0f;
        case I_SETPOINT: return s_.setpoint;
        case I_PUMP: return s_.pumpPct;
        case I_ATO_TIMEOUT: return s_.atoMaxRunS;
        case I_OUTLET: return s_.outletOn ? 1.0f : 0.0f;
        case I_SKIM_FLOAT: return s_.skimmerFloat ? 1.0f : 0.0f;
        case I_SKIM_DELAY: return s_.skimmerDelayS;
        case I_HEAT_EN: return s_.heatersEnabled ? 1.0f : 0.0f;
        case I_PUMP_EN: return s_.pumpEnabled ? 1.0f : 0.0f;
        case I_GYRES_EN: return s_.gyresEnabled ? 1.0f : 0.0f;
        case I_ATO_EN: return s_.atoEnabled ? 1.0f : 0.0f;
        case I_SKIM_EN: return s_.skimmerEnabled ? 1.0f : 0.0f;
        case I_ROLLER_EN: return s_.rollerEnabled ? 1.0f : 0.0f;
        case I_GYRE_MODE: return s_.gyreMode;
        case I_GYRE_A: return s_.gyreAPct;
        case I_GYRE_B: return s_.gyreBPct;
        case I_GYRE_RAMP: return s_.gyreRampS;
        case I_GYRE_HOLD: return s_.gyreHoldS;
        case I_GYRE_PAUSE: return s_.gyrePauseS;
        case I_GYRE_OVERLAP:   // the overlap of the mode in use
            return s_.gyreMode == static_cast<uint8_t>(GyreMode::Pulse) ? s_.pulseOverlapPct : s_.gyreOverlapPct;
        case I_GYRE_MIN: return s_.gyreMinPct;
        case I_NEW_ROLL: return s_.rollLengthM ? ctl_.rollLeftM() : NAN;   // what's left, beside the reset
        case I_ATO_REFILL: return ctl_.rodiLeftL();
        case I_RODI_SIZE: return s_.atoReservoirL;
        case I_ATO_FLOW: return s_.atoFlowMlMin;
        case I_ROLL_LEN: return s_.rollLengthM;
        case I_ROLL_FULL: return s_.rollFullMm;
        case I_ROLL_CORE: return s_.rollCoreMm;
        default: return 0;
    }
}

bool Ui::valueText(int id, float v, char* out, int n) const {
    if (id == I_NEW_ROLL || id == I_ATO_REFILL) {
        if (std::isnan(v)) return false;
        snprintf(out, n, id == I_NEW_ROLL ? "%.1f m" : "%.1f L", v);
    } else if ((id == I_RODI_SIZE || id == I_ROLL_LEN) && v < 0.5f) snprintf(out, n, "off");
    else if (id == I_RODI_SIZE) snprintf(out, n, "%d L", static_cast<int>(v));
    else if (id == I_ROLL_LEN) snprintf(out, n, "%d m", static_cast<int>(v));
    else if (id == I_ATO_FLOW) snprintf(out, n, "%dmL/m", static_cast<int>(v));
    else if (id == I_ROLL_FULL || id == I_ROLL_CORE) snprintf(out, n, "%d mm", static_cast<int>(v));
    else if (id == I_SETPOINT) snprintf(out, n, "%.1f\xb0" "C", v);
    else if (id == I_KP) snprintf(out, n, "%.1f", v);
    else if (id == I_KI) snprintf(out, n, "%.3f", v);
    else if (id == I_PERIOD || isSeconds(id)) snprintf(out, n, "%d s", static_cast<int>(v));
    else if (isOnOff(id)) snprintf(out, n, "%s", v > 0.5f ? "ON" : "off");
    else if (id == I_GYRE_MODE) snprintf(out, n, "%s", gyreModeName(static_cast<GyreMode>(static_cast<int>(v))));
    else if (isPercent(id)) snprintf(out, n, "%d%%", static_cast<int>(v));
    else return false;
    return true;
}

void Ui::alarmDone() {
    mode_ = Mode::Status;
    if (page_ != P_ALARM || !back_.valid) return;   // a reset from its own page (Level, Roller) stays there
    mode_ = back_.mode;
    page_ = back_.page;
    item_ = back_.item;
    edit_ = back_.edit;
    back_.valid = false;
    seenAlarms_ = ctl_.alarms();   // what's left was already shown
}

void Ui::select() {
    const int id = itemId(item_);
    switch (id) {   // actions finish back on the page they were opened from
        case I_FEED:
            if (ctl_.feeding()) ctl_.stopFeed();
            else ctl_.startFeed();
            mode_ = Mode::Status;
            return;
        case I_NEW_ROLL: ctl_.newRoll(); alarmDone(); return;
        case I_ATO_REFILL: ctl_.atoRefilled(); alarmDone(); return;
        case I_CLEAR: ctl_.clearAlarms(); alarmDone(); return;
        case I_RESET_INT: ctl_.resetHeatIntegral(); mode_ = Mode::Status; return;
        case I_BACK: mode_ = Mode::Status; return;
        default:
            edit_ = current(id);
            mode_ = Mode::Edit;
    }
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
    } else if (id == I_RODI_SIZE) {   // litres, 0 = off: 1 L steps to 50, then 5
        const int step = (dir > 0 ? edit_ >= 50 : edit_ > 50) ? 5 : 1;
        edit_ = clampf(edit_ + static_cast<float>(step * dir), 0.0f, 200.0f);
    } else if (id == I_ATO_FLOW) {    // mL/min: 10 steps to 1000, then 50
        const int step = (dir > 0 ? edit_ >= 1000 : edit_ > 1000) ? 50 : 10;
        edit_ = clampf(edit_ + static_cast<float>(step * dir), 50.0f, 5000.0f);
    } else if (id == I_ROLL_FULL || id == I_ROLL_CORE) {   // mm; a new roll is never smaller than its core
        const float lo = id == I_ROLL_FULL ? s_.rollCoreMm : 10.0f, hi = id == I_ROLL_FULL ? 300.0f : s_.rollFullMm;
        edit_ = clampf(edit_ + static_cast<float>(dir), lo, hi);
    } else if (id == I_ROLL_LEN) {    // metres, 0 = don't track
        edit_ = clampf(edit_ + static_cast<float>(dir), 0.0f, 100.0f);
    } else if (id == I_GYRE_MODE) {
        const int n = static_cast<int>(GyreMode::Count);
        edit_ = static_cast<float>((static_cast<int>(edit_) + dir + n) % n);
    } else if (isSeconds(id)) {
        // 1 s steps up to 10 s, 5 s up to 60 s, then 30 s; gyre times 0 to 600 s, ATO 10 s to 30 min, skimmer
        // restart delay 0 to 30 min
        const int v = static_cast<int>(edit_);
        const int step = (dir > 0 ? v >= 60 : v > 60) ? 30 : (dir > 0 ? v >= 10 : v > 10) ? 5 : 1;
        const int lo = id == I_ATO_TIMEOUT ? 10 : 0, hi = id == I_ATO_TIMEOUT || id == I_SKIM_DELAY ? 1800 : 600;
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
    const int id = itemId(item_);
    if (needsConfirm(id) && edit_ < 0.5f && current(id) > 0.5f) {   // turning it off: ask first, "No" selected
        mode_ = Mode::Confirm;
        confirmYes_ = false;
        return;
    }
    switch (id) {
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
        case I_SKIM_DELAY: s_.skimmerDelayS = u16(); break;
        case I_HEAT_EN: s_.heatersEnabled = edit_ > 0.5f; break;
        case I_PUMP_EN: s_.pumpEnabled = edit_ > 0.5f; break;
        case I_GYRES_EN: s_.gyresEnabled = edit_ > 0.5f; break;
        case I_ATO_EN: s_.atoEnabled = edit_ > 0.5f; break;
        case I_SKIM_EN: s_.skimmerEnabled = edit_ > 0.5f; break;
        case I_ROLLER_EN: s_.rollerEnabled = edit_ > 0.5f; break;
        case I_RODI_SIZE: s_.atoReservoirL = u16(); break;
        case I_ATO_FLOW: s_.atoFlowMlMin = u16(); break;
        case I_ROLL_LEN: s_.rollLengthM = u16(); break;
        case I_ROLL_FULL: s_.rollFullMm = u16(); break;
        case I_ROLL_CORE: s_.rollCoreMm = u16(); break;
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

// ================================================================ screens

void Ui::drawSplash(uint32_t now) {
    u8g2_t* g = scr_.g();
    u8g2_DrawXBM(g, 2, 7, kLogoW, kLogoH, kLogo);
    constexpr int x0 = 60;
    font(g, kName);
    centre(g, 20, "PICKLE", x0, kScreenW);
    centre(g, 36, "REEF", x0, kScreenW);
    font(g, kSmall);
    centre(g, 46, "AQUARIUM", x0, kScreenW);
    centre(g, 54, "CONTROLLER", x0, kScreenW);
    bar(g, x0 + 2, 57, kScreenW - x0 - 4, 6, static_cast<float>(now - splashStart_) / kSplashMs);
}

void Ui::drawHome(uint32_t now) {
    u8g2_t* g = scr_.g();
    const Readings& r = ctl_.readings();
    const uint32_t al = ctl_.alarms();
    char s[24];

    // header: name, then the hub link and the alarm count on the right (the count flashes)
    header(g, "PICKLE REEF", false);
    int xr = kScreenW;
    if (al) {
        snprintf(s, sizeof s, "!%d", popcount(al));
        const int w = width(g, s) + 4;
        xr -= w;
        if ((now / 500) % 2 == 0) {
            box(g, xr, 0, w, 9);
            color(g, 0);
        }
        left(g, xr + 2, 7, s);
        color(g, 1);
        xr -= 3;
    }
    reefnet::Link* link = hal_.netLink();
    if (link && link->connected()) right(g, xr, 8, "HUB");

    // left: the water temperature (the probe the heaters regulate), the setpoint and the heater
    font(g, kBig);
    if (std::isnan(r.tControl)) snprintf(s, sizeof s, "--.-");
    else snprintf(s, sizeof s, "%.1f", r.tControl);
    left(g, 0, 37, s);
    const int xd = width(g, s) + 3;
    circle(g, xd + 2, 17, 2);
    font(g, kBody);
    left(g, xd + 6, 22, "C");
    snprintf(s, sizeof s, "Set %.1f", s_.setpoint);
    left(g, 0, 48, s);
    if (!s_.heatersEnabled) {
        statusRow(g, 1, 66, 62, "HEAT OFF", true);
    } else if (r.heatStopped) {
        statusRow(g, 1, 66, 62, "HEAT STOP", true);
    } else if (r.relayMode) {
        statusRow(g, 0, 66, 62, r.heatMaster ? "Relay ON" : "Relay off", false);
    } else {
        bar(g, 0, 53, 40, 10, r.heatDuty / 100.0f);
        snprintf(s, sizeof s, "%.0f%%", r.heatDuty);
        font(g, kBody);
        left(g, 44, 62, s);
    }

    // right: one row per system, inverted when it needs attention
    vline(g, 70, 13, 51);
    constexpr int x = 74, x1 = kScreenW;
    if (!s_.pumpEnabled) snprintf(s, sizeof s, "Pump OFF");
    else if (ctl_.feeding()) snprintf(s, sizeof s, "Pump feed");
    else if (al & ALM_FAULT_P) snprintf(s, sizeof s, "Pump FLT");
    else if (al & ALM_PUMP_DRY) snprintf(s, sizeof s, "Pump DRY");
    else snprintf(s, sizeof s, "Pump %u%%", r.pct[0]);
    statusRow(g, x, x1, 20, s, !s_.pumpEnabled || (al & (ALM_FAULT_P | ALM_PUMP_DRY)) != 0);
    snprintf(s, sizeof s, "%.1f L/m", r.flow);
    statusRow(g, x, x1, 31, s, (al & ALM_NO_FLOW) != 0);
    const bool gyreBad = (al & (ALM_FAULT_A | ALM_FAULT_B)) != 0;
    statusRow(g, x, x1, 42,
              !s_.gyresEnabled ? "Gyre OFF" : gyreBad ? "Gyre FLT" : gyreModeName(static_cast<GyreMode>(s_.gyreMode)),
              gyreBad || !s_.gyresEnabled);
    if (!s_.atoEnabled) snprintf(s, sizeof s, "ATO OFF");
    else if (ctl_.atoLocked()) snprintf(s, sizeof s, "ATO LOCK");
    else if (r.atoRunning) snprintf(s, sizeof s, "ATO fill");
    else if (al & ALM_RODI_LOW) snprintf(s, sizeof s, "RODI low");
    else snprintf(s, sizeof s, "ATO %s", r.atoMinWet ? "ok" : "low");
    statusRow(g, x, x1, 53, s, !s_.atoEnabled || ctl_.atoLocked() || (!r.atoRunning && (al & ALM_RODI_LOW)));
    skimText(s, sizeof s, false);
    statusRow(g, x, x1, 64, s, r.skimmerHigh || !s_.skimmerEnabled);
}

// 24 h graph: the water temperature solid (left axis, auto range, at least 1 C), the heater duty dashed (0-100 % of
// the height), the setpoint dotted. Newest on the right.
void Ui::drawTemp() {
    u8g2_t* g = scr_.g();
    const Readings& r = ctl_.readings();
    char s[24], d[12];
    if (std::isnan(r.tControl)) snprintf(s, sizeof s, "--.-\xb0" "C  set %.1f", s_.setpoint);
    else snprintf(s, sizeof s, "%.1f\xb0" "C  set %.1f", r.tControl, s_.setpoint);
    if (!s_.heatersEnabled) snprintf(d, sizeof d, "heat OFF");
    else if (r.heatStopped) snprintf(d, sizeof d, "HEAT STOP");
    else if (r.relayMode) snprintf(d, sizeof d, "relay %s", r.heatMaster ? "on" : "off");
    else snprintf(d, sizeof d, "duty %.0f%%", r.heatDuty);
    header(g, s, false, d);

    constexpr int gx = kScreenW - History::kPoints, gy = 13, gh = 41;   // plot area x 20..127, y 13..53
    const int n = temp_.count(), x0 = gx + History::kPoints - n;   // right-aligned: the newest point at the edge
    float lo = 1e9f, hi = -1e9f;
    int valid = 0;
    for (int i = 0; i < n; ++i) {
        const float t = temp_.a(i);
        if (std::isnan(t)) continue;
        lo = t < lo ? t : lo;
        hi = t > hi ? t : hi;
        ++valid;
    }
    font(g, kSmall);
    vline(g, gx - 1, gy, gh + 1);
    hline(g, gx - 1, gy + gh, kScreenW - gx + 1);
    left(g, gx, 63, "-24h");
    centre(g, 63, "-12h", gx, kScreenW);
    right(g, kScreenW, 63, "now");
    if (!valid) {
        centre(g, gy + gh / 2 + 3, "collecting...", gx, kScreenW);
        return;
    }
    lo = lo < s_.setpoint ? lo : s_.setpoint;
    hi = hi > s_.setpoint ? hi : s_.setpoint;
    lo = std::floor(lo * 2.0f) / 2.0f;   // whole half degrees, at least 1 C tall
    hi = std::ceil(hi * 2.0f) / 2.0f;
    if (hi - lo < 1.0f) {
        const float mid = (hi + lo) / 2.0f;
        lo = std::floor((mid - 0.5f) * 2.0f) / 2.0f;
        hi = lo + 1.0f;
    }
    const auto ty = [&](float t) { return gy + static_cast<int>((hi - t) / (hi - lo) * (gh - 1) + 0.5f); };
    const auto dy = [&](float p) { return gy + static_cast<int>((100.0f - clampf(p, 0, 100)) / 100.0f * (gh - 1) + 0.5f); };
    font(g, kTiny);
    snprintf(s, sizeof s, "%.1f", hi);
    right(g, gx - 2, gy + 5, s);
    snprintf(s, sizeof s, "%.1f", lo);
    right(g, gx - 2, gy + gh, s);
    // setpoint: dotted
    for (int x = gx; x < kScreenW; x += 3) pixel(g, x, ty(s_.setpoint));
    // duty: dotted, 1 pixel on, 1 off along the line
    int dots = 0;
    bool joined = false;   // the previous segment was drawn, so this one starts on its last pixel
    for (int i = 0; i + 1 < n; ++i) {
        const float a = temp_.b(i), b = temp_.b(i + 1);
        if (std::isnan(a) || std::isnan(b)) {
            joined = false;
            continue;
        }
        dottedSegment(g, x0 + i, dy(a), x0 + i + 1, dy(b), dots, !joined);
        joined = true;
    }
    // temperature: solid, a gap where a probe was offline
    for (int i = 0; i < n; ++i) {
        const float a = temp_.a(i);
        if (std::isnan(a)) continue;
        const float b = i + 1 < n ? temp_.a(i + 1) : NAN;
        if (std::isnan(b)) pixel(g, x0 + i, ty(a));
        else line(g, x0 + i, ty(a), x0 + i + 1, ty(b));
    }
}

// a half-circle dial: 0 % on the left, 100 % on the right, a tick every 25 %
static void dial(u8g2_t* g, int cx, int cy, int rad, float frac) {
    frac = clampf(frac, 0.0f, 1.0f);
    circle(g, cx, cy, rad, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    circle(g, cx, cy, rad - 1, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    hline(g, cx - rad, cy, 2 * rad + 1);
    constexpr float kPi = 3.14159265f;
    for (int k = 0; k <= 4; ++k) {
        const float a = kPi * (1.0f - k / 4.0f);
        line(g, cx + static_cast<int>(std::cos(a) * (rad - 2)), cy - static_cast<int>(std::sin(a) * (rad - 2)),
             cx + static_cast<int>(std::cos(a) * (rad - 6)), cy - static_cast<int>(std::sin(a) * (rad - 6)));
    }
    const float a = kPi * (1.0f - frac);
    const int nx = cx + static_cast<int>(std::lround(std::cos(a) * (rad - 8)));
    const int ny = cy - static_cast<int>(std::lround(std::sin(a) * (rad - 8)));
    line(g, cx, cy, nx, ny);
    line(g, cx + 1, cy, nx + 1, ny);
    disc(g, cx, cy, 3);
}

void Ui::drawPump() {
    u8g2_t* g = scr_.g();
    const Readings& r = ctl_.readings();
    const uint32_t al = ctl_.alarms();
    char s[24];
    const char* state = !s_.pumpEnabled         ? "OFF"
                        : ctl_.feeding()        ? "FEED"
                        : (al & ALM_FAULT_P)    ? "FAULT"
                        : (al & ALM_PUMP_DRY)   ? "DRY RUN"
                        : (al & ALM_NO_24V)     ? "NO 24V"
                        : r.pct[0]              ? "running"
                                                : "stopped";
    header(g, "RETURN PUMP", false, state);
    dial(g, 31, 47, 28, r.pct[0] / 100.0f);
    font(g, kBody);
    snprintf(s, sizeof s, "%u%%", r.pct[0]);
    centre(g, 62, s, 0, 63);
    constexpr int x = 68;
    snprintf(s, sizeof s, "%u rpm", static_cast<unsigned>(r.rpm[0]));
    statusRow(g, x, kScreenW, 24, s, false);
    snprintf(s, sizeof s, "%.1f L/m", r.flow);
    statusRow(g, x, kScreenW, 37, s, (al & ALM_NO_FLOW) != 0);
    watts(s, sizeof s, r.watts[0]);
    statusRow(g, x, kScreenW, 50, s, (al & ALM_PUMP_DRY) != 0);
    snprintf(s, sizeof s, "set %u%%", s_.pumpPct);
    statusRow(g, x, kScreenW, 63, s, false);
}

void Ui::drawWaves() {
    u8g2_t* g = scr_.g();
    const Readings& r = ctl_.readings();
    const uint32_t al = ctl_.alarms();
    const GyreMode m = static_cast<GyreMode>(s_.gyreMode);
    char s[32], w[12];
    header(g, "WAVES", false, s_.gyresEnabled ? gyreModeName(m) : "OFF");
    for (int k = 0; k < 2; ++k) {   // gyre A, gyre B
        const int top = 14 + k * 23, d = 1 + k;
        const bool fault = (al & (k ? ALM_FAULT_B : ALM_FAULT_A)) != 0;
        font(g, kBody);
        left(g, 0, top + 8, k ? "B" : "A");
        bar(g, 9, top, 92, 9, r.pct[d] / 100.0f);
        snprintf(s, sizeof s, "%u%%", r.pct[d]);
        right(g, kScreenW, top + 8, s);
        font(g, kSmall);
        if (fault) {
            box(g, 9, top + 11, 92, 8);
            color(g, 0);
            centre(g, top + 18, "DRIVE FAULT", 9, 101);
            color(g, 1);
        } else {
            watts(w, sizeof w, r.watts[d]);
            snprintf(s, sizeof s, "%-5s %4u rpm  %s", gyrePhaseName(r.gyrePhase[k]), static_cast<unsigned>(r.rpm[d]), w);
            left(g, 9, top + 18, s);
        }
    }
    font(g, kSmall);
    if (m == GyreMode::Constant) snprintf(s, sizeof s, "steady at A %u%%, B %u%%", s_.gyreAPct, s_.gyreBPct);
    else snprintf(s, sizeof s, "ramp %u  hold %u  pause %u s", s_.gyreRampS, s_.gyreHoldS, s_.gyrePauseS);
    centre(g, 63, s);
}

// the sump with its two floats: water drawn at the level the floats say (above max, between, or under min)
// the skimmer's state: 8 characters on Home, up to 11 on Level (wide)
void Ui::skimText(char* s, int n, bool wide) const {
    const Readings& r = ctl_.readings();
    if (!s_.skimmerEnabled) snprintf(s, n, "Skim OFF");
    else if (r.skimmerHigh) snprintf(s, n, "Skim CUT");
    else if (r.skimmerOn) snprintf(s, n, "Skim on");
    else if (ctl_.paused()) snprintf(s, n, wide ? "Skim held" : "Skim off");
    else if (r.skimmerWaitS) snprintf(s, n, "Skim %us", static_cast<unsigned>(r.skimmerWaitS));
    else snprintf(s, n, "Skim off");
}

void Ui::drawLevel() {
    u8g2_t* g = scr_.g();
    const Readings& r = ctl_.readings();
    const bool maxUp = hal_.sensor(Sensor::AtoMax);
    char s[24];
    header(g, "LEVEL", false, ctl_.atoLocked() ? "ATO LOCKED" : nullptr);
    constexpr int tx = 2, tw = 34, ty = 13, tb = 62, yMax = 22, yMin = 42;
    const int water = maxUp ? 17 : r.atoMinWet ? 31 : 50;
    vline(g, tx, ty, tb - ty + 1);
    vline(g, tx + tw - 1, ty, tb - ty + 1);
    hline(g, tx, tb, tw);
    box(g, tx + 2, water, tw - 4, tb - water - 1);
    color(g, 2);   // float lines show through the water (XOR)
    dashedH(g, tx + 2, tx + tw - 3, yMax, 2, 2);
    dashedH(g, tx + 2, tx + tw - 3, yMin, 2, 2);
    color(g, 1);
    font(g, kSmall);
    left(g, tx + tw + 2, yMax + 3, "max");
    left(g, tx + tw + 2, yMin + 3, "min");
    if (r.atoRunning) tri(g, tx + tw / 2 - 3, ty - 1, tx + tw / 2 + 3, ty - 1, tx + tw / 2, ty + 4);   // top-up drip
    constexpr int x = 58;
    if (!s_.atoEnabled) snprintf(s, sizeof s, "ATO OFF");
    else if (ctl_.atoLocked()) snprintf(s, sizeof s, "ATO LOCKED");
    else if (r.atoRunning) snprintf(s, sizeof s, "ATO filling");
    else if (ctl_.paused()) snprintf(s, sizeof s, "ATO held");
    else snprintf(s, sizeof s, "ATO %s", r.atoMinWet ? "idle" : "low");
    statusRow(g, x, kScreenW, 21, s, ctl_.atoLocked() || !s_.atoEnabled);
    const float rodi = ctl_.rodiLeftL();
    if (r.atoRunning) snprintf(s, sizeof s, "%us / %us", static_cast<unsigned>(r.atoRunS), s_.atoMaxRunS);
    else if (!std::isnan(rodi)) snprintf(s, sizeof s, "RO/DI %.1fL", rodi);
    else snprintf(s, sizeof s, "max %us", s_.atoMaxRunS);
    statusRow(g, x, kScreenW, 32, s, !r.atoRunning && (ctl_.alarms() & ALM_RODI_LOW));
    if (!s_.skimmerFloat) snprintf(s, sizeof s, "Float off");
    else snprintf(s, sizeof s, "Float %s", r.skimmerHigh ? "HIGH" : "ok");
    statusRow(g, x, kScreenW, 52, s, r.skimmerHigh);
    skimText(s, sizeof s, true);
    statusRow(g, x, kScreenW, 63, s, r.skimmerHigh || !s_.skimmerEnabled);
    hline(g, x, 34, kScreenW - x);   // ATO above, skimmer below
    font(g, kSmall);
    left(g, x, 42, "SKIMMER");
}

void Ui::drawRoller() {
    u8g2_t* g = scr_.g();
    const Readings& r = ctl_.readings();
    char s[32];
    header(g, "ROLLER", false, !s_.rollerEnabled ? "OFF" : r.rollerRunning ? "advancing" : "idle");
    font(g, kName);
    if (s_.rollLengthM) {
        const float leftM = ctl_.rollLeftM();
        snprintf(s, sizeof s, "%.1f m", leftM);
        left(g, 0, 29, s);
        font(g, kSmall);
        snprintf(s, sizeof s, "left of %u m", s_.rollLengthM);
        right(g, kScreenW, 29, s);
        bar(g, 0, 34, kScreenW, 11, leftM / s_.rollLengthM);
    } else {
        snprintf(s, sizeof s, "%.1f m", s_.rollUsedMm / 1000.0f);
        left(g, 0, 29, s);
        font(g, kSmall);
        right(g, kScreenW, 29, "used");
        centre(g, 42, "no roll length set");
    }
    font(g, kBody);
    snprintf(s, sizeof s, "%u runs", static_cast<unsigned>(r.rollerAdvances));
    left(g, 0, 60, s);
    statusRow(g, 74, kScreenW, 60, hal_.sensor(Sensor::RollerFloat) ? "Float HI" : "Float ok", false);
}

void Ui::drawAlarms(uint32_t now) {
    u8g2_t* g = scr_.g();
    const uint32_t al = ctl_.alarms();
    const int n = popcount(al);
    if (!n) {
        header(g, "ALARMS", false);
        font(g, kTitle);
        const char* ok = "All OK";
        const int w = width(g, ok), x = (kScreenW - w + 16) / 2;
        left(g, x, 38, ok);
        for (int k = 0; k < 2; ++k) {   // a tick mark to its left
            line(g, x - 16, 31 + k, x - 12, 35 + k);
            line(g, x - 12, 35 + k, x - 5, 26 + k);
        }
        font(g, kSmall);
        centre(g, 56, "No active alarms");
        return;
    }
    const int show = static_cast<int>((now / 2000) % n);   // cycle through them
    int i = 0;
    uint32_t bit = 1;
    for (; bit; bit <<= 1) {
        if ((al & bit) && i++ == show) break;
    }
    // header bar flashes: solid for half a second, outline for half a second
    char s[16];
    snprintf(s, sizeof s, "%d/%d", show + 1, n);
    const bool solid = (now / 500) % 2 == 0;
    font(g, kSmall);
    if (solid) box(g, 0, 0, kScreenW, 11);
    else frame(g, 0, 0, kScreenW, 11);
    color(g, solid ? 0 : 1);
    tri(g, 2, 9, 6, 1, 10, 9);   // warning triangle with a "!" in it
    color(g, solid ? 1 : 0);
    vline(g, 6, 4, 3);
    pixel(g, 6, 8);
    color(g, solid ? 0 : 1);
    left(g, 14, 8, "ALARM");
    right(g, kScreenW - 3, 8, s);
    color(g, 1);

    font(g, kTitle);
    centre(g, 31, alarmText(bit));
    font(g, kBody);
    centre(g, 45, ctl_.alarmDetail(bit));
    if (n > 1) {   // one dot per alarm, the one shown filled
        const int x0 = (kScreenW - (n * 6 - 2)) / 2;
        for (int k = 0; k < n; ++k) {
            if (k == show) disc(g, x0 + k * 6 + 2, 51, 2);
            else circle(g, x0 + k * 6 + 2, 51, 2);
        }
    }
    font(g, kSmall);
    centre(g, 63, (al & (kRollAlarms | kRodiAlarms)) ? "Push > clear / reset" : "Push > Clear alarms");
}

void Ui::drawFeed() {
    u8g2_t* g = scr_.g();
    header(g, "FEED MODE", true);
    const uint32_t rem = ctl_.feedRemainingS();
    char s[16];
    snprintf(s, sizeof s, "%u:%02u", static_cast<unsigned>(rem / 60), static_cast<unsigned>(rem % 60));
    font(g, kBig);
    centre(g, 38, s);
    const float total = s_.feedMinutes * 60.0f;
    bar(g, 8, 43, kScreenW - 16, 7, total > 0 ? rem / total : 0.0f);
    font(g, kSmall);
    centre(g, 62, "Pumps + skimmer paused");
}

void Ui::drawMenu() {
    u8g2_t* g = scr_.g();
    const int n = menuLength();
    char s[16];
    snprintf(s, sizeof s, "%d/%d", item_ + 1, n);
    header(g, kPages[page_].title, true, s);
    constexpr int kRows = 4, kRowH = 13, kTop = 12;
    int first = item_ - 1;   // the selection stays on the second row while the list scrolls
    if (first > n - kRows) first = n - kRows;
    if (first < 0) first = 0;
    font(g, kBody);
    for (int k = 0; k < kRows && first + k < n; ++k) {
        const int idx = first + k, id = itemId(idx), top = kTop + k * kRowH, base = top + 10;
        if (idx == item_) {
            box(g, 0, top, kScreenW, kRowH - 1);
            color(g, 0);
        }
        left(g, 3, base, itemName(id));
        if (valueText(id, current(id), s, sizeof s)) right(g, kScreenW - 3, base, s);
        color(g, 1);
    }
}

void Ui::drawEdit() {
    u8g2_t* g = scr_.g();
    const int id = itemId(item_);
    char s[24];
    header(g, itemName(id), true);
    valueText(id, edit_, s, sizeof s);
    font(g, kName);
    centre(g, 40, s);
    tri(g, 6, 34, 13, 27, 13, 41);   // < > either side: turn the knob
    tri(g, kScreenW - 7, 34, kScreenW - 14, 27, kScreenW - 14, 41);
    font(g, kSmall);
    centre(g, 62, "Turn: change   Push: save");
}

void Ui::drawConfirm() {
    u8g2_t* g = scr_.g();
    const bool pump = itemId(item_) == I_PUMP_EN;
    header(g, pump ? "RETURN PUMP" : "HEATERS", true);
    font(g, kTitle);
    centre(g, 28, "Turn it OFF?");
    font(g, kSmall);
    centre(g, 38, pump ? "Skimmer and ATO pause too" : "No heat until back on");
    font(g, kBody);
    const char* const label[2] = {"No", "Yes"};
    for (int k = 0; k < 2; ++k) {
        const int x = k ? 70 : 14, w = 44, sel = (k == 1) == confirmYes_;
        if (sel) box(g, x, 45, w, 15);
        else frame(g, x, 45, w, 15);
        color(g, sel ? 0 : 1);
        centre(g, 56, label[k], x, x + w);
        color(g, 1);
    }
}

void Ui::draw(uint32_t now) {
    scr_.clear();
    color(scr_.g(), 1);
    if (splash_) drawSplash(now);
    else if (mode_ == Mode::Menu) drawMenu();
    else if (mode_ == Mode::Edit) drawEdit();
    else if (mode_ == Mode::Confirm) drawConfirm();
    else if (page_ == P_ALARM) drawAlarms(now);
    else if (ctl_.feeding() && page_ == P_HOME) drawFeed();
    else {
        switch (page_) {
            case P_TEMP: drawTemp(); break;
            case P_PUMP: drawPump(); break;
            case P_WAVES: drawWaves(); break;
            case P_LEVEL: drawLevel(); break;
            case P_ROLLER: drawRoller(); break;
            default: drawHome(now); break;
        }
    }
    if (!sent_ || memcmp(scr_.frame(), shown_, kFrameBytes) != 0) {   // only send a frame that changed
        memcpy(shown_, scr_.frame(), kFrameBytes);
        sent_ = true;
        hal_.display(shown_);
    }
    dirty_ = false;
    lastDraw_ = now;
}

}  // namespace reef
