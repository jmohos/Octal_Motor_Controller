#pragma once
// =============================================================================
//  Config.h — RP2040 PWM Coprocessor pin assignments and constants
// =============================================================================
#include <Arduino.h>

// ---------------------------------------------------------------------------
// PWM outputs — GPIO0-15, two pins per motor (IN1=even, IN2=odd)
// Each pair maps to one RP2040 PWM slice (A and B channels).
//   Motor N → IN1 = GPIO (N*2),  IN2 = GPIO (N*2 + 1)
//   Slice N → CH_A = IN1,        CH_B = IN2
// ---------------------------------------------------------------------------
//  Motor  IN1  IN2  Slice
//    1     0    1     0
//    2     2    3     1
//    3     4    5     2
//    4     6    7     3
//    5     8    9     4
//    6    10   11     5
//    7    12   13     6
//    8    14   15     7

// ---------------------------------------------------------------------------
// Endstop inputs — active-low (switch pulls to GND), internal pull-up enabled
//   Motor  Endstop GPIO
//    1       16
//    2       17
//    3       18
//    4       19
//    5       20
//    6       21
//    7       22
//    8       28     ← GPIO23-25 not on Pico header; skip to 28
// ---------------------------------------------------------------------------
static const uint8_t ENDSTOP_PINS[8] = { 16, 17, 18, 19, 20, 21, 22, 28 };

// ---------------------------------------------------------------------------
// I2C slave (I2C1 peripheral)
// ---------------------------------------------------------------------------
#define I2C_SDA_PIN   26
#define I2C_SCL_PIN   27

// ---------------------------------------------------------------------------
// PWM parameters
// ---------------------------------------------------------------------------
// analogWriteFreq / analogWriteRange are global in arduino-pico.
// wrap = range = 4999 → 5000 steps → 125 MHz / 5000 = 25 kHz
#define PWM_FREQ_HZ   25000
#define PWM_WRAP      4999    // duty range: 0 … PWM_WRAP (inclusive)

// ---------------------------------------------------------------------------
// Safety watchdog
// If no valid I2C speed command is received within this window all PWM
// outputs are zeroed by Core 1.
// ---------------------------------------------------------------------------
#define WATCHDOG_TIMEOUT_MS  5000

// ---------------------------------------------------------------------------
// Motor count — must equal MCP_NUM_MOTORS in MotorControlProtocol.h
// ---------------------------------------------------------------------------
#define NUM_MOTORS  8

// ---------------------------------------------------------------------------
// Status LED
// Pico:   GPIO25 (direct)
// Pico W: driven via CYW43439 WiFi chip — LED_BUILTIN abstracts both.
// ---------------------------------------------------------------------------
#define STATUS_LED_PIN  LED_BUILTIN
