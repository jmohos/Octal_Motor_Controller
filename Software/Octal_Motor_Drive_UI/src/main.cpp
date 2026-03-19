/*
  Multi Motor Controller -- ESP32 CYD (ESP32-2432S028R)
  ======================================================
  Controls up to 8 12VDC motors via RP2040 PWM coprocessor + DRV8871 drivers.

  Control modes:
    DISABLED     -- all motors stopped, read-only status display
    LOCAL MANUAL -- 8 on-screen sliders set motor speeds directly
    LOCAL ANIM   -- built-in keyframe animations play in a loop
    DMX          -- DMX512 slave; 8 channels mapped to motor speeds

  Hardware:
    RP2040 PWM coprocessor -- I2C  SDA=22, SCL=27
    DRV8871 motor drivers  -- 2 RP2040 GPIO each (IN1=even, IN2=odd)
    DMX512 transceiver     -- UART2  TX=23 (SD_MOSI), RX=19 (SD_MISO)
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
#include "DMXComm.h"
#include "UI.h"
#include "AnimationEngine.h"

// ---------------------------------------------------------------------------
TFT_eSPI  tft    = TFT_eSPI();
SPIClass  vspiBus(VSPI);

MotorManager    motors;
DMXComm         dmx;
UI              ui;
AnimationEngine anim;

// ---------------------------------------------------------------------------
void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== Multi Motor Controller ===");
    Serial.printf("Node ID: 0x%02X\n", NODE_ID);

    // I2C for RP2040 coprocessor
    Wire.begin(I2C_SDA, I2C_SCL);

    // Motor controller -- non-fatal if RP2040 not yet connected
    if (!motors.begin()) {
        Serial.println("[setup] WARNING: RP2040 not found -- motor output disabled");
    }

    // DMX slave
    dmx.begin();

    // Animation engine
    anim.begin();

    // UI owns display and touch initialisation
    ui.begin(tft, vspiBus);
    ui.setMotorFault(!motors.isReady());
    ui.setDMXChannel(dmx.getBaseChannel());

    Serial.println("[setup] Ready.");
}

// ---------------------------------------------------------------------------
void loop() {
    static AppState  prevState         = STATE_DISABLED;
    static uint8_t   prevAnimIdx       = 0xFF;
    static uint32_t  lastHealthCheckMs = 0;
    static uint32_t  lastKeepaliveMs   = 0;

    bool localChanged = ui.update(motors.getSpeeds(), dmx.isLinked());

    AppState state       = ui.getState();
    AppState oldState    = prevState;
    bool     stateChanged = (state != oldState);
    prevState = state;

    // -- Periodic coprocessor health check + endstop read (every 500 ms) -----
    if (millis() - lastHealthCheckMs >= 500) {
        lastHealthCheckMs = millis();
        bool healthy = motors.checkHealth();
        ui.setMotorFault(!healthy);
        if (healthy) ui.setEndstops(motors.getLatchedEndstops());
    }

    // -- Keepalive: re-send speeds to prevent Pico watchdog timeout -----------
    if (millis() - lastKeepaliveMs >= KEEPALIVE_INTERVAL_MS) {
        lastKeepaliveMs = millis();
        motors.sendKeepalive();
    }

    // -- On leaving LOCAL ANIM: stop animation engine -------------------------
    if (stateChanged && oldState == STATE_LOCAL_ANIM) {
        anim.stop();
        prevAnimIdx = 0xFF;
    }

    // -- On entering LOCAL ANIM: start selected pattern -----------------------
    if (stateChanged && state == STATE_LOCAL_ANIM) {
        uint8_t idx = ui.getSelectedAnim();
        anim.selectPattern(idx);
        prevAnimIdx = idx;
    }

    // -- On entering DMX: stop motors until first frame arrives ---------------
    if (stateChanged && state == STATE_DMX) {
        motors.stopAll();
    }

    // -- Disabled: stop all motors --------------------------------------------
    if (state == STATE_DISABLED) {
        motors.stopAll();
    }

    // -- Local manual: apply slider speeds on entry or change -----------------
    if (state == STATE_LOCAL_MANUAL) {
        if (localChanged || stateChanged) {
            uint8_t ls[NUM_MOTORS];
            ui.getLocalSpeeds(ls);
            for (uint8_t i = 0; i < NUM_MOTORS; i++) motors.setMotor(i, ls[i]);
        }
    }

    // -- Local animation ------------------------------------------------------
    if (state == STATE_LOCAL_ANIM) {
        uint8_t animIdx = ui.getSelectedAnim();
        if (localChanged && animIdx != prevAnimIdx) {
            anim.selectPattern(animIdx);
            prevAnimIdx = animIdx;
        }
        if (anim.update(millis())) {
            const uint8_t* as = anim.getSpeeds();
            for (uint8_t i = 0; i < NUM_MOTORS; i++) motors.setMotor(i, as[i]);
        }
    }

    // -- DMX slave: apply incoming channel values to motors -------------------
    if (state == STATE_DMX) {
        if (dmx.update()) {
            // New frame -- apply all 8 speeds
            const uint8_t* ds = dmx.getSpeeds();
            for (uint8_t i = 0; i < NUM_MOTORS; i++) motors.setMotor(i, ds[i]);
        } else if (!dmx.isLinked()) {
            // Signal lost -- safe stop
            motors.stopAll();
        }
        // Persist base channel change when user taps +/- buttons
        if (localChanged) {
            dmx.setBaseChannel(ui.getDMXChannel());
        }
    }
}
