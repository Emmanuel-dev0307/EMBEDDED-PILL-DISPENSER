#include "Buttons.h"

static const uint8_t BTN_PINS[BTN_COUNT] = {
  PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_SELECT, PIN_BTN_MODE
};

void Buttons::begin() {
  for (uint8_t i = 0; i < BTN_COUNT; i++) pinMode(BTN_PINS[i], INPUT_PULLUP);
}

void Buttons::update() {
  uint32_t now = millis();
  _activity = false;

  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    State& s = _s[i];
    bool raw = (digitalRead(BTN_PINS[i]) == LOW);   // wired to GND

    if (raw != s.raw) { s.raw = raw; s.lastChange = now; }

    if (raw != s.pressed && (now - s.lastChange) >= BTN_DEBOUNCE_MS) {
      s.pressed = raw;
      _activity = true;
      if (raw) {
        s.swallow = false;
        s.longFired = false;
        s.downAt = now;
        s.nextRepeat = now + BTN_REPEAT_DELAY_MS;
        if (i != BTN_ID_MODE) s.evShort = true;
      } else {
        if (i == BTN_ID_MODE && !s.longFired && !s.swallow) s.evShort = true;
      }
    }

    if (s.pressed && !s.swallow) {
      if (i == BTN_ID_MODE && !s.longFired && (now - s.downAt) >= BTN_LONG_MS) {
        s.longFired = true;
        s.evLong = true;
      }
      if ((i == BTN_ID_UP || i == BTN_ID_DOWN) && (int32_t)(now - s.nextRepeat) >= 0) {
        s.evRepeat = true;
        s.nextRepeat = now + BTN_REPEAT_MS;
      }
    }
  }
}

bool Buttons::shortPress(ButtonId id) {
  bool e = _s[id].evShort;
  _s[id].evShort = false;
  return e;
}

bool Buttons::longPress(ButtonId id) {
  bool e = _s[id].evLong;
  _s[id].evLong = false;
  return e;
}

bool Buttons::stepPress(ButtonId id) {
  bool e = _s[id].evShort || _s[id].evRepeat;
  _s[id].evShort = false;
  _s[id].evRepeat = false;
  return e;
}

void Buttons::clear() {
  for (uint8_t i = 0; i < BTN_COUNT; i++) {
    State& s = _s[i];
    s.evShort = s.evLong = s.evRepeat = false;
    if (s.pressed) s.swallow = true;     // ignore the rest of the current press
  }
}
