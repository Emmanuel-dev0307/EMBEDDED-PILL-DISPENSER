#include "Maintenance.h"

#define MENU_COUNT 11
static const char* const MENU_ITEMS[MENU_COUNT] = {
  "Schedules", "Save Preset", "Load Preset", "Move Carousel", "Test Dispense",
  "Test Latch", "Sensors", "Set Time", "Calibrate Step", "Set Home (Ch1)",
  "Exit to AUTO"
};

static const char* const FIELD_NAMES[5] = {"Enabled", "Chamber", "Hour", "Minute", "Days"};
static const uint8_t DAY_CHOICES[3] = {DAYS_ALL, DAYS_WEEKDAYS, DAYS_WEEKEND};

static int wrapI(int v, int lo, int hi) {
  if (v < lo) return hi;
  if (v > hi) return lo;
  return v;
}

static uint8_t daysIn(int y, int m) {
  static const uint8_t d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
  return d[m - 1];
}

Maintenance::Maintenance(Display& lcd, Buttons& btn, Dispenser& dsp,
                         ScheduleManager& sch, RTC_DS3231& rtc)
    : _lcd(lcd), _btn(btn), _dsp(dsp), _sch(sch), _rtc(rtc) {}

void Maintenance::enter() {
  _exit = false;
  _screen = SC_MENU;
  _menuIdx = 0;
  _msgUntil = 0;
  _lcd.cursorOff();
  _lcd.clear();
  _btn.clear();
  _dsp.consumeFinished();
}

int8_t Maintenance::delta() {
  if (_btn.stepPress(BTN_ID_UP))   return 1;
  if (_btn.stepPress(BTN_ID_DOWN)) return -1;
  return 0;
}

void Maintenance::showMsg(const char* l0, const char* l1, uint32_t ms) {
  _lcd.cursorOff();
  _lcd.line(0, l0);
  _lcd.line(1, l1);
  _msgUntil = millis() + ms;
}

// ---------------------------------------------------------------------
void Maintenance::update(const DateTime& now) {
  _now = now;

  if (_msgUntil) {                          // transient message on screen
    if ((int32_t)(millis() - _msgUntil) < 0) { _btn.clear(); return; }
    _msgUntil = 0;
  }

  if (_dsp.busy()) {                        // carousel / dispenser running
    if (_btn.shortPress(BTN_ID_MODE)) _dsp.abort();
    _lcd.line(0, "Working...");
    _lcd.linef(1, "Ch %u  MODE=stop", _dsp.activeChamber() + 1);
    _btn.clear();
    return;
  }
  if (_dsp.consumeFinished()) {
    showMsg("Done:", Dispenser::resultText(_dsp.result()), 1500);
    return;
  }

  switch (_screen) {
    case SC_MENU:        doMenu();        break;
    case SC_SCHED_LIST:  doSchedList();   break;
    case SC_SCHED_EDIT:  doSchedEdit();   break;
    case SC_PRESET_SAVE: doPreset(true);  break;
    case SC_PRESET_LOAD: doPreset(false); break;
    case SC_CHAMBER:     doChamber();     break;
    case SC_SENSORS:     doSensors();     break;
    case SC_SET_TIME:    doSetTime();     break;
    case SC_CALIBRATE:   doCalibrate();   break;
  }
}

// ---------------------------------------------------------------------
//  Top menu
// ---------------------------------------------------------------------
void Maintenance::doMenu() {
  int8_t d = delta();
  if (d) _menuIdx = wrapI(_menuIdx - d, 0, MENU_COUNT - 1);   // UP = previous

  if (_btn.shortPress(BTN_ID_MODE)) { _exit = true; return; }
  if (_btn.shortPress(BTN_ID_SELECT)) { selectMenu(); return; }

  _lcd.linef(0, "MAINT MODE %2d/%d", _menuIdx + 1, MENU_COUNT);
  _lcd.linef(1, "> %s", MENU_ITEMS[_menuIdx]);
}

void Maintenance::selectMenu() {
  _lcd.clear();
  switch (_menuIdx) {
    case 0: _screen = SC_SCHED_LIST;  _slot = 0; break;
    case 1: _screen = SC_PRESET_SAVE; _slot = 0; break;
    case 2: _screen = SC_PRESET_LOAD; _slot = 0; break;
    case 3: _screen = SC_CHAMBER; _testFull = false; _chamberSel = 0; break;
    case 4: _screen = SC_CHAMBER; _testFull = true;  _chamberSel = 0; break;
    case 5:
      _lcd.line(0, "Testing latch...");
      _lcd.line(1, "");
      _dsp.testLatch();
      showMsg("Latch test", "finished", 1000);
      break;
    case 6: _screen = SC_SENSORS; break;
    case 7:
      _screen = SC_SET_TIME;
      _field = 0;
      _tm[0] = _now.year();  _tm[1] = _now.month();
      _tm[2] = _now.day();   _tm[3] = _now.hour();
      _tm[4] = _now.minute();
      break;
    case 8: _screen = SC_CALIBRATE; _calMs = _dsp.stepMs(); break;
    case 9:
      _dsp.setHome();
      showMsg("Home set:", "Chamber 1 at drop", 1500);
      break;
    case 10: _exit = true; break;
  }
}

// ---------------------------------------------------------------------
//  Schedules
// ---------------------------------------------------------------------
void Maintenance::doSchedList() {
  int8_t d = delta();
  if (d) _slot = wrapI(_slot + d, 0, MAX_SCHEDULES - 1);

  if (_btn.shortPress(BTN_ID_MODE)) { _screen = SC_MENU; _lcd.clear(); return; }
  if (_btn.shortPress(BTN_ID_SELECT)) {
    _edit = _sch.entry(_slot);
    _field = 0;
    _screen = SC_SCHED_EDIT;
    return;
  }

  const DoseEntry& e = _sch.entry(_slot);
  _lcd.linef(0, "Slot %02u/%02u  SEL=edit", _slot + 1, MAX_SCHEDULES);
  if (e.enabled)
    _lcd.linef(1, "ON  C%u %02u:%02u %s", e.chamber, e.hour, e.minute,
               ScheduleManager::daysText(e.daysMask));
  else
    _lcd.line(1, "OFF");
}

void Maintenance::doSchedEdit() {
  int8_t d = delta();
  if (d) {
    switch (_field) {
      case 0: _edit.enabled = !_edit.enabled; break;
      case 1: _edit.chamber = wrapI(_edit.chamber + d, 1, NUM_CHAMBERS); break;
      case 2: _edit.hour    = wrapI(_edit.hour + d, 0, 23); break;
      case 3: _edit.minute  = wrapI(_edit.minute + d, 0, 59); break;
      case 4: {
        int idx = 0;
        for (int i = 0; i < 3; i++) if (DAY_CHOICES[i] == _edit.daysMask) idx = i;
        _edit.daysMask = DAY_CHOICES[(idx + d + 3) % 3];
        break;
      }
    }
  }

  if (_btn.shortPress(BTN_ID_MODE)) {       // cancel
    _screen = SC_SCHED_LIST;
    _lcd.clear();
    return;
  }
  if (_btn.shortPress(BTN_ID_SELECT)) {
    if (++_field > 4) {                     // after last field: commit
      _sch.entry(_slot) = _edit;
      _sch.syncToNow(_now);
      showMsg("Slot saved", "", 1000);
      _screen = SC_SCHED_LIST;
      return;
    }
  }

  char val[12];
  switch (_field) {
    case 0: snprintf(val, sizeof(val), "%s", _edit.enabled ? "ON" : "OFF"); break;
    case 1: snprintf(val, sizeof(val), "%u", _edit.chamber); break;
    case 2: snprintf(val, sizeof(val), "%02u", _edit.hour); break;
    case 3: snprintf(val, sizeof(val), "%02u", _edit.minute); break;
    default: snprintf(val, sizeof(val), "%s", ScheduleManager::daysText(_edit.daysMask)); break;
  }
  _lcd.linef(0, "Slot %02u  field %u/5", _slot + 1, _field + 1);
  _lcd.linef(1, "%-8s: %s", FIELD_NAMES[_field], val);
}

// ---------------------------------------------------------------------
//  Presets
// ---------------------------------------------------------------------
void Maintenance::doPreset(bool save) {
  int8_t d = delta();
  if (d) _slot = wrapI(_slot + d, 0, NUM_PRESETS - 1);

  if (_btn.shortPress(BTN_ID_MODE)) { _screen = SC_MENU; _lcd.clear(); return; }
  if (_btn.shortPress(BTN_ID_SELECT)) {
    if (save) {
      bool ok = _sch.savePreset(_slot);
      showMsg(ok ? "Preset saved" : "Save FAILED", "", 1200);
    } else if (_sch.loadPreset(_slot)) {
      _sch.syncToNow(_now);
      showMsg("Preset loaded", "", 1200);
    } else {
      showMsg("Preset empty", "", 1200);
    }
    return;
  }

  _lcd.line(0, save ? "Save preset  SEL=ok" : "Load preset  SEL=ok");
  _lcd.linef(1, "Slot %u/%u (%s)", _slot + 1, NUM_PRESETS,
             _sch.presetExists(_slot) ? "used" : "empty");
}

// ---------------------------------------------------------------------
//  Move carousel / test dispense
// ---------------------------------------------------------------------
void Maintenance::doChamber() {
  int8_t d = delta();
  if (d) _chamberSel = wrapI(_chamberSel + d, 0, NUM_CHAMBERS - 1);

  if (_btn.shortPress(BTN_ID_MODE)) { _screen = SC_MENU; _lcd.clear(); return; }
  if (_btn.shortPress(BTN_ID_SELECT)) {
    if (_testFull) _dsp.startDispense(_chamberSel);
    else           _dsp.startMove(_chamberSel);
    return;
  }

  _lcd.line(0, _testFull ? "Test dispense" : "Move carousel");
  _lcd.linef(1, "Ch %u %s pos%u", _chamberSel + 1,
             _dsp.chamberHasPill(_chamberSel) ? "pill " : "empty", _dsp.position() + 1);
}

// ---------------------------------------------------------------------
//  Live sensor view
// ---------------------------------------------------------------------
void Maintenance::doSensors() {
  if (_btn.shortPress(BTN_ID_MODE)) { _screen = SC_MENU; _lcd.clear(); return; }

  char buf[17] = "C1-7:";
  for (uint8_t i = 0; i < NUM_CHAMBERS; i++)
    buf[5 + i] = _dsp.chamberHasPill(i) ? '#' : '.';
  buf[5 + NUM_CHAMBERS] = '\0';
  _lcd.line(0, buf);
  _lcd.line(1, _dsp.trayHasPill() ? "Tray: PILL" : "Tray: empty");
}

// ---------------------------------------------------------------------
//  Set RTC time
// ---------------------------------------------------------------------
void Maintenance::doSetTime() {
  static const uint8_t COLS[5] = {0, 5, 8, 11, 14};
  static const int16_t LO[5] = {2024, 1, 1, 0, 0};
  int16_t hi[5] = {2099, 12, (int16_t)daysIn(_tm[0], _tm[1]), 23, 59};

  int8_t d = delta();
  if (d) _tm[_field] = wrapI(_tm[_field] + d, LO[_field], hi[_field]);
  if (_tm[2] > daysIn(_tm[0], _tm[1])) _tm[2] = daysIn(_tm[0], _tm[1]);

  if (_btn.shortPress(BTN_ID_MODE)) {
    _lcd.cursorOff();
    _screen = SC_MENU;
    _lcd.clear();
    return;
  }
  if (_btn.shortPress(BTN_ID_SELECT)) {
    if (++_field > 4) {
      _rtc.adjust(DateTime(_tm[0], _tm[1], _tm[2], _tm[3], _tm[4], 0));
      _sch.syncToNow(_rtc.now());
      showMsg("Time saved", "", 1200);
      _screen = SC_MENU;
      return;
    }
  }

  _lcd.line(0, "Set time SEL=next");
  _lcd.linef(1, "%04d-%02d-%02d %02d:%02d", _tm[0], _tm[1], _tm[2], _tm[3], _tm[4]);
  _lcd.cursorAt(COLS[_field], 1);
}

// ---------------------------------------------------------------------
//  Calibrate carousel step time
// ---------------------------------------------------------------------
void Maintenance::doCalibrate() {
  int8_t d = delta();
  if (d) _calMs = constrain((int)_calMs + d * 10, 100, 3000);

  if (_btn.shortPress(BTN_ID_MODE)) {       // save & leave
    _dsp.setStepMs(_calMs);
    _dsp.saveSettings();
    showMsg("Step time saved", "", 1200);
    _screen = SC_MENU;
    return;
  }
  if (_btn.shortPress(BTN_ID_SELECT)) {     // test one step with this value
    _dsp.setStepMs(_calMs);
    _dsp.stepOnce();
    return;
  }

  _lcd.line(0, "Step ms (1/7 turn)");
  _lcd.linef(1, "%4u  SEL=test", _calMs);
}
