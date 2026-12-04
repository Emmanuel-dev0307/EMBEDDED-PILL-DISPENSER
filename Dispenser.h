#ifndef DISPENSER_H
#define DISPENSER_H

#include <Arduino.h>
#include <ESP32Servo.h>
#include <Preferences.h>
#include "Config.h"

// Non-blocking dispense engine.
//
//   rotate carousel -> settle -> check chamber IR -> open latch ->
//   wait for tray IR (pill dropped) -> close latch -> wait until pill is taken
//
// Call update() every loop().
class Dispenser {
 public:
  enum State : uint8_t {
    IDLE, ROTATING, SETTLE, WAIT_DROP, LATCH_CLOSE, WAIT_TAKEN
  };
  enum Result : uint8_t {
    RES_NONE, RES_OK, RES_EMPTY, RES_NO_DROP, RES_NOT_TAKEN, RES_TRAY_FULL, RES_ABORTED
  };

  void begin();
  void update();

  // ---- jobs (chamber is 0-based: 0..NUM_CHAMBERS-1) ----
  bool startDispense(uint8_t chamber);   // full dispense cycle
  bool startMove(uint8_t chamber);       // just rotate the carousel there
  bool stepOnce();                       // rotate exactly one chamber step
  void testLatch();                      // blocking open/close (~1.3 s)
  void abort();

  // ---- status ----
  bool    busy() const { return _state != IDLE; }
  State   state() const { return _state; }
  Result  result() const { return _result; }
  uint8_t activeChamber() const { return _chamber; }
  bool    consumeFinished() { bool f = _finished; _finished = false; return f; }
  static const char* resultText(Result r);

  // ---- sensors ----
  bool chamberHasPill(uint8_t c) const;
  bool trayHasPill() const { return _trayStable; }

  // ---- carousel position / calibration ----
  uint8_t  position() const { return _pos; }
  void     setHome();                    // current position == chamber 1
  uint16_t stepMs() const { return _stepMs; }
  void     setStepMs(uint16_t ms) { _stepMs = ms; }
  void     saveSettings();

 private:
  void enter(State s) { _state = s; _t0 = millis(); }
  void finish(Result r);
  void startRotate(uint8_t steps, bool thenDispense);
  void stopCarousel();
  void openLatch();
  void closeLatch();
  static bool readIR(uint8_t pin) { return digitalRead(pin) == IR_ACTIVE_LEVEL; }

  Servo _carousel;
  Servo _latch;
  Preferences _prefs;

  State  _state = IDLE;
  Result _result = RES_NONE;
  bool   _finished = false;

  uint8_t  _chamber = 0;
  uint8_t  _pos = 0;
  uint16_t _stepMs = DEFAULT_STEP_MS;

  uint8_t  _rotSteps = 0;
  uint32_t _rotMs = 0;
  bool     _thenDispense = false;

  uint32_t _t0 = 0;
  uint8_t  _attempts = 0;
  bool     _dropped = false;
  bool     _clearing = false;
  uint32_t _clearSince = 0;

  bool     _trayStable = false;
  uint8_t  _trayCnt = 0;
  uint32_t _lastSample = 0;
};

#endif
