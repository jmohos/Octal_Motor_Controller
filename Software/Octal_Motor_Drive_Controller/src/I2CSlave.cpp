#include "I2CSlave.h"
#include "MotorPWM.h"
#include "EndstopMonitor.h"
#include <Wire.h>

// Static member definitions
volatile uint32_t I2CSlave::lastCmdMs    = 0;
volatile uint8_t  I2CSlave::_pendingReg  = 0;

void I2CSlave::begin() {
    Wire1.setSDA(I2C_SDA_PIN);
    Wire1.setSCL(I2C_SCL_PIN);
    Wire1.begin(MCP_I2C_ADDR);          // begin as I2C slave
    Wire1.onReceive(_onReceive);
    Wire1.onRequest(_onRequest);
}

// ---------------------------------------------------------------------------
// Called by Wire1 ISR when the master writes data to us.
// First byte = register address; subsequent bytes = data (auto-increment).
// ---------------------------------------------------------------------------
void I2CSlave::_onReceive(int numBytes) {
    if (numBytes < 1 || !Wire1.available()) return;

    uint8_t reg = Wire1.read();
    numBytes--;
    _pendingReg = reg;   // remember for the paired onRequest

    // ---- Command register ------------------------------------------------
    if (reg == MCP_REG_COMMAND) {
        if (numBytes >= 1) {
            uint8_t cmd = Wire1.read();
            if (cmd == MCP_CMD_ALL_STOP || cmd == MCP_CMD_DISABLE) {
                MotorPWM::stopAll();
            }
            // MCP_CMD_ENABLE: no action needed; next speed write re-enables
        }
    }

    // ---- Speed register(s) -----------------------------------------------
    else if (reg >= MCP_REG_SPEED_BASE &&
             reg <  MCP_REG_SPEED_BASE + NUM_MOTORS) {

        uint8_t idx = reg - MCP_REG_SPEED_BASE;
        uint8_t live = EndstopMonitor::getLive();

        while (numBytes-- > 0 && idx < NUM_MOTORS) {
            uint8_t spd = Wire1.read();

            // Hardware endstop interlock: if the endstop for this motor
            // is triggered, force to coast.
            if (live & (1u << idx)) spd = MCP_SPEED_IDLE;

            MotorPWM::setMotor(idx, spd);
            idx++;
        }
        lastCmdMs = millis();
    }

    // Drain any leftover unread bytes to keep the FIFO clean
    while (Wire1.available()) Wire1.read();
}

// ---------------------------------------------------------------------------
// Called by Wire1 ISR when the master issues a read request.
// Returns the register content that was addressed in the preceding write.
// ---------------------------------------------------------------------------
void I2CSlave::_onRequest() {
    switch (_pendingReg) {

        case MCP_REG_ENDSTOPS:
            Wire1.write(EndstopMonitor::getLive());
            break;

        case MCP_REG_ENDSTOP_LATCH:
            Wire1.write(EndstopMonitor::popLatch());
            break;

        case MCP_REG_STATUS: {
            uint8_t status = 0x01;  // bit0 = ready
            if (EndstopMonitor::getLive()) status |= 0x02;
            Wire1.write(status);
            break;
        }

        default:
            Wire1.write(0x00);
            break;
    }
}
