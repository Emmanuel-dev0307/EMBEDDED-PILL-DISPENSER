#include "Dispenser.h"

void Dispenser::begin() {
  for (uint8_t i = 0; i < NUM_CHAMBERS; i++) pinMode(CHAMBER_IR_PINS[i], INPUT_PULLUP);
  pinMode(TRAY_IR_PIN, INPUT);              // GPIO34 has no internal pull-up

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  _latch.setPeriodHertz(50);
  _carousel.setPeriodHertz(50);
  _latch.attach(LATCH_SERVO_PIN, 500, 2400);
  closeLatch();                             // latch stays powered to hold closed

  _prefs.begin("dispenser", false);
  _pos    = _prefs.getUChar("pos", 0) % NUM_CHAMBERS;
  _stepMs = _prefs.getUShort("stepms", DEFAULT_STEP_MS);

  _trayStable = readIR(TRAY_IR_PIN);
  _state = IDLE;
}

// ---------------------------------------------------------------------
//  Low-level helpers
// ---------------------------------------------------------------------
void Dispenser::openLatch()  { _latch.write(LATCH_OPEN_DEG); }
void Dispenser::closeLatch() { _latch.write(LATCH_CLOSED_DEG); }

void Dispenser::stopCarousel() {
  if (_carousel.attached()) {
    _carousel.writeMicroseconds(CAROUSEL_STOP_US);
    delay(20);
    _carousel.detach();                     // no jitter / no idle current
  }
}

bool Dispenser::chamberHasPill(uint8_t c) const {
  if (c >= NUM_CHAMBERS) return false;
  return readIR(CHAMBER_IR_PINS[c]);
}

void Dispenser::setHome() {
  _pos = 0;
  saveSettings();
}

void Dispenser::saveSettings() {
  _prefs.putUChar("pos", _pos);
  _prefs.putUShort("stepms", _stepMs);
}

const char* Dispenser::resultText(Result r) {
  switch (r) {
    case RES_OK:        return "Dose OK";
    case RES_EMPTY:     return "Chamber EMPTY!";
    case RES_NO_DROP:   return "Pill not dropped";
    case RES_NOT_TAKEN: return "Pill NOT taken!";
    case RES_TRAY_FULL: return "Tray not empty";
    case RES_ABORTED:   return "Aborted";
    default:            return "";
  }
}

// ---------------------------------------------------------------------
//  Jobs
// ---------------------------------------------------------------------
void Dispenser::startRotate(uint8_t steps, bool thenDispense) {
  _thenDispense = thenDispense;
  _rotSteps = steps;
  _dropped = false;

  if (steps == 0) {
    if (thenDispense) enter(SETTLE);
    else finish(RES_OK);
    return;
  }
  _rotMs = (uint32_t)steps * _stepMs;
  _carousel.attach(CAROUSEL_SERVO_PIN, 500, 2400);
  _carousel.writeMicroseconds(CAROUSEL_STOP_US + CAROUSEL_DIR * CAROUSEL_SPEED_US);
  enter(ROTATING);
}

bool Dispenser::startDispense(uint8_t chamber) {
  if (busy() || chamber >= NUM_CHAMBERS) return false;
  _chamber = chamber;
  _result = RES_NONE;
  if (trayHasPill()) {                      // previous pill still in tray
    finish(RES_TRAY_FULL);
    return false;
  }
  startRotate((chamber + NUM_CHAMBERS - _pos) % NUM_CHAMBERS, true);
  return true;
}

bool Dispenser::startMove(uint8_t chamber) {
  if (busy() || chamber >= NUM_CHAMBERS) return false;
  _chamber = chamber;
  _result = RES_NONE;
  startRotate((chamber + NUM_CHAMBERS - _pos) % NUM_CHAMBERS, false);
  return true;
}

bool Dispenser::stepOnce() {
  if (busy()) return false;
  _result = RES_NONE;
  startRotate(1, false);
  return true;
}

void Dispenser::testLatch() {
  if (busy()) return;
  openLatch();
  delay(800);
  closeLatch();
  delay(LATCH_MOVE_MS);
}

void Dispenser::abort() {
  if (!busy()) return;
  finish(RES_ABORTED);
}

void Dispenser::finish(Result r) {
  stopCarousel();
  closeLatch();
  _result = r;
  _finished = true;
  _state = IDLE;
}

// ---------------------------------------------------------------------
//  State machine
// ---------------------------------------------------------------------
void Dispenser::update() {
  uint32_t now = millis();

  // Debounced tray sensor (sampled every 10 ms)
  if (now - _lastSample >= 10) {
    _lastSample = now;
    bool raw = readIR(TRAY_IR_PIN);
    if (raw == _trayStable) {
      _trayCnt = 0;
    } else if (++_trayCnt >= TRAY_DEBOUNCE_SAMPLES) {
      _trayStable = raw;
      _trayCnt = 0;
    }
  }

  switch (_state) {
    case IDLE:
      break;

    case ROTATING:
      if (now - _t0 >= _rotMs) {
        stopCarousel();
        _pos = (_pos + _rotSteps) % NUM_CHAMBERS;
        saveSettings();
        if (_thenDispense) enter(SETTLE);
        else finish(RES_OK);
      }
      break;

    case SETTLE:
      if (now - _t0 >= SETTLE_MS) {
        if (!chamberHasPill(_chamber)) {
          finish(RES_EMPTY);
        } else {
          _attempts = 0;
          _dropped = false;
          openLatch();
          enter(WAIT_DROP);
        }
      }
      break;

    case WAIT_DROP:
      if (trayHasPill()) {                  // pill landed in the tray
        _dropped = true;
        closeLatch();
        enter(LATCH_CLOSE);
      } else if (now - _t0 >= DROP_TIMEOUT_MS) {
        _dropped = false;
        closeLatch();
        enter(LATCH_CLOSE);
      }
      break;

    case LATCH_CLOSE:
      if (now - _t0 >= LATCH_MOVE_MS) {
        if (_dropped) {
          _clearing = false;
          enter(WAIT_TAKEN);
        } else if (++_attempts < MAX_DROP_ATTEMPTS) {
          openLatch();                      // retry
          enter(WAIT_DROP);
        } else {
          finish(RES_NO_DROP);
        }
      }
      break;

    case WAIT_TAKEN:
      if (!trayHasPill()) {
        if (!_clearing) { _clearing = true; _clearSince = now; }
        if (now - _clearSince >= 1000) finish(RES_OK);   // tray empty for 1 s
      } else {
        _clearing = false;
        if (now - _t0 >= TAKE_TIMEOUT_MS) finish(RES_NOT_TAKEN);
      }
      break;
  }
}
