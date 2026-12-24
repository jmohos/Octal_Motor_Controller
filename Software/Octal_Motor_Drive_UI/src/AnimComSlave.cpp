#include "AnimComSlave.h"

#include <Arduino.h>

void AnimComSlave::begin()
{
    _queue = xQueueCreate(QUEUE_DEPTH, sizeof(Frame));

    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        _speeds[i] = 127u;
        _percents[i] = 0;
    }

    Serial2.setRxBufferSize(RX_BUFFER_BYTES);
    Serial2.begin(RS485_BAUD, SERIAL_8N1, RS485_RX, RS485_TX);

    xTaskCreatePinnedToCore(
        _rxTaskEntry, "AnimComRX",
        RX_TASK_STACK, this,
        RX_TASK_PRIORITY, &_taskHandle, RX_TASK_CORE);
}

bool AnimComSlave::poll()
{
    Frame f;
    if (xQueueReceive(_queue, &f, 0) != pdTRUE) {
        return false;
    }

    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        _speeds[i] = f.speeds[i];
        _percents[i] = f.percents[i];
    }
    _currentState = f.state;
    _pattern = f.pattern;
    _speedScale = f.speed_scale;

    _statConsumed = _statConsumed + 1;
    return true;
}

bool AnimComSlave::isLinked() const
{
    uint32_t last = _lastFrameMs;
    if (last == 0) return false;   // never received a frame (avoids false "linked" for 3 s after boot)
    return (millis() - last) < LINK_TIMEOUT_MS;
}

AnimComStats AnimComSlave::getStats() const
{
    AnimComStats s;
    s.rxFrames = _statRxFrames;
    s.crcErrors = _statCrcErrors;
    s.dropped = _statDropped;
    s.consumed = _statConsumed;
    s.gapCount = _statGaps;
    s.lastRxMs = _lastFrameMs;
    return s;
}

void AnimComSlave::logStats() const
{
    AnimComStats s = getStats();
    Serial.printf("[AnimCom] rx=%lu crcErr=%lu drop=%lu consumed=%lu gaps=%lu linked=%s\n",
                  s.rxFrames,
                  s.crcErrors,
                  s.dropped,
                  s.consumed,
                  s.gapCount,
                  isLinked() ? "YES" : "NO");
}

void AnimComSlave::_rxTaskEntry(void* pv)
{
    static_cast<AnimComSlave*>(pv)->_rxTask();
}

void AnimComSlave::_rxTask()
{
    for (;;) {
        uint32_t processed = 0;
        while (processed < RX_BATCH_BYTES && Serial2.available()) {
            _processByte((uint8_t)Serial2.read());
            processed++;
        }
        vTaskDelay(RX_TASK_DELAY);
    }
}

void AnimComSlave::_processByte(uint8_t b)
{
    switch (_ps) {
    case PS_SYNC0:
        if (b == ANIMCOM_SYNC0) _ps = PS_SYNC1;
        break;

    case PS_SYNC1:
        if (b == ANIMCOM_SYNC1) _ps = PS_STATION_ID;
        else if (b == ANIMCOM_SYNC0) _ps = PS_SYNC1;
        else _ps = PS_SYNC0;
        break;

    case PS_STATION_ID:
        if (b == NODE_ID || b == ANIMCOM_STATION_BCAST) {
            _frame.station_id = b;
            _ps = PS_SEQ;
        } else {
            _ps = PS_SYNC0;
        }
        break;

    case PS_SEQ:
        _frame.seq = b;
        _ps = PS_MSG_TYPE;
        break;

    case PS_MSG_TYPE:
        _frame.msg_type = b;
        _ps = PS_PAYLOAD_LEN;
        break;

    case PS_PAYLOAD_LEN:
        if (b > ANIMCOM_MAX_PAYLOAD) {
            _ps = PS_SYNC0;
            break;
        }
        _frame.payload_len = b;
        _payloadPos = 0;
        _ps = (b == 0) ? PS_CRC_HI : PS_PAYLOAD;
        break;

    case PS_PAYLOAD:
        _frame.payload[_payloadPos++] = b;
        if (_payloadPos >= _frame.payload_len) {
            _ps = PS_CRC_HI;
        }
        break;

    case PS_CRC_HI:
        _crcHi = b;
        _ps = PS_CRC_LO;
        break;

    case PS_CRC_LO: {
        uint8_t crcBuf[4 + ANIMCOM_MAX_PAYLOAD];
        crcBuf[0] = _frame.station_id;
        crcBuf[1] = _frame.seq;
        crcBuf[2] = _frame.msg_type;
        crcBuf[3] = _frame.payload_len;
        for (uint8_t i = 0; i < _frame.payload_len; i++) {
            crcBuf[4 + i] = _frame.payload[i];
        }

        uint16_t expected = animcom_crc16(crcBuf, (uint8_t)(4u + _frame.payload_len));
        uint16_t received = ((uint16_t)_crcHi << 8u) | b;

        if (received == expected) {
            if (!_firstFrame) {
                uint8_t gap = (uint8_t)(_frame.seq - _lastSeq - 1u);
                if (gap > 0) {
                    _statGaps += gap;
                }
            }
            _lastSeq = _frame.seq;
            _firstFrame = false;
            _dispatchFrame();
        } else {
            _statCrcErrors = _statCrcErrors + 1;
        }
        _ps = PS_SYNC0;
        break;
    }

    default:
        _ps = PS_SYNC0;
        break;
    }
}

void AnimComSlave::_dispatchFrame()
{
    _lastFrameMs = millis();
    _statRxFrames = _statRxFrames + 1;

    Frame qf = {};
    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
        qf.speeds[i] = 127u;
        qf.percents[i] = _percents[i];
    }

    qf.state = _currentState;
    qf.pattern = _pattern;
    qf.speed_scale = _speedScale;
    qf.timestampMs = _lastFrameMs;

    switch (_frame.msg_type) {
    case ANIMCOM_MSG_CONTROL_STATE: {
        if (_frame.payload_len < 3) {
            break;
        }

        qf.state = _frame.payload[0];
        qf.pattern = _frame.payload[1];
        qf.speed_scale = _frame.payload[2];

        if (qf.state == ANIMCOM_STATE_STOP) {
            for (uint8_t i = 0; i < NUM_MOTORS; i++) {
                qf.speeds[i] = 127u;
                qf.percents[i] = 0;
            }
        } else {
            for (uint8_t i = 0; i < NUM_MOTORS; i++) {
                qf.speeds[i] = _speeds[i];
                qf.percents[i] = _percents[i];
            }
        }
        _currentState = qf.state;
        _pattern = qf.pattern;
        _speedScale = qf.speed_scale;
        break;
    }

    case ANIMCOM_MSG_TRIGGER_EFFECT:
        for (uint8_t i = 0; i < NUM_MOTORS; i++) {
            qf.speeds[i] = _speeds[i];
            qf.percents[i] = _percents[i];
        }
        break;

    case ANIMCOM_MSG_MANUAL_SINGLE: {
        if (_frame.payload_len < 6) {
            break;
        }
        uint8_t ch = _frame.payload[0];
        uint8_t cmdType = _frame.payload[1];
        // Reconstruct full int32_t little-endian value per protocol spec.
        int32_t value = (int32_t)_frame.payload[2]
                      | ((int32_t)_frame.payload[3] << 8)
                      | ((int32_t)_frame.payload[4] << 16)
                      | ((int32_t)_frame.payload[5] << 24);

        if (ch >= NUM_MOTORS) {
            break;
        }
        // Octal motors are PWM-only: only SPEED_PERCENT is meaningful.
        // SPEED_DEG_PER_SEC and POSITION_DEG are silently ignored per capability table.
        if (cmdType != ANIMCOM_CMD_SPEED_PERCENT) {
            break;
        }

        int8_t pct = (int8_t)(value < -100 ? -100 : value > 100 ? 100 : value);
        for (uint8_t i = 0; i < NUM_MOTORS; i++) {
            qf.speeds[i] = _speeds[i];
            qf.percents[i] = _percents[i];
        }
        qf.speeds[ch] = animcom_pct_to_motor_byte(pct);
        qf.percents[ch] = pct;
        break;
    }

    case ANIMCOM_MSG_MANUAL_BULK:
        if (_frame.payload_len < ANIMCOM_BULK_MOTORS) {
            break;
        }
        for (uint8_t i = 0; i < NUM_MOTORS; i++) {
            qf.percents[i] = (int8_t)_frame.payload[i];
            qf.speeds[i] = animcom_pct_to_motor_byte(qf.percents[i]);
        }
        break;

    default:
        for (uint8_t i = 0; i < NUM_MOTORS; i++) {
            qf.speeds[i] = _speeds[i];
            qf.percents[i] = _percents[i];
        }
        break;
    }

    if (xQueueSend(_queue, &qf, 0) != pdTRUE) {
        _statDropped = _statDropped + 1;
    }
}

