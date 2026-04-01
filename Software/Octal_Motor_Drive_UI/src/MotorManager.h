#pragma once
// =============================================================================
//  MotorManager.h — I2C client for the RP2040 PWM coprocessor
//
//  Replaces the PCA9685/Adafruit library with direct Wire transactions to the
//  Raspberry Pi Pico running Pico_Motor_PWM firmware.
//
//  The I2C address (0x40) and register map are unchanged from the PCA9685
//  design — no wiring changes required on the board.
//
//  Public API is identical to the previous PCA9685-based MotorManager so
//  no other modules need modification, with the addition of getEndstops()
//  and getLatchedEndstops() for the new endstop feature.
// =============================================================================

#include <Arduino.h>
#include <Wire.h>
#include "Config.h"
#include "MotorControlProtocol.h"

class MotorManager {
public:
    // Ping the RP2040 over I2C and send an all-stop command.
    // Returns true on success, false if the coprocessor is not found.
    bool begin();

    // Set a motor speed.  idx: 0-7.  speed: motor-byte uint8_t.
    //   0 = full reverse, 127 (MCP_SPEED_IDLE) = coast, 255 = full forward.
    void setMotor(uint8_t idx, uint8_t speed);

    // Get the last commanded speed for a motor (motor-byte encoding).
    uint8_t getSpeed(uint8_t idx) const;

    // Pointer to the internal speed array (NUM_MOTORS elements, read-only).
    const uint8_t* getSpeeds() const { return _speeds; }

    // Coast all motors immediately.
    void stopAll();

    // Re-send all current speeds in one I2C burst to refresh the Pico watchdog.
    // Call periodically (every ~2 s) so the coprocessor does not time out.
    void sendKeepalive();

    // True after a successful begin().
    bool isReady() const { return _ready; }

    // Ping the RP2040 over I2C.  Call periodically from the main loop.
    // Returns true if the coprocessor is healthy.
    //   • If it disappears: clears _ready, logs to Serial.
    //   • If it returns:    reinitialises and reapplies saved speeds.
    bool checkHealth();

    // Read the live endstop bitmask from the coprocessor.
    // Bit N = 1 means motor (N+1) endstop is currently triggered.
    // Returns 0 if the coprocessor is not ready.
    uint8_t getEndstops();

    // Read and clear the latched endstop bitmask.
    // Bits are set on each trigger edge by the coprocessor; cleared on read.
    uint8_t getLatchedEndstops();

private:
    uint8_t _speeds[NUM_MOTORS];
    bool   _ready = false;

    // Send a single-byte command to MCP_REG_COMMAND.
    void _sendCommand(uint8_t cmd);

    // Read one byte from a register using a repeated-start transaction.
    uint8_t _readReg(uint8_t reg);
};

