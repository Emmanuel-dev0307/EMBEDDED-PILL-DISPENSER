#ifndef BUTTONS_H
#define BUTTONS_H

#include <Arduino.h>
#include "Config.h"

enum ButtonId : uint8_t {
  BTN_ID_UP = 0,
  BTN_ID_DOWN,
  BTN_ID_SELECT,
  BTN_ID_MODE,
  BTN_COUNT
};

// UP / DOWN / SELECT fire on press (UP/DOWN also auto-repeat when held).
// MODE fires a short press on release, or a long press after BTN_LONG_MS.
class Buttons {
 public:
  void begin();
  void update();                       // call every loop()

  bool shortPress(ButtonId id);        // consumes the event
  bool longPress(ButtonId id);         // consumes the event
  bool stepPress(ButtonId id);         // short press OR auto-repeat
  bool anyActivity() const { return _activity; }
  void clear();                        // drop pending events, swallow held buttons

 private:
  struct State {
    bool raw = false;
    bool pressed = false;
    bool swallow = false;
    bool longFired = false;
    bool evShort = false;
    bool evLong = false;
    bool evRepeat = false;
    uint32_t lastChange = 0;
    uint32_t downAt = 0;
    uint32_t nextRepeat = 0;
  };
  State _s[BTN_COUNT];
  bool _activity = false;
};

#endif
