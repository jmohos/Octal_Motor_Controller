#pragma once
// =============================================================================
//  Config.h -- Multi Motor Controller (ESP32 CYD)
//  All hardware pin assignments and tunable constants in one place.
//  Change NODE_ID (0x01-0xFE) to a unique value for each controller instance.
// =============================================================================

// Shared I2C register map -- used by both this project and Pico_Motor_PWM.
#include "MotorControlProtocol.h"

// -- Node identity ------------------------------------------------------------
#define NODE_ID          0x01   // Unique ID for this controller (0x01-0xFE)

// -- DMX512 serial (UART2) ----------------------------------------------------
// Uses SD card connector pins (SD card not populated / not used).
//   GPIO23 = SD_MOSI -> SP3490 DI (TX, tied active for half-duplex transmit)
//   GPIO35 = P3 connector input-only pin -> SP3490 RO (RX)
// SP3490 wired half-duplex: DE permanently HIGH, RE# permanently LOW.
// TX pin must be declared but is not used for DMX slave receive-only.
#define UART_DMX_TX      23
#define UART_DMX_RX      35
#define DMX_BAUD         250000

// -- RP2040 PWM coprocessor (I2C) ---------------------------------------------
// I2C pins come from build flags: I2C_SDA=22, I2C_SCL=27
// Address and register map defined in MotorControlProtocol.h (MCP_I2C_ADDR=0x40).
#define RP2040_I2C_ADDR   MCP_I2C_ADDR

// -- Motor count --------------------------------------------------------------
#define NUM_MOTORS        MCP_NUM_MOTORS  // 8

// -- Touch SPI (VSPI) ---------------------------------------------------------
#define VSPI_MISO         39    // Input-only pin
#define VSPI_MOSI         32
#define VSPI_SCLK         25
// TOUCH_CS=33 set via build flag
#define TOUCH_IRQ         36    // Input-only pin

#define TOUCH_PRESSURE_MIN  200
#define TOUCH_PRESSURE_MAX  4000

// Touch calibration -- adjust if dots appear offset on your specific unit
#define TOUCH_X_MIN   200
#define TOUCH_X_MAX  3700
#define TOUCH_Y_MIN   300
#define TOUCH_Y_MAX  3800

// -- RP2040 watchdog keepalive interval ---------------------------------------
// The Pico stops all motors if it receives no speed command within
// WATCHDOG_TIMEOUT_MS (5000 ms).  The ESP32 re-sends current speeds at this
// interval to keep the watchdog fed.  Must be well under 5000 ms.
#define KEEPALIVE_INTERVAL_MS  2000
