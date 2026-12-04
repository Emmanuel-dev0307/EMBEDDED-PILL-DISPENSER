#include "Schedule.h"

static const char* NVS_NS = "pilldisp";

void ScheduleManager::begin() {
  _prefs.begin(NVS_NS, false);
  size_t len = _prefs.getBytesLength("sched");
  if (len == sizeof(_entries)) {
    _prefs.getBytes("sched", _entries, sizeof(_entries));
  } else {
    clearAll();
    save();
  }
}

void ScheduleManager::clearAll() {
  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
    _entries[i].enabled  = 0;
    _entries[i].chamber  = 1;
    _entries[i].hour     = 8;
    _entries[i].minute   = 0;
    _entries[i].daysMask = DAYS_ALL;
    _entries[i].lastDay  = 0;
  }
}

void ScheduleManager::save() {
  _prefs.putBytes("sched", _entries, sizeof(_entries));
}

void ScheduleManager::presetKey(uint8_t slot, char* out) {
  snprintf(out, 12, "preset%u", slot);
}

bool ScheduleManager::presetExists(uint8_t slot) {
  if (slot >= NUM_PRESETS) return false;
  char key[12];
  presetKey(slot, key);
  return _prefs.getBytesLength(key) == sizeof(_entries);
}

bool ScheduleManager::savePreset(uint8_t slot) {
  if (slot >= NUM_PRESETS) return false;
  DoseEntry tmp[MAX_SCHEDULES];
  memcpy(tmp, _entries, sizeof(tmp));
  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) tmp[i].lastDay = 0;
  char key[12];
  presetKey(slot, key);
  return _prefs.putBytes(key, tmp, sizeof(tmp)) == sizeof(tmp);
}

bool ScheduleManager::loadPreset(uint8_t slot) {
  if (!presetExists(slot)) return false;
  char key[12];
  presetKey(slot, key);
  _prefs.getBytes(key, _entries, sizeof(_entries));
  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) _entries[i].lastDay = 0;
  save();
  return true;
}

int8_t ScheduleManager::findDue(const DateTime& now) {
  uint16_t nowMin = now.hour() * 60 + now.minute();
  uint32_t today  = dayNumber(now);
  uint8_t  dow    = now.dayOfTheWeek();           // 0 = Sunday

  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
    const DoseEntry& e = _entries[i];
    if (!e.enabled) continue;
    if (!(e.daysMask & (1 << dow))) continue;
    if (e.lastDay == today) continue;
    int16_t em   = e.hour * 60 + e.minute;
    int16_t diff = (int16_t)nowMin - em;
    if (diff >= 0 && diff <= GRACE_MINUTES) return i;
  }
  return -1;
}

int8_t ScheduleManager::nextDue(const DateTime& now, uint32_t& minutesUntil) {
  int8_t best = -1;
  int32_t bestMin = 0x7FFFFFFF;
  int16_t nowMin = now.hour() * 60 + now.minute();
  uint32_t today = dayNumber(now);

  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
    const DoseEntry& e = _entries[i];
    if (!e.enabled) continue;
    int16_t em = e.hour * 60 + e.minute;
    for (uint8_t d = 0; d <= 7; d++) {
      uint8_t dow = (now.dayOfTheWeek() + d) % 7;
      if (!(e.daysMask & (1 << dow))) continue;
      if (d == 0 && (em < nowMin || e.lastDay == today)) continue;
      int32_t m = (int32_t)d * 1440 + em - nowMin;
      if (m < bestMin) { bestMin = m; best = i; }
      break;
    }
  }
  if (best >= 0) minutesUntil = (uint32_t)bestMin;
  return best;
}

void ScheduleManager::markDone(uint8_t i, const DateTime& now) {
  if (i >= MAX_SCHEDULES) return;
  _entries[i].lastDay = dayNumber(now);
  save();
}

void ScheduleManager::syncToNow(const DateTime& now) {
  uint16_t nowMin = now.hour() * 60 + now.minute();
  uint32_t today  = dayNumber(now);
  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
    DoseEntry& e = _entries[i];
    uint16_t em = e.hour * 60 + e.minute;
    e.lastDay = (nowMin >= em) ? today : 0;   // already passed -> skip today
  }
  save();
}

const char* ScheduleManager::daysText(uint8_t mask) {
  if (mask == DAYS_ALL)      return "ALL";
  if (mask == DAYS_WEEKDAYS) return "WKD";
  if (mask == DAYS_WEEKEND)  return "WKE";
  return "CUS";
}
