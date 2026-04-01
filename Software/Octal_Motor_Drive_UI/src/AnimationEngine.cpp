#include "AnimationEngine.h"
#include <string.h>

void AnimationEngine::_applyFrameSpeeds(const uint8_t source[NUM_MOTORS]) {
    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        int16_t delta = (int16_t)source[i] - (int16_t)MCP_SPEED_IDLE;
        int16_t scaledDelta = (delta * (int16_t)_speedScale) / 100;
        int16_t scaled = (int16_t)MCP_SPEED_IDLE + scaledDelta;

        if (scaled < 0) {
            scaled = 0;
        } else if (scaled > 255) {
            scaled = 255;
        }

        _speeds[i] = (uint8_t)scaled;
    }
}

void AnimationEngine::begin() {
    memset(_speeds, MCP_SPEED_IDLE, sizeof(_speeds));
    _speedScale = 100;
    _running = false;
    _newPattern = false;
    _outputDirty = false;
}

void AnimationEngine::selectPattern(uint8_t idx) {
    if (idx >= ANIM_PATTERN_COUNT) idx = 0;
    _selectedIdx = idx;
    _frameIdx = 0;
    _running = true;
    _newPattern = true;
    _frameStartMs = 0;
}

void AnimationEngine::setSpeedScale(uint8_t percent) {
    if (percent > 200) percent = 200;
    if (_speedScale != percent) {
        _outputDirty = true;
    }
    _speedScale = percent;
}

void AnimationEngine::stop() {
    _running = false;
    _outputDirty = false;
    memset(_speeds, MCP_SPEED_IDLE, sizeof(_speeds));
}

bool AnimationEngine::update(uint32_t nowMs) {
    if (!_running) return false;

    const AnimPattern& pat = ANIM_PATTERNS[_selectedIdx];
    if (pat.count == 0) return false;

    if (_newPattern) {
        _newPattern = false;
        _frameStartMs = nowMs;
        _applyFrameSpeeds(pat.frames[0].speeds);
        return true;
    }

    if (_outputDirty) {
        _outputDirty = false;
        _applyFrameSpeeds(pat.frames[_frameIdx].speeds);
        return true;
    }

    if (nowMs - _frameStartMs >= pat.frames[_frameIdx].durationMs) {
        _frameIdx = (_frameIdx + 1) % pat.count;
        _frameStartMs = nowMs;
        _applyFrameSpeeds(pat.frames[_frameIdx].speeds);
        return true;
    }

    return false;
}
