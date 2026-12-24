// OLED user interface (2.42" 128 x 64), driven by one push-button encoder knob.
//
// Power-up: the PickleReef splash for 5 s while everything starts (a turn or push skips it).
// Status pages: turn to scroll through them (Home, Temperature, Return pump, Waves, Level, Roller, Alarms).
// A push opens that page's own settings: turn to move (clockwise = down the list), push to change an item, "Back"
// returns to the page. Editing a value: turn to change it (clockwise = more), push to save. Idle in a list or an edit
// for 30 s: back to Home (an unsaved edit is dropped). A new alarm jumps straight to the Alarms page; any alarm shows
// as a flashing "!n" on Home.
#pragma once
#include "controller.h"
#include "hal.h"
#include "history.h"
#include "screen.h"
#include "settings.h"

namespace reef {

class Ui {
public:
    static constexpr uint32_t kSplashMs = 5000;

    Ui(Hal& hal, Controller& ctl, Settings& s) : hal_(hal), ctl_(ctl), s_(s) {}
    void begin();
    void tick();

    // what is on screen, for the simulator's scripted test
    bool splashing() const { return splash_; }
    const char* pageTitle() const;      // the status page shown (also its settings list's title)
    bool inSettings() const { return mode_ != Mode::Status; }
    const char* selectedItem() const;   // the settings item the cursor is on, "" outside a list
    bool confirming() const { return mode_ == Mode::Confirm; }

private:
    enum class Mode : uint8_t { Status, Menu, Edit, Confirm };   // Confirm: Yes / No before switching off
    bool pushed(uint32_t now);   // the knob has just been pushed in
    void select();
    void adjust(int dir);
    void commit();
    void draw(uint32_t now);
    float current(int id) const;                               // an item's saved value (what an edit starts from)
    bool valueText(int id, float v, char* out, int n) const;   // false: the item has no value (an action)
    const char* itemName(int id) const;
    int itemId(int index) const;   // the item at a position in the current page's list
    int menuLength() const;
    bool listed(int id) const;     // false for an Alarms-page reset whose alarm isn't up
    void alarmDone();              // an alarm was cleared or reset from the Alarms list: back to where it interrupted

    // screens (ui.cpp)
    void drawSplash(uint32_t now);
    void drawHome(uint32_t now);
    void drawTemp();
    void drawPump();
    void drawWaves();
    void drawLevel();
    void drawRoller();
    void drawAlarms(uint32_t now);
    void drawFeed();
    void drawMenu();
    void drawEdit();
    void drawConfirm();
    void skimText(char* s, int n, bool wide) const;

    Hal& hal_;
    Controller& ctl_;
    Settings& s_;
    Screen scr_;
    History temp_;                      // 24 h: control temperature (a), heater duty % (b)
    uint8_t shown_[kFrameBytes] = {};   // the last frame sent
    bool sent_ = false;
    Mode mode_ = Mode::Status;
    bool splash_ = true;
    uint32_t splashStart_ = 0;
    int page_ = 0, item_ = 0;   // item_: position in the page's settings list
    float edit_ = 0;
    bool confirmYes_ = false;
    uint32_t lastKey_ = 0, lastDraw_ = 0;
    uint32_t seenAlarms_ = 0;
    struct Interrupted {   // the screen a new alarm took over from, to go back to once it's cleared or reset
        bool valid = false;
        Mode mode = Mode::Status;
        int page = 0, item = 0;
        float edit = 0;
    } back_;
    bool dirty_ = true;
    bool held_ = false;
};

}  // namespace reef
