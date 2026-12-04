#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include "Config.h"

// Thin wrapper around the 16x2 I2C LCD. Lines are cached so the screen only
// gets rewritten when the text actually changes (no flicker).
class Display {
 public:
  Display();
  void begin();
  void clear();
  void line(uint8_t row, const char* text);
  void linef(uint8_t row, const char* fmt, ...);
  void backlight(bool on);
  bool backlightOn() const { return _backlight; }
  void cursorAt(uint8_t col, uint8_t row);   // blinking cursor (for editing)
  void cursorOff();

 private:
  void applyCursor();

  LiquidCrystal_I2C _lcd;
  char _cache[LCD_ROWS][LCD_COLS + 1];
  bool _backlight = true;
  bool _cursorOn = false;
  uint8_t _cc = 0, _cr = 0;
};

#endif
