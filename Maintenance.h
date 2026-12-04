#ifndef MAINTENANCE_H
#define MAINTENANCE_H

#include <Arduino.h>
#include <RTClib.h>
#include "Config.h"
#include "Display.h"
#include "Buttons.h"
#include "Dispenser.h"
#include "Schedule.h"

// MAINTENANCE mode: menu for scheduling, presets, hardware tests,
// time setting, calibration and refilling/homing. Auto-dispensing is paused.
class Maintenance {
 public:
  Maintenance(Display& lcd, Buttons& btn, Dispenser& dsp,
              ScheduleManager& sch, RTC_DS3231& rtc);

  void enter();
  void update(const DateTime& now);
  bool exitRequested() const { return _exit; }

 private:
  enum Screen : uint8_t {
    SC_MENU, SC_SCHED_LIST, SC_SCHED_EDIT, SC_PRESET_SAVE, SC_PRESET_LOAD,
    SC_CHAMBER, SC_SENSORS, SC_SET_TIME, SC_CALIBRATE
  };

  int8_t delta();
  void showMsg(const char* l0, const char* l1, uint32_t ms);

  void doMenu();
  void selectMenu();
  void doSchedList();
  void doSchedEdit();
  void doPreset(bool save);
  void doChamber();
  void doSensors();
  void doSetTime();
  void doCalibrate();

  Display&         _lcd;
  Buttons&         _btn;
  Dispenser&       _dsp;
  ScheduleManager& _sch;
  RTC_DS3231&      _rtc;

  DateTime _now;
  Screen   _screen = SC_MENU;
  bool     _exit = false;
  uint32_t _msgUntil = 0;

  int8_t    _menuIdx = 0;
  uint8_t   _slot = 0;
  uint8_t   _field = 0;
  DoseEntry _edit;
  uint8_t   _chamberSel = 0;
  bool      _testFull = false;
  int16_t   _tm[5];
  uint16_t  _calMs = 0;
};

#endif
