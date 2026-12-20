#include "AnimationEngine.h"
#include <string.h>

// =============================================================================
//  Motor linearization table — intensity % (0–100) → PWM duty (0–127)
//
//  DC motors require a significant minimum duty cycle before they start moving,
//  so the table jumps from 0 duty at 0% intensity to ~25% duty at 1% intensity.
//  Adjust the Y column to match actual motor/gear characteristics.
//  Rows must be in strictly ascending intensity order.
// =============================================================================
static const float kPwmLerpTable[][2] = {
    {   0.0f,   0.0f },   //  0% → coast
    {   1.0f,  32.0f },   //  1% → 25% duty (motor start threshold)
    {  25.0f,  55.0f },
    {  50.0f,  79.0f },
    {  75.0f, 103.0f },
    { 100.0f, 127.0f },   // 100% → full duty
};
static constexpr uint8_t kPwmLerpTableLen =
    (uint8_t)(sizeof(kPwmLerpTable) / sizeof(kPwmLerpTable[0]));

static float piecewiseLerp(const float table[][2], uint8_t len, float x)
{
    if (x <= table[0][0])         return table[0][1];
    if (x >= table[len - 1u][0])  return table[len - 1u][1];
    for (uint8_t i = 1; i < len; i++) {
        if (x <= table[i][0]) {
            float x0 = table[i - 1u][0], x1 = table[i][0];
            float y0 = table[i - 1u][1], y1 = table[i][1];
            float t  = (x - x0) / (x1 - x0);
            return y0 + t * (y1 - y0);
        }
    }
    return table[len - 1u][1];
}

void AnimationEngine::_applySpeedScalar()
{
    float intensity = (float)_speedScale;
    if (intensity < 0.0f)   intensity = 0.0f;
    if (intensity > 100.0f) intensity = 100.0f;

    float duty = piecewiseLerp(kPwmLerpTable, kPwmLerpTableLen, intensity);

    // duty is [0, 127]; motor byte = 127 (idle) + duty gives [127, 254] forward
    uint8_t motorByte = (uint8_t)(127.0f + duty + 0.5f);

    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        _speeds[i] = motorByte;
    }
}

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

    if (pat.isSpeedScalar) {
        bool dirty = _newPattern || _outputDirty;
        _newPattern = false;
        _outputDirty = false;
        if (dirty) {
            _applySpeedScalar();
            return true;
        }
        return false;
    }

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
