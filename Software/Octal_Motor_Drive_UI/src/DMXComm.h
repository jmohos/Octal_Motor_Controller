#pragma once
// =============================================================================
//  DMXComm.h -- DMX512 slave receiver (no external library)
//
//  Uses ESP32 UART2 (HardwareSerial) at 250 kbaud 8N2.
//  Break detection is handled by Arduino ESP32's onReceiveError callback
//  (UART_BREAK_ERROR), which fires when the hardware BRK_DET triggers.
//
//  Channel mapping (8 channels starting at base channel):
//    DMX value   0 = full reverse  (MCP_SPEED_FULL_REV)
//    DMX value 127 = coast / idle  (MCP_SPEED_IDLE)
//    DMX value 255 = full forward  (MCP_SPEED_FULL_FWD)
//  Values are passed through to MotorManager without conversion.
//
//  Base channel (1-505) persists across power cycles via ESP32 NVS.
// =============================================================================

#include <Arduino.h>
#include <HardwareSerial.h>
#include <Preferences.h>
#include "Config.h"

class DMXComm {
public:
    // Configure UART2, install break-detect callback, load base channel from NVS.
    void begin();

    // Call every loop iteration.  Returns true when a complete DMX frame
    // has been received and getSpeeds() has been updated.  Non-blocking.
    bool update();

    // Motor speeds from the last received frame, DMX-style uint8_t (0=full rev, 127=idle, 255=full fwd).
    const uint8_t* getSpeeds() const { return _speeds; }

    // True if a valid DMX frame was received within the last 3 seconds.
    bool isLinked() const;

    uint16_t getBaseChannel() const { return _baseChannel; }

    // Change base channel (clamped 1-505) and persist to NVS immediately.
    void setBaseChannel(uint16_t ch);

private:
    static constexpr uint32_t   LINK_TIMEOUT_MS = 3000;
    static constexpr const char* NVS_NAMESPACE  = "motor_ctrl";
    static constexpr const char* NVS_KEY        = "dmx_base_ch";

    enum RxState { WAIT_BREAK, WAIT_SC, READ_DATA };

    uint8_t  _speeds[NUM_MOTORS] = {};
    uint16_t _baseChannel        = 1;
    uint32_t _lastFrameMs        = 0;

    RxState  _rxState            = WAIT_BREAK;
    uint8_t  _rxBuf[512]         = {};
    uint16_t _rxPos              = 0;

    // Set by onReceiveError callback (UART event task context).
    // _preBreakBytes: how many bytes were in the UART buffer at break time;
    // those bytes belong to the previous frame and must be discarded.
    volatile bool _breakDetected  = false;
    volatile int  _preBreakBytes  = 0;

    void    _loadChannel();
    void    _saveChannel();
};
