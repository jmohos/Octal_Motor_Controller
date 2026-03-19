#include "EndstopMonitor.h"

// Static member definitions
uint8_t EndstopMonitor::_live  = 0;
uint8_t EndstopMonitor::_latch = 0;
uint8_t EndstopMonitor::_count[NUM_MOTORS] = {};

void EndstopMonitor::begin() {
    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        pinMode(ENDSTOP_PINS[i], INPUT_PULLUP);
        _count[i] = 0;
    }
    _live  = 0;
    _latch = 0;
}

void EndstopMonitor::poll() {
    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        // Active-low: LOW = triggered
        bool raw = (digitalRead(ENDSTOP_PINS[i]) == LOW);
        bool cur = (_live >> i) & 0x01;

        if (raw == cur) {
            // Stable — reset debounce counter
            _count[i] = 0;
        } else {
            // Changing — increment counter
            if (++_count[i] >= DEBOUNCE_COUNT) {
                _count[i] = 0;
                if (raw) {
                    // Rising edge (clear → triggered): set live bit and latch bit
                    _live  |=  (1u << i);
                    _latch |=  (1u << i);
                } else {
                    // Falling edge (triggered → clear): clear live bit only
                    _live  &= ~(1u << i);
                }
            }
        }
    }
}

uint8_t EndstopMonitor::getLive() {
    return _live;
}

uint8_t EndstopMonitor::popLatch() {
    // Disable interrupts briefly to make the read-clear atomic
    uint32_t saved = save_and_disable_interrupts();
    uint8_t val = _latch;
    _latch = 0;
    restore_interrupts(saved);
    return val;
}
