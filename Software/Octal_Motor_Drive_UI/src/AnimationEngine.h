#pragma once
// =============================================================================
//  AnimationEngine.h -- drives motor-byte outputs from keyframe animation tables
// =============================================================================

#include <Arduino.h>
#include "Config.h"
#include "MotorControlProtocol.h"
#include "Animations.h"

class AnimationEngine {
public:
    void begin();
    void selectPattern(uint8_t idx);
    void setSpeedScale(uint8_t percent);
    void stop();
    bool update(uint32_t nowMs);

    // Pointer to the current motor speed array (NUM_MOTORS elements, motor-byte encoding).
    const uint8_t* getSpeeds() const { return _speeds; }
    uint8_t selectedIdx() const { return _selectedIdx; }
    bool isRunning() const { return _running; }

private:
    uint8_t  _selectedIdx  = 0;
    uint8_t  _frameIdx     = 0;
    uint32_t _frameStartMs = 0;
    uint8_t  _speedScale   = 100;
    bool     _running      = false;
    bool     _newPattern   = false;
    bool     _outputDirty  = false;
    uint8_t  _speeds[NUM_MOTORS];

    void _applyFrameSpeeds(const uint8_t source[NUM_MOTORS]);
    void _applySpeedScalar();
};
