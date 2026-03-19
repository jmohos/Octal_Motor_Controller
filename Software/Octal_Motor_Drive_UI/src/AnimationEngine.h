#pragma once
// =============================================================================
//  AnimationEngine.h — Drives motor speeds from keyframe animation tables
//
//  Usage:
//    AnimationEngine anim;
//    anim.begin();                           // call once in setup()
//    anim.selectPattern(0);                  // start playing pattern 0
//    // in loop():
//    if (anim.update(millis())) {
//        for (uint8_t i = 0; i < NUM_MOTORS; i++)
//            motors.setMotor(i, anim.getSpeeds()[i]);
//    }
// =============================================================================

#include <Arduino.h>
#include "Config.h"
#include "MotorControlProtocol.h"
#include "Animations.h"

class AnimationEngine {
public:
    // Call once during setup to seed the internal state.
    void begin();

    // Select and start playing a pattern by index (0-based into ANIM_PATTERNS).
    // Resets frame index to 0 and applies the first frame on the next update().
    void selectPattern(uint8_t idx);

    // Stop playback and zero all outputs.
    void stop();

    // Call every loop().  Advances the frame if the current frame has expired.
    // Returns true whenever the motor speeds have changed (first call after
    // selectPattern, or on each frame transition).  When false, no write needed.
    bool update(uint32_t nowMs);

    // Pointer to the current motor speed array (NUM_MOTORS elements, DMX encoding).
    const uint8_t* getSpeeds() const { return _speeds; }

    // Index of the currently selected pattern.
    uint8_t selectedIdx() const { return _selectedIdx; }

    // True if a pattern is actively running.
    bool isRunning() const { return _running; }

private:
    uint8_t  _selectedIdx  = 0;
    uint8_t  _frameIdx     = 0;
    uint32_t _frameStartMs = 0;
    bool     _running      = false;
    bool     _newPattern   = false;   // true after selectPattern until first update
    uint8_t  _speeds[NUM_MOTORS];
};
