#pragma once
// =============================================================================
//  AnimComSlave.h -- AnimCom RS485 slave receiver (ESP32, Octal Motor Controller)
// =============================================================================

#include <Arduino.h>
#include <HardwareSerial.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "Config.h"
#include "AnimComProtocol.h"

struct AnimComStats {
    uint32_t rxFrames;
    uint32_t crcErrors;
    uint32_t dropped;
    uint32_t consumed;
    uint32_t gapCount;
    uint32_t lastRxMs;
};

class AnimComSlave {
public:
    void begin();
    bool poll();

    const uint8_t* getSpeeds() const { return _speeds; }
    const int8_t* getPercents() const { return _percents; }
    bool isLinked() const;
    uint8_t getState() const { return _currentState; }
    uint8_t getPattern() const { return _pattern; }
    uint8_t getSpeedScale() const { return _speedScale; }
    AnimComStats getStats() const;
    void logStats() const;

private:
    static constexpr uint32_t LINK_TIMEOUT_MS = 3000;
    static constexpr uint32_t RX_TASK_STACK = 2048;
    static constexpr UBaseType_t RX_TASK_PRIORITY = 5;
    static constexpr BaseType_t RX_TASK_CORE = 0;
    static constexpr uint32_t RX_BUFFER_BYTES = 512;
    static constexpr uint32_t RX_BATCH_BYTES = 64;
    static constexpr TickType_t RX_TASK_DELAY = pdMS_TO_TICKS(1);
    static constexpr uint32_t QUEUE_DEPTH = 8;

    struct Frame {
        uint8_t speeds[NUM_MOTORS];
        int8_t percents[NUM_MOTORS];
        uint8_t state;
        uint8_t pattern;
        uint8_t speed_scale;
        uint32_t timestampMs;
    };

    enum ParseState : uint8_t {
        PS_SYNC0, PS_SYNC1, PS_STATION_ID, PS_SEQ,
        PS_MSG_TYPE, PS_PAYLOAD_LEN, PS_PAYLOAD, PS_CRC_HI, PS_CRC_LO
    };

    uint8_t _speeds[NUM_MOTORS] = {};
    int8_t _percents[NUM_MOTORS] = {};
    uint8_t _currentState = ANIMCOM_STATE_STOP;
    uint8_t _pattern = 0;
    uint8_t _speedScale = 100;

    ParseState _ps = PS_SYNC0;
    AnimComFrame _frame = {};
    uint8_t _payloadPos = 0;
    uint8_t _crcHi = 0;
    uint8_t _lastSeq = 0;
    bool _firstFrame = true;

    volatile uint32_t _statRxFrames = 0;
    volatile uint32_t _statCrcErrors = 0;
    volatile uint32_t _statDropped = 0;
    volatile uint32_t _statConsumed = 0;
    volatile uint32_t _statGaps = 0;
    volatile uint32_t _lastFrameMs = 0;

    QueueHandle_t _queue = nullptr;
    TaskHandle_t _taskHandle = nullptr;

    static void _rxTaskEntry(void* pv);
    void _rxTask();
    void _processByte(uint8_t b);
    void _dispatchFrame();
};
