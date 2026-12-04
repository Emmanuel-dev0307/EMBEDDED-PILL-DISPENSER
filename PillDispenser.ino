/*
 * ESP32 Automatic Pill Dispenser  -  7 chambers
 * ------------------------------------------------------------------
 *  Hardware : ESP32 DevKit V1, DS3231 RTC, 16x2 I2C LCD,
 *             360 deg continuous servo (carousel), 90 deg servo (latch),
 *             7 chamber IR sensors + 1 tray IR sensor, 4 buttons, buzzer
 *
 *  Libraries (Library Manager):
 *     - RTClib            (Adafruit)
 *     - LiquidCrystal_I2C (Frank de Brabander)
 *     - ESP32Servo        (Kevin Harrington / John K. Bennett)
 *     Preferences is built into the ESP32 core.
 *
 *  Modes
 *     AUTO         normal operation: clock, next dose, automatic dispensing
 *     SLEEP        display off, still watches the clock and dispenses doses
 *     MAINTENANCE  scheduling, presets, tests, time set, calibration, homing
 *                  (automatic dispensing is paused)
 *
 *  Buttons
 *     MODE short   AUTO <-> SLEEP        MODE long (1.5 s)  AUTO -> MAINTENANCE
 *     Any button wakes SLEEP -> AUTO
 *     UP / DOWN / SELECT navigate and edit in MAINTENANCE; MODE = back
 */

#include <Wire.h>
#include <RTClib.h>

#include "Config.h"
#include "Display.h"
#include "Buttons.h"
#include "Schedule.h"
#include "Dispenser.h"
#include "Maintenance.h"

enum Mode : uint8_t { MODE_SLEEP, MODE_AUTO, MODE_MAINT };

RTC_DS3231      rtc;
Display         lcd;
Buttons         buttons;
ScheduleManager schedule;
Dispenser       dispenser;
Maintenance     maintenance(lcd, buttons, dispenser, schedule, rtc);

Mode     mode = MODE_AUTO;
DateTime now_;
uint32_t lastRtcRead = 0;
uint32_t lastActivity = 0;
uint32_t resultUntil = 0;
uint32_t lastBeep = 0;

// ---------------------------------------------------------------------
//  Buzzer
// ---------------------------------------------------------------------
void beep(uint8_t count, uint16_t onMs, uint16_t offMs) {
  for (uint8_t i = 0; i < count; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(onMs);
    digitalWrite(BUZZER_PIN, LOW);
    if (i + 1 < count) delay(offMs);
  }
}

// ---------------------------------------------------------------------
//  Mode switching
// ---------------------------------------------------------------------
void setMode(Mode m) {
  mode = m;
  buttons.clear();
  lastActivity = millis();

  switch (m) {
    case MODE_SLEEP:
      lcd.cursorOff();
      lcd.backlight(false);
      setCpuFrequencyMhz(80);
      Serial.println(F("[mode] SLEEP"));
      break;
    case MODE_AUTO:
      setCpuFrequencyMhz(160);
      lcd.backlight(true);
      lcd.cursorOff();
      lcd.clear();
      Serial.println(F("[mode] AUTO"));
      break;
    case MODE_MAINT:
      setCpuFrequencyMhz(160);
      lcd.backlight(true);
      maintenance.enter();
      Serial.println(F("[mode] MAINTENANCE"));
      break;
  }
}

// ---------------------------------------------------------------------
//  Scheduled dispensing (used by AUTO and SLEEP)
// ---------------------------------------------------------------------
void checkSchedule() {
  if (dispenser.busy() || (int32_t)(millis() - resultUntil) < 0) return;

  int8_t i = schedule.findDue(now_);
  if (i < 0) return;

  DoseEntry& e = schedule.entry(i);
  uint8_t chamber = constrain(e.chamber, 1, NUM_CHAMBERS) - 1;
  schedule.markDone(i, now_);          // mark first so a reboot can't double-dose

  lcd.backlight(true);
  Serial.printf("[dose] slot %d -> chamber %u\n", i + 1, chamber + 1);
  dispenser.startDispense(chamber);
}

void handleFinished() {
  if (!dispenser.consumeFinished()) return;

  Dispenser::Result r = dispenser.result();
  resultUntil = millis() + RESULT_SHOW_MS;
  Serial.printf("[dose] chamber %u: %s\n", dispenser.activeChamber() + 1,
                Dispenser::resultText(r));

  if (r == Dispenser::RES_OK) beep(2, 100, 80);
  else                        beep(3, 400, 200);
}

void reminderBeep() {
  if (dispenser.state() == Dispenser::WAIT_TAKEN && millis() - lastBeep > 3000) {
    lastBeep = millis();
    beep(1, 80, 0);
  }
}

// ---------------------------------------------------------------------
//  Screens
// ---------------------------------------------------------------------
const char* phaseText(Dispenser::State s) {
  switch (s) {
    case Dispenser::ROTATING:    return "rotating";
    case Dispenser::SETTLE:      return "checking";
    case Dispenser::WAIT_DROP:
    case Dispenser::LATCH_CLOSE: return "dropping";
    case Dispenser::WAIT_TAKEN:  return "TAKE PILL!";
    default:                     return "...";
  }
}

void drawDispenseOrResult() {
  if (dispenser.busy()) {
    lcd.line(0, "DISPENSING");
    lcd.linef(1, "Ch %u: %s", dispenser.activeChamber() + 1, phaseText(dispenser.state()));
  } else {
    lcd.linef(0, "Chamber %u", dispenser.activeChamber() + 1);
    lcd.line(1, Dispenser::resultText(dispenser.result()));
  }
}

void drawAuto() {
  if (dispenser.busy() || (int32_t)(millis() - resultUntil) < 0) {
    drawDispenseOrResult();
    return;
  }

  lcd.linef(0, "AUTO  %02u:%02u:%02u", now_.hour(), now_.minute(), now_.second());

  // Chambers that have a scheduled dose but are empty
  char empty[17] = "";
  uint8_t n = 0;
  bool seen[NUM_CHAMBERS] = {false};
  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
    DoseEntry& e = schedule.entry(i);
    uint8_t c = constrain(e.chamber, 1, NUM_CHAMBERS) - 1;
    if (e.enabled && !seen[c] && !dispenser.chamberHasPill(c)) {
      seen[c] = true;
      n += snprintf(empty + n, sizeof(empty) - n, "%u ", c + 1);
    }
  }

  bool showRefill = (n > 0) && ((millis() / 3000) % 2 == 1);
  if (showRefill) {
    lcd.linef(1, "Refill: %s", empty);
  } else {
    uint32_t mins = 0;
    int8_t idx = schedule.nextDue(now_, mins);
    if (idx < 0) {
      lcd.line(1, "No doses set");
    } else {
      DoseEntry& e = schedule.entry(idx);
      if (mins >= 1440) lcd.linef(1, "Nx C%u %02u:%02u +%lud", e.chamber, e.hour, e.minute, mins / 1440);
      else              lcd.linef(1, "Next C%u  %02u:%02u", e.chamber, e.hour, e.minute);
    }
  }
}

// ---------------------------------------------------------------------
//  Mode loops
// ---------------------------------------------------------------------
void runAuto() {
  checkSchedule();

  if (dispenser.busy()) {
    buttons.shortPress(BTN_ID_MODE);       // ignore mode changes mid-dispense
    buttons.longPress(BTN_ID_MODE);
    lastActivity = millis();
  } else {
    if (buttons.longPress(BTN_ID_MODE))  { setMode(MODE_MAINT); return; }
    if (buttons.shortPress(BTN_ID_MODE)) { setMode(MODE_SLEEP); return; }
    if (AUTO_SLEEP_MS > 0 && (millis() - lastActivity) > AUTO_SLEEP_MS &&
        (int32_t)(millis() - resultUntil) >= 0) {
      setMode(MODE_SLEEP);
      return;
    }
  }
  drawAuto();
}

void runSleep() {
  if (buttons.anyActivity()) { setMode(MODE_AUTO); return; }

  checkSchedule();

  if (dispenser.busy() || (int32_t)(millis() - resultUntil) < 0) {
    lcd.backlight(true);                   // show the dose while it happens
    drawDispenseOrResult();
  } else {
    lcd.backlight(false);
  }
}

void runMaint() {
  maintenance.update(now_);
  if (maintenance.exitRequested()) setMode(MODE_AUTO);
}

// ---------------------------------------------------------------------
//  Arduino entry points
// ---------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  lcd.begin();
  lcd.line(0, "Pill Dispenser");
  lcd.line(1, "Starting...");

  while (!rtc.begin()) {                   // DS3231 on the shared I2C bus
    lcd.line(0, "RTC ERROR");
    lcd.line(1, "Check wiring");
    delay(1000);
  }
  if (rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));   // fallback: compile time
    lcd.line(0, "RTC reset!");
    lcd.line(1, "Set time in MAINT");
    beep(2, 150, 100);
    delay(2500);
  }

  buttons.begin();
  schedule.begin();
  dispenser.begin();

  now_ = rtc.now();
  lastActivity = millis();
  setMode(MODE_AUTO);
}

void loop() {
  buttons.update();
  dispenser.update();

  if (millis() - lastRtcRead >= 200) {
    now_ = rtc.now();
    lastRtcRead = millis();
  }
  if (buttons.anyActivity()) lastActivity = millis();

  if (mode != MODE_MAINT) {
    handleFinished();
    reminderBeep();
  }

  switch (mode) {
    case MODE_AUTO:  runAuto();  break;
    case MODE_SLEEP: runSleep(); break;
    case MODE_MAINT: runMaint(); break;
  }

  delay((mode == MODE_SLEEP && !dispenser.busy()) ? 40 : 5);
}
