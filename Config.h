#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// =====================================================================
//  PIN MAP  (ESP32 DevKit V1, 30-pin)
// =====================================================================
#define NUM_CHAMBERS 7

// One IR sensor per chamber (detects "pill present"), chamber 1..7
static const uint8_t CHAMBER_IR_PINS[NUM_CHAMBERS] = {32, 33, 25, 26, 27, 14, 13};
#define TRAY_IR_PIN        34   // input-only pin, fine for a sensor output

#define CAROUSEL_SERVO_PIN 18   // 360 deg (continuous rotation) servo
#define LATCH_SERVO_PIN    19   // 90 deg latch servo

#define I2C_SDA_PIN        21   // shared by DS3231 RTC + LCD backpack
#define I2C_SCL_PIN        22

#define PIN_BTN_UP         4
#define PIN_BTN_DOWN       16
#define PIN_BTN_SELECT     17
#define PIN_BTN_MODE       23
#define BUZZER_PIN         5    // active buzzer

// =====================================================================
//  LCD / IR
// =====================================================================
#define LCD_I2C_ADDR 0x27       // try 0x3F if the screen stays blank
#define LCD_COLS     16
#define LCD_ROWS     2

// Most IR obstacle modules (FC-51 etc.) pull OUT LOW when something is detected
#define IR_ACTIVE_LEVEL LOW

// =====================================================================
//  CAROUSEL (continuous rotation servo, open-loop timed stepping)
// =====================================================================
#define CAROUSEL_STOP_US   1500   // pulse width that stops the servo
#define CAROUSEL_SPEED_US  120    // added to / subtracted from STOP while moving
#define CAROUSEL_DIR       1      // +1 or -1: flip if it spins the wrong way
#define DEFAULT_STEP_MS    700    // time for 1/7 revolution (calibrate in MAINTENANCE)

// =====================================================================
//  LATCH (standard 90 deg servo)
// =====================================================================
#define LATCH_CLOSED_DEG   0
#define LATCH_OPEN_DEG     90

// =====================================================================
//  DISPENSING TIMINGS
// =====================================================================
#define SETTLE_MS            400UL      // wait after carousel stops
#define LATCH_MOVE_MS        450UL      // time for latch to finish moving
#define DROP_TIMEOUT_MS      3000UL     // wait for pill to reach tray
#define MAX_DROP_ATTEMPTS    3          // latch cycles before reporting "no drop"
#define TAKE_TIMEOUT_MS      300000UL   // 5 min to take the pill from the tray
#define TRAY_DEBOUNCE_SAMPLES 3         // x10 ms

// =====================================================================
//  SCHEDULING
// =====================================================================
#define MAX_SCHEDULES   14
#define NUM_PRESETS     3
#define GRACE_MINUTES   15        // late-dose catch-up window (e.g. after MAINTENANCE)

// =====================================================================
//  UI
// =====================================================================
#define AUTO_SLEEP_MS        120000UL  // AUTO -> SLEEP after this idle time, 0 = never
#define RESULT_SHOW_MS       6000UL
#define BTN_DEBOUNCE_MS      30
#define BTN_LONG_MS          1500
#define BTN_REPEAT_DELAY_MS  500
#define BTN_REPEAT_MS        120

#endif
