#pragma once
// =============================================================================
//  EndstopMonitor.h — debounced endstop input reading
//
//  All 8 endstop inputs are active-low (switch shorts pin to GND).
//  Internal pull-ups are enabled; a triggered endstop reads LOW.
//
//  poll() must be called regularly from the main loop (≥ every 5 ms is
//  sufficient for reliable debounce at 3-count threshold).
//
//  Latch register:
//    Bits are set whenever an endstop transitions from clear → triggered.
//    popLatch() returns the accumulated bits and clears the register atomically.
//    Use this for event-driven reporting to the ESP32.
// =============================================================================

#include <Arduino.h>
#include "Config.h"

class EndstopMonitor {
public:
    // Configure all endstop pins as INPUT_PULLUP.  Call once during setup().
    static void begin();

    // Sample all pins, run debounce, update live and latch registers.
    // Call from the main loop; safe to call from Core 0 only.
    static void poll();

    // Current debounced bitmask.  Bit N = 1 → motor (N+1) endstop triggered.
    static uint8_t getLive();

    // Return accumulated latch bits and clear the latch register.
    // Atomic: interrupts are disabled briefly during the read-clear.
    static uint8_t popLatch();

private:
    static uint8_t  _live;
    static uint8_t  _latch;
    static uint8_t  _count[NUM_MOTORS];   // debounce counter per input

    // Number of consecutive matching samples required to accept a state change.
    static constexpr uint8_t DEBOUNCE_COUNT = 3;
};
