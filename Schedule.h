#ifndef SCHEDULE_H
#define SCHEDULE_H

#include <Arduino.h>
#include <Preferences.h>
#include <RTClib.h>
#include "Config.h"

// One scheduled dose = "at HH:MM on these days, drop one pill from chamber N"
struct DoseEntry {
  uint8_t  enabled;    // 0 / 1
  uint8_t  chamber;    // 1..NUM_CHAMBERS
  uint8_t  hour;       // 0..23
  uint8_t  minute;     // 0..59
  uint8_t  daysMask;   // bit0 = Sunday ... bit6 = Saturday
  uint32_t lastDay;    // day number of last dispense (prevents double dosing)
};

#define DAYS_ALL      0x7F
#define DAYS_WEEKDAYS 0x3E   // Mon-Fri
#define DAYS_WEEKEND  0x41   // Sun + Sat

class ScheduleManager {
 public:
  void begin();

  DoseEntry& entry(uint8_t i) { return _entries[i]; }
  void save();                         // persist working schedule to flash
  void clearAll();

  // Presets: whole schedule table copied to / from flash slots 0..NUM_PRESETS-1
  bool savePreset(uint8_t slot);
  bool loadPreset(uint8_t slot);
  bool presetExists(uint8_t slot);

  // Runtime
  int8_t findDue(const DateTime& now);                          // index or -1
  int8_t nextDue(const DateTime& now, uint32_t& minutesUntil);  // index or -1
  void markDone(uint8_t i, const DateTime& now);
  void syncToNow(const DateTime& now); // after edits: don't fire doses already past today

  static const char* daysText(uint8_t mask);

 private:
  static uint32_t dayNumber(const DateTime& n) { return n.unixtime() / 86400UL; }
  void presetKey(uint8_t slot, char* out);

  DoseEntry _entries[MAX_SCHEDULES];
  Preferences _prefs;
};

#endif
