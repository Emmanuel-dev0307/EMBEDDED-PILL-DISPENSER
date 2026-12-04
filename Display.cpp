#include "Display.h"
#include <stdarg.h>

Display::Display() : _lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS) {
  for (uint8_t r = 0; r < LCD_ROWS; r++) {
    memset(_cache[r], ' ', LCD_COLS);
    _cache[r][LCD_COLS] = '\0';
  }
}

void Display::begin() {
  _lcd.init();
  _lcd.backlight();
  _backlight = true;
  clear();
}

void Display::clear() {
  _lcd.clear();
  for (uint8_t r = 0; r < LCD_ROWS; r++) {
    memset(_cache[r], ' ', LCD_COLS);
    _cache[r][LCD_COLS] = '\0';
  }
  applyCursor();
}

void Display::line(uint8_t row, const char* text) {
  if (row >= LCD_ROWS) return;
  char buf[LCD_COLS + 1];
  uint8_t n = 0;
  while (text[n] && n < LCD_COLS) { buf[n] = text[n]; n++; }
  while (n < LCD_COLS) buf[n++] = ' ';
  buf[LCD_COLS] = '\0';

  if (strcmp(buf, _cache[row]) == 0) return;
  _lcd.setCursor(0, row);
  _lcd.print(buf);
  memcpy(_cache[row], buf, LCD_COLS + 1);
  applyCursor();
}

void Display::linef(uint8_t row, const char* fmt, ...) {
  char buf[40];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  line(row, buf);
}

void Display::backlight(bool on) {
  if (on == _backlight) return;
  _backlight = on;
  if (on) _lcd.backlight(); else _lcd.noBacklight();
}

void Display::cursorAt(uint8_t col, uint8_t row) {
  _cursorOn = true;
  _cc = col;
  _cr = row;
  applyCursor();
}

void Display::cursorOff() {
  _cursorOn = false;
  _lcd.noBlink();
}

void Display::applyCursor() {
  if (_cursorOn) {
    _lcd.setCursor(_cc, _cr);
    _lcd.blink();
  }
}
