#include "MotorPWM.h"

uint8_t MotorPWM::speeds[NUM_MOTORS] = {};

void MotorPWM::begin() {
    // Set global PWM frequency and duty-cycle range for all slices.
    // analogWriteFreq / analogWriteRange affect all PWM pins uniformly.
    analogWriteFreq(PWM_FREQ_HZ);   // 25 kHz
    analogWriteRange(PWM_WRAP);     // duty: 0 … 4999

    // Initialise all 16 output pins low (coast).
    for (uint8_t gpio = 0; gpio < NUM_MOTORS * 2; gpio++) {
        pinMode(gpio, OUTPUT);
        analogWrite(gpio, 0);
    }
}

void MotorPWM::setMotor(uint8_t idx, uint8_t speed) {
    if (idx >= NUM_MOTORS) return;
    speeds[idx] = speed;

    uint8_t  in1   = idx * 2;
    uint8_t  in2   = idx * 2 + 1;
    int16_t  delta = (int16_t)speed - MCP_SPEED_IDLE;  // -127 … +128

    if (delta > 0) {
        // Forward: scale 1..128 → 0..PWM_WRAP
        uint16_t duty = (delta >= 128) ? (uint16_t)PWM_WRAP
                                       : (uint16_t)delta * PWM_WRAP / 128;
        analogWrite(in1, duty);
        analogWrite(in2, 0);
    } else if (delta < 0) {
        // Reverse: scale 1..127 → 0..PWM_WRAP
        uint16_t mag  = (uint16_t)(-delta);
        uint16_t duty = (mag >= 127) ? (uint16_t)PWM_WRAP
                                     : mag * PWM_WRAP / 127;
        analogWrite(in1, 0);
        analogWrite(in2, duty);
    } else {
        // Coast: both low
        analogWrite(in1, 0);
        analogWrite(in2, 0);
    }
}

void MotorPWM::stopAll() {
    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        speeds[i] = MCP_SPEED_IDLE;
        analogWrite(i * 2,     0);
        analogWrite(i * 2 + 1, 0);
    }
}
