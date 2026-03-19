#include "AnimationEngine.h"
#include <string.h>

void AnimationEngine::begin() {
    memset(_speeds, MCP_SPEED_IDLE, sizeof(_speeds));
    _running    = false;
    _newPattern = false;
}

void AnimationEngine::selectPattern(uint8_t idx) {
    if (idx >= ANIM_PATTERN_COUNT) idx = 0;
    _selectedIdx  = idx;
    _frameIdx     = 0;
    _running      = true;
    _newPattern   = true;   // force a speed write on the next update()
    _frameStartMs = 0;      // will be set to nowMs on first update()
}

void AnimationEngine::stop() {
    _running = false;
    memset(_speeds, MCP_SPEED_IDLE, sizeof(_speeds));
}

bool AnimationEngine::update(uint32_t nowMs) {
    if (!_running) return false;

    const AnimPattern& pat = ANIM_PATTERNS[_selectedIdx];
    if (pat.count == 0) return false;

    if (_newPattern) {
        // First call after selectPattern — latch start time and load frame 0.
        _newPattern   = false;
        _frameStartMs = nowMs;
        memcpy(_speeds, pat.frames[0].speeds, NUM_MOTORS);
        return true;
    }

    // Check whether the current frame has elapsed.
    if (nowMs - _frameStartMs >= pat.frames[_frameIdx].durationMs) {
        _frameIdx     = (_frameIdx + 1) % pat.count;
        _frameStartMs = nowMs;
        memcpy(_speeds, pat.frames[_frameIdx].speeds, NUM_MOTORS);
        return true;
    }

    return false;   // still within the current frame — no change
}
