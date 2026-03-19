#include "DMXComm.h"

void DMXComm::begin() {
    _loadChannel();

    // Enlarge the RX ring buffer so a full DMX frame (513 bytes) fits
    // comfortably even if loop() is slow.
    Serial2.setRxBufferSize(600);
    Serial2.begin(DMX_BAUD, SERIAL_8N2, UART_DMX_RX, UART_DMX_TX);

    // Install break-detect callback.
    // When the UART hardware fires BRK_DET, Arduino calls this with
    // UART_BREAK_ERROR.  We record how many bytes are currently in the
    // ring buffer -- those belong to the previous frame and must be
    // discarded before reading the new start code.
    Serial2.onReceiveError([this](hardwareSerial_error_t err) {
        if (err == UART_BREAK_ERROR) {
            _preBreakBytes = Serial2.available();
            _breakDetected = true;
        }
    });

    Serial.printf("[DMXComm] DMX slave ready  base_ch=%d  (Ch %d-%d)\n",
                  _baseChannel, _baseChannel, _baseChannel + NUM_MOTORS - 1);
}

bool DMXComm::update() {
    // -- Handle break: discard leftover bytes from previous frame -------------
    if (_breakDetected) {
        _breakDetected = false;
        int toDiscard = _preBreakBytes;
        while (toDiscard-- > 0 && Serial2.available()) {
            Serial2.read();
        }
        _rxState = WAIT_SC;
        _rxPos   = 0;
        return false;
    }

    // -- State machine: drain whatever bytes are available --------------------
    while (Serial2.available()) {
        uint8_t b = (uint8_t)Serial2.read();

        switch (_rxState) {
        case WAIT_BREAK:
            // Not yet synchronised -- discard until next break.
            break;

        case WAIT_SC:
            // First byte after break must be the null start code (0x00).
            if (b == 0x00) {
                _rxState = READ_DATA;
                _rxPos   = 0;
            } else {
                // Non-null start code (e.g. RDM) -- skip this frame.
                _rxState = WAIT_BREAK;
            }
            break;

        case READ_DATA:
            if (_rxPos < 512) {
                _rxBuf[_rxPos++] = b;

                // Stop as soon as we have all the channels we need.
                // _rxBuf[0] holds the start-code byte; channel N is at _rxBuf[N].
                uint16_t needed = _baseChannel + NUM_MOTORS;
                if (_rxPos >= needed) {
                    _lastFrameMs = millis();
                    for (uint8_t i = 0; i < NUM_MOTORS; i++) {
                        _speeds[i] = _rxBuf[_baseChannel + i];
                    }
                    _rxState = WAIT_BREAK;  // wait for next BREAK
                    return true;            // caller: new speeds ready
                }
            } else {
                _rxState = WAIT_BREAK;      // overflow safety
            }
            break;
        }
    }
    return false;
}

bool DMXComm::isLinked() const {
    return (millis() - _lastFrameMs) < LINK_TIMEOUT_MS;
}

void DMXComm::setBaseChannel(uint16_t ch) {
    if (ch < 1)   ch = 1;
    if (ch > 505) ch = 505;
    _baseChannel = ch;
    _saveChannel();
    Serial.printf("[DMXComm] Base channel -> %d  (Ch %d-%d)\n",
                  ch, ch, ch + NUM_MOTORS - 1);
}

void DMXComm::_loadChannel() {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, true);
    _baseChannel = prefs.getUShort(NVS_KEY, 1);
    prefs.end();
    if (_baseChannel < 1 || _baseChannel > 505) _baseChannel = 1;
}

void DMXComm::_saveChannel() {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, false);
    prefs.putUShort(NVS_KEY, _baseChannel);
    prefs.end();
}

