#include "MotorManager.h"
#include <Wire.h>

bool MotorManager::begin() {
    Wire.beginTransmission(RP2040_I2C_ADDR);
    bool present = (Wire.endTransmission() == 0);
    if (!present) {
        Serial.printf("[MotorManager] ERROR: RP2040 not found at 0x%02X\n", RP2040_I2C_ADDR);
        _ready = false;
        return false;
    }
    _ready = true;
    memset(_speeds, MCP_SPEED_IDLE, sizeof(_speeds));
    _sendCommand(MCP_CMD_ALL_STOP);
    Serial.println("[MotorManager] RP2040 PWM coprocessor ready @ 25 kHz");
    return true;
}

void MotorManager::setMotor(uint8_t idx, uint8_t speed) {
    if (idx >= NUM_MOTORS) return;
    _speeds[idx] = speed;
    if (!_ready) return;
    Wire.beginTransmission(RP2040_I2C_ADDR);
    Wire.write(MCP_REG_SPEED_BASE + idx);
    Wire.write(speed);
    Wire.endTransmission();
}

uint8_t MotorManager::getSpeed(uint8_t idx) const {
    if (idx >= NUM_MOTORS) return MCP_SPEED_IDLE;
    return _speeds[idx];
}

void MotorManager::stopAll() {
    for (uint8_t i = 0; i < NUM_MOTORS; i++) _speeds[i] = MCP_SPEED_IDLE;
    if (!_ready) return;
    _sendCommand(MCP_CMD_ALL_STOP);
}

bool MotorManager::checkHealth() {
    Wire.beginTransmission(RP2040_I2C_ADDR);
    bool present = (Wire.endTransmission() == 0);

    if (!present && _ready) {
        _ready = false;
        Serial.println("[MotorManager] RP2040 lost — I2C no response");
    } else if (present && !_ready) {
        Serial.println("[MotorManager] RP2040 reconnected — reinitialising");
        uint8_t saved[NUM_MOTORS];
        memcpy(saved, _speeds, sizeof(saved));
        if (begin()) {
            // begin() zeroed _speeds[] via memset; restore and reapply
            for (uint8_t i = 0; i < NUM_MOTORS; i++) {
                _speeds[i] = saved[i];
                setMotor(i, saved[i]);
            }
        }
    }
    return _ready;
}

uint8_t MotorManager::getEndstops() {
    return _readReg(MCP_REG_ENDSTOPS);
}

uint8_t MotorManager::getLatchedEndstops() {
    return _readReg(MCP_REG_ENDSTOP_LATCH);
}

void MotorManager::sendKeepalive() {
    if (!_ready) return;
    Wire.beginTransmission(RP2040_I2C_ADDR);
    Wire.write(MCP_REG_SPEED_BASE);          // auto-increment from motor 0
    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        Wire.write((uint8_t)_speeds[i]);
    }
    Wire.endTransmission();
}

// ---------------------------------------------------------------------------
void MotorManager::_sendCommand(uint8_t cmd) {
    Wire.beginTransmission(RP2040_I2C_ADDR);
    Wire.write(MCP_REG_COMMAND);
    Wire.write(cmd);
    Wire.endTransmission();
}

uint8_t MotorManager::_readReg(uint8_t reg) {
    if (!_ready) return 0;
    Wire.beginTransmission(RP2040_I2C_ADDR);
    Wire.write(reg);
    Wire.endTransmission(false);   // repeated start
    Wire.requestFrom((uint8_t)RP2040_I2C_ADDR, (uint8_t)1);
    return Wire.available() ? Wire.read() : 0;
}
