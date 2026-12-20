#pragma once
// =============================================================================
//  Animations.h — Built-in animation patterns for LOCAL ANIM mode
//
//  Each AnimKeyframe holds the target motor speeds and how long to hold them.
//  The AnimationEngine advances through frames in order, looping indefinitely.
//
//  To add a new pattern:
//    1. Define a `const AnimKeyframe kf_NAME[]` array below.
//    2. Add an entry to ANIM_PATTERNS[].
//    3. Increment ANIM_PATTERN_COUNT.
// =============================================================================

#include <stdint.h>
#include "Config.h"
#include "MotorControlProtocol.h"

// ---------------------------------------------------------------------------
struct AnimKeyframe {
    uint32_t durationMs;          // how long to hold these speeds
    uint8_t  speeds[NUM_MOTORS];  // motor-byte encoding: 0=full rev, 127=idle, 255=full fwd
};

struct AnimPattern {
    const char*           name;          // short display label (fits ~10 chars at textSize=1)
    const AnimKeyframe*   frames;
    uint8_t               count;         // number of frames
    bool                  isSpeedScalar; // if true, AnimationEngine drives all motors from speed_scale via linearization table
};

// ===========================================================================
//  Pattern: HALT — all motors stopped
// ===========================================================================
static const AnimKeyframe kf_HALT[] = {
    { 500, {127, 127, 127, 127, 127, 127, 127, 127} }
};

// ===========================================================================
//  Pattern: ALL FWD — ramp to full forward, hold, ramp down, pause
// ===========================================================================
static const AnimKeyframe kf_ALL_FWD[] = {
    {  600, {191, 191, 191, 191, 191, 191, 191, 191} },
    { 4000, {255, 255, 255, 255, 255, 255, 255, 255} },
    {  600, {191, 191, 191, 191, 191, 191, 191, 191} },
    {  400, {127, 127, 127, 127, 127, 127, 127, 127} }
};

// ===========================================================================
//  Pattern: ALL REV — ramp to full reverse, hold, ramp up, pause
// ===========================================================================
static const AnimKeyframe kf_ALL_REV[] = {
    {  600, { 64,  64,  64,  64,  64,  64,  64,  64} },
    { 4000, {  0,   0,   0,   0,   0,   0,   0,   0} },
    {  600, { 64,  64,  64,  64,  64,  64,  64,  64} },
    {  400, {127, 127, 127, 127, 127, 127, 127, 127} }
};

// ===========================================================================
//  Pattern: WAVES — sweep forward M1→M8 then back M7→M2
// ===========================================================================
static const AnimKeyframe kf_WAVES[] = {
    {1500, {255, 223, 223, 223, 127, 127, 127, 127}},
    {1500, {223, 255, 223, 223, 127, 127, 127, 127}},
    {1500, {223, 225, 255, 223, 127, 127, 127, 127}},
    {1500, {223, 223, 223, 255, 127, 127, 127, 127}},
    {1500, {255, 223, 223, 223, 127, 127, 127, 127}},
    {1500, {223, 255, 223, 223, 127, 127, 127, 127}},
    {1500, {223, 223, 255, 223, 127, 127, 127, 127}},
    {1500, {223, 223, 223, 255, 127, 127, 127, 127}},

    {200,  {127, 127, 127, 127, 127, 127, 127, 127}},

    {1500, {  0,  32,  32,  32, 127, 127, 127, 127}},
    {1500, { 32,   0,  32,  32, 127, 127, 127, 127}},
    {1500, { 32,  30,   0,  32, 127, 127, 127, 127}},
    {1500, { 32,  32,  32,   0, 127, 127, 127, 127}},
    {1500, {  0,  32,  32,  32, 127, 127, 127, 127}},
    {1500, { 32,   0,  32,  32, 127, 127, 127, 127}},
    {1500, { 32,  32,   0,  32, 127, 127, 127, 127}},
    {1500, { 32,  32,  32,   0, 127, 127, 127, 127}},

    {200,  {127, 127, 127, 127, 127, 127, 127, 127}},

};

// ===========================================================================
//  Master pattern table — order here determines button layout in the UI
//
//  Index 0: HALT       — all motors stopped
//  Index 1: SPEED SCL  — all motors forward, intensity→PWM via linearization table
//  Index 2: ALL FWD    — keyframe ramp to full forward
//  Index 3: ALL REV    — keyframe ramp to full reverse
//  Index 4: WAVES      — sweep pattern
// ===========================================================================
static const AnimPattern ANIM_PATTERNS[] = {
    { "HALT",      kf_HALT,    sizeof(kf_HALT)    / sizeof(kf_HALT[0]),    false },
    { "SPEED SCL", nullptr,    0,                                            true  },
    { "ALL FWD",   kf_ALL_FWD, sizeof(kf_ALL_FWD) / sizeof(kf_ALL_FWD[0]), false },
    { "ALL REV",   kf_ALL_REV, sizeof(kf_ALL_REV) / sizeof(kf_ALL_REV[0]), false },
    { "WAVES",     kf_WAVES,   sizeof(kf_WAVES)   / sizeof(kf_WAVES[0]),    false },
};

static const uint8_t ANIM_PATTERN_COUNT =
    sizeof(ANIM_PATTERNS) / sizeof(ANIM_PATTERNS[0]);

