#pragma once
// =============================================================================
//  MotorControlProtocol.h — I2C register map shared by ESP32 and RP2040
//
//  Include this header in BOTH projects so register addresses can never
//  drift out of sync between the master (ESP32) and slave (RP2040).
//
//  I2C address: MCP_I2C_ADDR (0x40) — matches prior PCA9685 address so
//  no wiring changes are required on the ESP32 side.
//
//  Write transactions (ESP32 → RP2040):
//    [START][MCP_I2C_ADDR W][reg][data...][STOP]
//    Multi-byte writes auto-increment the register pointer.
//
//  Read transactions (ESP32 → RP2040):
//    [START][MCP_I2C_ADDR W][reg][REPEATED START][MCP_I2C_ADDR R][byte][STOP]
// =============================================================================

// ---------------------------------------------------------------------------
// I2C address
// ---------------------------------------------------------------------------
#define MCP_I2C_ADDR           0x40

// ---------------------------------------------------------------------------
// Write registers
// ---------------------------------------------------------------------------

// 0x00–0x07 : Motor speeds, one uint8_t per motor, motor-byte encoding:
//               0   = full reverse
//              127  = coast / idle  (MCP_SPEED_IDLE)
//              255  = full forward
//             Auto-increment: write all 8 in one transaction starting at 0x00.
#define MCP_REG_SPEED_BASE     0x00   // + motor index (0-7)

// Speed encoding constants (motor-byte uint8_t)
#define MCP_SPEED_IDLE         127    // coast / stopped
#define MCP_SPEED_FULL_FWD     255    // full forward
#define MCP_SPEED_FULL_REV     0      // full reverse

// 0x08 : Command register — write one of the MCP_CMD_* values below.
#define MCP_REG_COMMAND        0x08

// ---------------------------------------------------------------------------
// Command codes (written to MCP_REG_COMMAND)
// ---------------------------------------------------------------------------
#define MCP_CMD_ALL_STOP       0x01   // zero all PWM outputs immediately
#define MCP_CMD_ENABLE         0x02   // re-enable after a disable
#define MCP_CMD_DISABLE        0x03   // disable all output (coasting)

// ---------------------------------------------------------------------------
// Read registers
// ---------------------------------------------------------------------------

// 0x10 : Live endstop bitmask.
//        Bit N = 1 → endstop for motor (N+1) is currently triggered (active-low
//        switch pulled to GND).  Read does NOT clear this register.
#define MCP_REG_ENDSTOPS       0x10

// 0x11 : Latched endstop bitmask.
//        Bits set on any rising edge of a triggered endstop; cleared to 0
//        automatically when this register is read.  Use for event detection.
#define MCP_REG_ENDSTOP_LATCH  0x11

// 0x20 : Status byte (read-only).
//        bit 0 — ready (1 after successful initialisation)
//        bit 1 — any endstop currently active
#define MCP_REG_STATUS         0x20

// ---------------------------------------------------------------------------
// Motor count — must match NUM_MOTORS in both projects' Config.h
// ---------------------------------------------------------------------------
#define MCP_NUM_MOTORS         8

