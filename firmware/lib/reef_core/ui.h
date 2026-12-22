// 1602 LCD user interface. Up/Down step through status pages; Enter opens the menu.
// Menu: Up/Down move, Enter selects ("Gyres >" and "Heater >" open submenus). Editing a value: Up/Down change it (hold to repeat), Enter saves.
#pragma once
#include "controller.h"
#include "hal.h"
#include "settings.h"

namespace reef {

class Ui {
public:
    Ui(Hal& hal, Controller& ctl, Settings& s) : hal_(hal), ctl_(ctl), s_(s) {}
    void begin();
    void tick();

private:
    enum class Mode : uint8_t { Status, Menu, Edit };
    struct Key {
        bool held = false;
        uint32_t next = 0;
    };
    bool press(Button b, bool repeat, uint32_t now);
    void select();
    void adjust(int dir);
    void commit();
    void draw(uint32_t now);
    void statusPage(uint32_t now, char* a, char* b);
    const char* itemName(int id) const;
    int itemId(int index) const;   // the item at a position in the current menu
    int menuLength() const;

    Hal& hal_;
    Controller& ctl_;
    Settings& s_;
    Mode mode_ = Mode::Status;
    int page_ = 0, item_ = 0;   // item_: position in the current menu
    int menu_ = 0;              // 0 main menu, 1 gyres, 2 heater
    float edit_ = 0;
    uint32_t lastKey_ = 0, lastDraw_ = 0;
    uint32_t seenAlarms_ = 0;
    bool dirty_ = true;
    Key keys_[static_cast<int>(Button::Count)];
    char shown_[2][17] = {};
};

}  // namespace reef
