#pragma once
// =============================================================================
//  MotorPWM.h — 25 kHz PWM generation for 8 DRV8871 motor drivers
//
//  Uses the arduino-pico analogWrite / analogWriteFreq / analogWriteRange API
//  which maps directly onto the RP2040 hardware PWM slices.
//
//  Each motor N occupies one PWM slice:
//    IN1 = GPIO(N*2)   — Slice N channel A
//    IN2 = GPIO(N*2+1) — Slice N channel B
// =============================================================================

#include <Arduino.h>
#include "Config.h"
#include "MotorControlProtocol.h"

class MotorPWM {
public:
    // Configure all 16 PWM outputs at 25 kHz.  Call once during setup().
    static void begin();

    // Set motor speed.  idx: 0-7.  speed: DMX-style uint8_t.
    //   0 = full reverse, 127 (MCP_SPEED_IDLE) = coast, 255 = full forward.
    static void setMotor(uint8_t idx, uint8_t speed);

    // Zero all 16 PWM outputs immediately (coast all motors).
    static void stopAll();

    // Last commanded speed for each motor (DMX encoding).  Updated by setMotor/stopAll.
    static uint8_t speeds[NUM_MOTORS];
};
