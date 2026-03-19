/*
  RP2040 PWM Coprocessor — Pico Motor PWM
  ========================================
  Acts as an I2C slave (address 0x40) driven by the ESP32 CYD master.
  Generates 25 kHz PWM on 16 GPIO outputs for 8 DRV8871 motor drivers.
  Monitors 8 active-low endstop inputs with debounce and latch registers.

  Core assignment:
    Core 0 — I2C slave ISR (Wire1 callbacks), endstop polling, PWM updates
    Core 1 — Watchdog: stops all motors if no I2C command within 5 seconds

  See Config.h for pin assignments.
  See MotorControlProtocol.h for the I2C register map.
*/

#include <Arduino.h>
#include "Config.h"
#include "MotorPWM.h"
#include "EndstopMonitor.h"
#include "I2CSlave.h"

// ---------------------------------------------------------------------------
// Core 1 — watchdog loop
// ---------------------------------------------------------------------------
void setup1() {
    // Nothing — Core 1 starts after Core 0 setup() completes
}

void loop1() {
    // If the master has gone silent, coast all motors.
    if (millis() - I2CSlave::lastCmdMs > WATCHDOG_TIMEOUT_MS) {
        MotorPWM::stopAll();
    }

    // Heartbeat: LED on while motors may be running (recent command), off otherwise.
    bool active = (millis() - I2CSlave::lastCmdMs <= WATCHDOG_TIMEOUT_MS);
    digitalWrite(STATUS_LED_PIN, active ? HIGH : LOW);

    delay(100);
}

// ---------------------------------------------------------------------------
// Core 0 — setup
// ---------------------------------------------------------------------------
void setup() {
    Serial.begin(115200);

    pinMode(STATUS_LED_PIN, OUTPUT);
    digitalWrite(STATUS_LED_PIN, LOW);

    MotorPWM::begin();
    EndstopMonitor::begin();
    I2CSlave::begin();

    // Seed the watchdog timestamp so Core 1 doesn't immediately stop motors
    // before the first I2C command arrives after power-on.
    I2CSlave::lastCmdMs = millis();

    Serial.println("[RP2040] PWM coprocessor ready — 25 kHz, 8 motors, 8 endstops");
}

// ---------------------------------------------------------------------------
// Core 0 — main loop
// ---------------------------------------------------------------------------
void loop() {
    // 1 Hz serial status report.
    static uint32_t lastReportMs = 0;
    uint32_t now = millis();
    if (now - lastReportMs >= 1000) {
        lastReportMs = now;
        Serial.print("[STATUS] speeds:");
        for (uint8_t i = 0; i < NUM_MOTORS; i++) {
            Serial.print(" M"); Serial.print(i + 1);
            Serial.print("=");  Serial.print(MotorPWM::speeds[i]);
        }
        Serial.print("  GPIO:");
        for (uint8_t i = 0; i < NUM_MOTORS; i++) {
            uint8_t in1 = i * 2, in2 = i * 2 + 1;
            Serial.print(" M"); Serial.print(i + 1);
            Serial.print("=["); Serial.print(in1);
            Serial.print(",");  Serial.print(in2);
            Serial.print("]");
        }
        Serial.print("  watchdog_ms=");
        Serial.println(now - I2CSlave::lastCmdMs);
    }

    // Poll endstop inputs with debounce.
    EndstopMonitor::poll();

    // Hardware interlock: immediately zero any motor whose endstop is active.
    // This runs every loop iteration so the reaction time is < 5 ms.
    uint8_t live = EndstopMonitor::getLive();
    if (live) {
        for (uint8_t i = 0; i < NUM_MOTORS; i++) {
            if (live & (1u << i)) {
                MotorPWM::setMotor(i, 0);
            }
        }
    }

    delay(1);   // yield ~1 ms to keep polling cadence reasonable
}
