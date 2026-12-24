/*
  Multi Motor Controller -- ESP32 CYD (ESP32-2432S028R)
  ======================================================
  Controls up to 8 12VDC motors via RP2040 PWM coprocessor + DRV8871 drivers.

  Control modes:
    DISABLED     -- all motors stopped, read-only status display
    LOCAL MANUAL -- 8 on-screen sliders set motor speeds directly
    LOCAL ANIM   -- built-in keyframe animations play in a loop
    ANIMCOM      -- AnimCom RS485 slave; commands from Animation Controller

  Hardware:
    RP2040 PWM coprocessor -- I2C  SDA=22, SCL=27
    DRV8871 motor drivers  -- 2 RP2040 GPIO each (IN1=even, IN2=odd)
    AnimCom RS485 (SP3490) -- UART2  TX=23 (SD_MOSI), RX=35 (P3 input)
    ILI9341 display        -- HSPI (managed by TFT_eSPI via build flags)
    XPT2046 touchscreen    -- VSPI (separate bus to avoid MISO contention)

  See Config.h for all pin assignments and tunable constants.
  Change NODE_ID in Config.h to a unique value per controller instance.
*/

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

#include "Config.h"
#include "MotorManager.h"
#include "AnimComSlave.h"
#include "UI.h"
#include "AnimationEngine.h"

namespace {
uint8_t remotePatternToLocalIndex(uint8_t pattern)
{
    if (ANIM_PATTERN_COUNT == 0) {
        return 0;
    }
    if (pattern >= ANIM_PATTERN_COUNT) {
        return ANIM_PATTERN_COUNT - 1;
    }
    return pattern;
}
}

// Forward declaration: defined after the global objects it uses.
static void applyAnimComFallback();

TFT_eSPI  tft    = TFT_eSPI();
SPIClass  vspiBus(VSPI);

MotorManager    motors;
AnimComSlave    animcom;
UI              ui;
AnimationEngine anim;

// No AnimCom link: run every motor at ANIMCOM_FALLBACK_SPEED (Config.h).
// Sent once per link loss; the Pico keepalive re-sends it every 2 s.
static void applyAnimComFallback() {
    anim.stop();
    for (uint8_t i = 0; i < NUM_MOTORS; i++) motors.setMotor(i, ANIMCOM_FALLBACK_SPEED);
}

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== Multi Motor Controller ===");
    Serial.printf("Node ID: 0x%02X\n", NODE_ID);

    Wire.begin(I2C_SDA, I2C_SCL);

    if (!motors.begin()) {
        Serial.println("[setup] WARNING: RP2040 not found -- motor output disabled");
    }

    animcom.begin();
    anim.begin();

    ui.begin(tft, vspiBus);
    ui.setMotorFault(!motors.isReady());

    Serial.println("[setup] Ready.");
}

void loop() {
    static bool      fallbackActive    = false;
    static AppState  prevState         = STATE_DISABLED;  // forces the ANIMCOM entry path on the first pass
    static uint8_t   prevAnimIdx       = 0xFF;
    static uint8_t   prevRemotePattern = 0xFF;
    static uint8_t   prevRemoteSpeed   = 0xFF;
    static uint32_t  lastHealthCheckMs = 0;
    static uint32_t  lastKeepaliveMs   = 0;
    static uint32_t  lastStatsMs       = 0;

    const int8_t* animComPercents = (animcom.getState() == ANIMCOM_STATE_MANUAL)
        ? animcom.getPercents()
        : nullptr;
    bool localChanged = ui.update(motors.getSpeeds(), animcom.isLinked(), animComPercents);

    AppState state = ui.getState();
    AppState oldState = prevState;
    bool stateChanged = (state != oldState);
    prevState = state;

    if (millis() - lastHealthCheckMs >= 500) {
        lastHealthCheckMs = millis();
        bool healthy = motors.checkHealth();
        ui.setMotorFault(!healthy);
        if (healthy) ui.setEndstops(motors.getLatchedEndstops());
    }

    if (millis() - lastKeepaliveMs >= KEEPALIVE_INTERVAL_MS) {
        lastKeepaliveMs = millis();
        motors.sendKeepalive();
    }

    if (stateChanged && oldState == STATE_LOCAL_ANIM) {
        anim.stop();
        prevAnimIdx = 0xFF;
    }

    if (stateChanged && oldState == STATE_ANIMCOM) {
        anim.stop();
        prevRemotePattern = 0xFF;
        prevRemoteSpeed = 0xFF;
    }

    if (stateChanged && state == STATE_LOCAL_ANIM) {
        uint8_t idx = ui.getSelectedAnim();
        anim.setSpeedScale(100);
        anim.selectPattern(idx);
        prevAnimIdx = idx;
    }

    if (stateChanged && state == STATE_ANIMCOM) {
        anim.stop();
        prevRemotePattern = 0xFF;
        prevRemoteSpeed = 0xFF;
        if (animcom.isLinked()) {
            motors.stopAll();   // next frame (<= 200 ms) sets the commanded state
            fallbackActive = false;
        } else {
            applyAnimComFallback();
            fallbackActive = true;
            Serial.println("[AnimCom] No link -- running fallback speed");
        }
    }

    if (state == STATE_DISABLED) {
        motors.stopAll();
    }

    if (state == STATE_LOCAL_MANUAL) {
        if (localChanged || stateChanged) {
            uint8_t ls[NUM_MOTORS];
            ui.getLocalSpeeds(ls);
            for (uint8_t i = 0; i < NUM_MOTORS; i++) motors.setMotor(i, ls[i]);
        }
    }

    if (state == STATE_LOCAL_ANIM) {
        uint8_t animIdx = ui.getSelectedAnim();
        if (localChanged && animIdx != prevAnimIdx) {
            anim.setSpeedScale(100);
            anim.selectPattern(animIdx);
            prevAnimIdx = animIdx;
        }
        if (anim.update(millis())) {
            const uint8_t* as = anim.getSpeeds();
            for (uint8_t i = 0; i < NUM_MOTORS; i++) motors.setMotor(i, as[i]);
        }
    }

    if (state == STATE_ANIMCOM) {
        if (animcom.poll()) {
            uint8_t acState = animcom.getState();
            if (acState == ANIMCOM_STATE_STOP) {
                anim.stop();
                prevRemotePattern = 0xFF;
                prevRemoteSpeed = 0xFF;
                motors.stopAll();
            } else if (acState == ANIMCOM_STATE_MANUAL) {
                anim.stop();
                prevRemotePattern = 0xFF;
                prevRemoteSpeed = 0xFF;
                const uint8_t* ds = animcom.getSpeeds();
                for (uint8_t i = 0; i < NUM_MOTORS; i++) motors.setMotor(i, ds[i]);
            }
        }

        if (!animcom.isLinked()) {
            if (!fallbackActive) {
                prevRemotePattern = 0xFF;
                prevRemoteSpeed = 0xFF;
                applyAnimComFallback();
                fallbackActive = true;
                Serial.println("[AnimCom] Link lost -- running fallback speed");
            }
        } else if (fallbackActive) {
            // Link restored: the frame(s) poll() just applied set STOP/MANUAL
            // speeds; RUN_AUTO restarts the pattern below on the next pass.
            fallbackActive = false;
            Serial.println("[AnimCom] Link restored -- following master");
        } else if (animcom.getState() == ANIMCOM_STATE_RUN_AUTO) {
            uint8_t remotePattern = remotePatternToLocalIndex(animcom.getPattern());
            uint8_t remoteSpeed = animcom.getSpeedScale();

            if (remoteSpeed != prevRemoteSpeed) {
                anim.setSpeedScale(remoteSpeed);
                prevRemoteSpeed = remoteSpeed;
            }
            if (!anim.isRunning() || remotePattern != prevRemotePattern) {
                anim.selectPattern(remotePattern);
                prevRemotePattern = remotePattern;
            }
            if (anim.update(millis())) {
                const uint8_t* as = anim.getSpeeds();
                for (uint8_t i = 0; i < NUM_MOTORS; i++) motors.setMotor(i, as[i]);
            }
        }
    }

    if (millis() - lastStatsMs >= 10000) {
        lastStatsMs = millis();
        animcom.logStats();
    }
}
