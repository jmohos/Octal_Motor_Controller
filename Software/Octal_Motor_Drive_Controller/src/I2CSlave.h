#pragma once
// =============================================================================
//  I2CSlave.h — I2C1 slave implementing the MotorControlProtocol register map
//
//  Listens on I2C1 at MCP_I2C_ADDR (0x40).
//  onReceive: parses register address + data, applies speeds / commands.
//  onRequest: returns register contents (endstops, status).
//
//  The callbacks run in interrupt context on Core 0.
//  Access to shared state uses volatile and brief critical sections.
// =============================================================================

#include <Arduino.h>
#include "Config.h"
#include "MotorControlProtocol.h"

class I2CSlave {
public:
    // Initialise Wire1 as I2C slave.  Call once during setup().
    static void begin();

    // Timestamp of the last valid speed-write command (millis()).
    // Reads by Core 1 are safe: worst case one missed update.
    static volatile uint32_t lastCmdMs;

private:
    static volatile uint8_t _pendingReg;  // register address set by last receive

    static void _onReceive(int numBytes);
    static void _onRequest();
};
