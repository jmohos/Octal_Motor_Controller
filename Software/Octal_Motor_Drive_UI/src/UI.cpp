#include "UI.h"

void UI::begin(TFT_eSPI& tft, SPIClass& vspiBus) {
    _tft = &tft;
    _ts  = new XPT2046_Touchscreen(TOUCH_CS, TOUCH_IRQ);
    _tft->init();
    _tft->invertDisplay(true);
    _tft->setRotation(1);
    _tft->fillScreen(C_BG);
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
    vspiBus.begin(VSPI_SCLK, VSPI_MISO, VSPI_MOSI, TOUCH_CS);
    _ts->begin(vspiBus);
    _ts->setRotation(1);
    memset(_localSpeeds, MCP_SPEED_IDLE, sizeof(_localSpeeds));
    memset(_prevSpeeds,  MCP_SPEED_IDLE, sizeof(_prevSpeeds));
    _needsFullRedraw = true;
}

bool UI::update(const uint8_t speeds[], bool linked) {
    _localChanged = false;
    if (_ts->tirqTouched() && _ts->touched()) {
        TS_Point p = _ts->getPoint();
        if (p.z >= TOUCH_PRESSURE_MIN && p.z < TOUCH_PRESSURE_MAX) {
            int sx = constrain(_mapTouchX(p.x), 0, SCREEN_W - 1);
            int sy = constrain(_mapTouchY(p.y), 0, SCREEN_H - 1);
            _handleTouch(sx, sy);
        }
    } else {
        _activeDragRow = -1;
        _dmxBtnHeld = false;
    }
    bool linkChanged = (linked != _prevLinked);
    if (_needsFullRedraw) {
        _prevLinked = linked;
        const uint8_t* src = (_state == STATE_LOCAL_MANUAL) ? _localSpeeds : speeds;
        _drawAll(src, linked);
        memcpy(_prevSpeeds, src, NUM_MOTORS);
        _needsFullRedraw = false;
        return _localChanged;
    }
    if (linkChanged) {
        _prevLinked = linked;
        _drawHeader(linked);
        if (_state == STATE_DMX) _drawDMXChannelEditor();
    }
    const uint8_t* src = (_state == STATE_LOCAL_MANUAL) ? _localSpeeds : speeds;
    if (_state == STATE_LOCAL_MANUAL) {
        for (uint8_t i = 0; i < NUM_MOTORS; i++)
            if (src[i] != _prevSpeeds[i]) { _drawSliderRow(i, src[i]); _prevSpeeds[i] = src[i]; }
    } else if (_state == STATE_DISABLED) {
        for (uint8_t i = 0; i < NUM_MOTORS; i++)
            if (src[i] != _prevSpeeds[i]) { _drawStatusCell(i, src[i]); _prevSpeeds[i] = src[i]; }
    } else if (_state == STATE_DMX) {
        for (uint8_t i = 0; i < NUM_MOTORS; i++)
            if (src[i] != _prevSpeeds[i]) { _drawDMXMotorRow(i, src[i]); _prevSpeeds[i] = src[i]; }
    }
    return _localChanged;
}

void UI::getLocalSpeeds(uint8_t out[]) const { memcpy(out, _localSpeeds, NUM_MOTORS); }

void UI::setDMXChannel(uint16_t ch) {
    if (ch < 1) ch = 1;
    if (ch > 505) ch = 505;
    _dmxBaseChannel = ch;
    if (_state == STATE_DMX && !_needsFullRedraw) _drawDMXChannelEditor();
}

// ---------------------------------------------------------------------------
void UI::_drawAll(const uint8_t speeds[], bool linked) {
    _tft->fillScreen(C_BG);
    _drawHeader(linked);
    _drawModeButtons();
    _drawContent(speeds);
}

void UI::_drawHeader(bool linked) {
    _tft->fillRect(0, 0, SCREEN_W, HEADER_H, C_HEADER);
    _tft->setTextColor(C_TEXT, C_HEADER);
    _tft->setTextSize(1);
    _tft->setTextDatum(ML_DATUM);
    _tft->drawString("MOTOR CTRL", 4, HEADER_H / 2);
    char buf[12];
    snprintf(buf, sizeof(buf), "ID:%02X", NODE_ID);
    _tft->setTextDatum(MR_DATUM);
    _tft->drawString(buf, SCREEN_W - 56, HEADER_H / 2);
    uint16_t dotColor = linked ? C_LINK_ON : C_LINK_OFF;
    _tft->fillCircle(SCREEN_W - 40, HEADER_H / 2, 5, dotColor);
    _tft->setTextDatum(ML_DATUM);
    _tft->setTextColor(C_TEXT, C_HEADER);
    _tft->drawString("DMX", SCREEN_W - 32, HEADER_H / 2);
}

void UI::_drawModeButtons() {
    const char* labels[4]       = { "DISABLED", "MANUAL", "ANIM", "DMX" };
    uint16_t    activeColors[4] = { C_BTN_DIS, C_BTN_LOC, C_BTN_ANI, C_BTN_DMX };
    int active = (int)_state;
    for (int i = 0; i < 4; i++) {
        int      bx    = i * BTN_W;
        uint16_t bgCol = (i == active) ? activeColors[i] : C_BTN_OFF;
        _tft->fillRect(bx, BUTTON_Y, BTN_W - 1, BUTTON_H, bgCol);
        _tft->drawRect(bx, BUTTON_Y, BTN_W - 1, BUTTON_H, C_TEXT);
        _tft->setTextColor(C_TEXT, bgCol);
        _tft->setTextDatum(MC_DATUM);
        _tft->setTextSize(1);
        _tft->drawString(labels[i], bx + BTN_W / 2, BUTTON_Y + BUTTON_H / 2);
    }
}

void UI::_drawContent(const uint8_t speeds[]) {
    _tft->fillRect(0, CONTENT_Y, SCREEN_W, CONTENT_H, C_BG);
    if      (_motorFault)                  _drawFaultBox();
    else if (_state == STATE_LOCAL_MANUAL) _drawSliders(speeds);
    else if (_state == STATE_LOCAL_ANIM)   _drawAnimButtons();
    else if (_state == STATE_DMX)          _drawDMXContent(speeds);
    else                                   _drawStatusGrid(speeds);
}

void UI::_drawStatusGrid(const uint8_t speeds[]) {
    for (uint8_t i = 0; i < NUM_MOTORS; i++) _drawStatusCell(i, speeds[i]);
}

void UI::_drawStatusCell(uint8_t idx, uint8_t speed) {
    int cx = _cellX(idx), cy = _cellY(idx);
    _tft->fillRect(cx + 1, cy + 1, CELL_W - 2, CELL_H - 2, C_BG);
    char lbl[4]; snprintf(lbl, sizeof(lbl), "M%d", idx + 1);
    _tft->setTextColor(C_TEXT, C_BG);
    _tft->setTextDatum(ML_DATUM);
    _tft->setTextSize(1);
    _tft->drawString(lbl, cx + 3, cy + CELL_H / 2);
    uint16_t esDotCol = (_endstops & (1u << idx)) ? TFT_RED : C_ZERO;
    _tft->fillCircle(cx + 20, cy + CELL_H / 2, 3, esDotCol);
    const int BAR_X = cx + 27, BAR_W = 80, BAR_Y = cy + CELL_H / 2 - 5, BAR_H = 10;
    _tft->fillRect(BAR_X, BAR_Y, BAR_W, BAR_H, C_ZERO);
    int16_t delta = (int16_t)speed - MCP_SPEED_IDLE;
    if (delta != 0) {
        int filled = (delta > 0) ? (delta * BAR_W / 128) : ((-delta) * BAR_W / 127);
        if (filled > BAR_W) filled = BAR_W;
        uint16_t col = (delta > 0) ? C_FWD : C_REV;
        if (delta > 0) _tft->fillRect(BAR_X, BAR_Y, filled, BAR_H, col);
        else           _tft->fillRect(BAR_X + BAR_W - filled, BAR_Y, filled, BAR_H, col);
    }
    int16_t pct = (delta > 0) ? (delta * 100 / 128) : (delta * 100 / 127);
    char val[8];
    if (delta == 0) snprintf(val, sizeof(val), "  0%%");
    else            snprintf(val, sizeof(val), "%+d%%", (int)pct);
    _tft->setTextDatum(MR_DATUM);
    _tft->setTextColor(C_TEXT, C_BG);
    _tft->drawString(val, cx + CELL_W - 3, cy + CELL_H / 2);
    _tft->drawRect(cx, cy, CELL_W, CELL_H, C_ZERO);
}

void UI::_drawSliders(const uint8_t speeds[]) {
    for (uint8_t i = 0; i < NUM_MOTORS; i++) _drawSliderRow(i, speeds[i]);
}

void UI::_drawSliderRow(uint8_t idx, uint8_t speed) {
    int ry = _sliderRowY(idx), rh = SLIDER_ROW_H;
    _tft->fillRect(0, ry, SCREEN_W, rh, C_BG);
    char lbl[4]; snprintf(lbl, sizeof(lbl), "M%d", idx + 1);
    _tft->setTextColor(C_TEXT, C_BG);
    _tft->setTextDatum(ML_DATUM);
    _tft->setTextSize(1);
    _tft->drawString(lbl, 3, ry + rh / 2);
    uint16_t esDotCol = (_endstops & (1u << idx)) ? TFT_RED : C_ZERO;
    _tft->fillCircle(22, ry + rh / 2, 3, esDotCol);
    _tft->fillRect(SLIDER_X, ry + rh / 2 - 2, SLIDER_W, 4, C_SLIDER_TRACK);
    _tft->drawFastVLine(SLIDER_MID_X, ry + 2, rh - 4, C_TEXT);
    _tft->fillCircle(_speedToSliderX(speed), ry + rh / 2, 6, C_SLIDER_HANDLE);
    int16_t delta = (int16_t)speed - MCP_SPEED_IDLE;
    int16_t pct   = (delta > 0) ? (delta * 100 / 128) : (delta * 100 / 127);
    char val[8];
    if (delta == 0) snprintf(val, sizeof(val), "  0%%");
    else            snprintf(val, sizeof(val), "%+d%%", (int)pct);
    _tft->setTextDatum(MR_DATUM);
    _tft->setTextColor(C_TEXT, C_BG);
    _tft->drawString(val, SCREEN_W - 2, ry + rh / 2);
}

void UI::setMotorFault(bool fault) {
    if (fault == _motorFault) return;
    _motorFault = fault;
    _tft->fillRect(0, CONTENT_Y, SCREEN_W, CONTENT_H, C_BG);
    uint8_t idle[NUM_MOTORS];
    memset(idle, MCP_SPEED_IDLE, NUM_MOTORS);
    if      (_motorFault)                  _drawFaultBox();
    else if (_state == STATE_LOCAL_MANUAL) _drawSliders(_localSpeeds);
    else if (_state == STATE_LOCAL_ANIM)   _drawAnimButtons();
    else if (_state == STATE_DMX)          _drawDMXContent(idle);
    else                                   _drawStatusGrid(idle);
}

void UI::setEndstops(uint8_t mask) {
    uint8_t changed = mask ^ _endstops;
    if (!changed) return;
    _endstops = mask;
    if (_motorFault || _state == STATE_LOCAL_ANIM) return;
    if (_state == STATE_LOCAL_MANUAL) {
        for (uint8_t i = 0; i < NUM_MOTORS; i++)
            if (changed & (1u << i)) _drawSliderRow(i, _localSpeeds[i]);
    } else if (_state == STATE_DMX) {
        for (uint8_t i = 0; i < NUM_MOTORS; i++)
            if (changed & (1u << i)) _drawDMXMotorRow(i, _prevSpeeds[i]);
    } else {
        for (uint8_t i = 0; i < NUM_MOTORS; i++)
            if (changed & (1u << i)) _drawStatusCell(i, _prevSpeeds[i]);
    }
}

void UI::_drawFaultBox() {
    const int BX=10, BY=CONTENT_Y+8, BW=SCREEN_W-20, BH=CONTENT_H-16;
    for (int i=0; i<3; i++) _tft->drawRect(BX+i, BY+i, BW-i*2, BH-i*2, C_FAULT_BORDER);
    _tft->fillRect(BX+3, BY+3, BW-6, BH-6, C_FAULT_BG);
    _tft->setTextColor(C_FAULT_TEXT, C_FAULT_BG);
    _tft->setTextDatum(TC_DATUM);
    _tft->setTextSize(2);
    _tft->drawString("! PWM DEVICE FAULT !", SCREEN_W/2, BY+10);
    _tft->drawFastHLine(BX+6, BY+34, BW-12, C_FAULT_BORDER);
    _tft->setTextSize(1);
    _tft->setTextColor(TFT_WHITE, C_FAULT_BG);
    const int LX=SCREEN_W/2, LS=14;
    int ly=BY+42;
    _tft->drawString("RP2040 not responding on I2C", LX, ly); ly+=LS;
    char addrLine[32];
    snprintf(addrLine, sizeof(addrLine), "Expected address: 0x%02X", MCP_I2C_ADDR);
    _tft->drawString(addrLine, LX, ly); ly+=LS+4;
    _tft->setTextColor(C_FAULT_TEXT, C_FAULT_BG);
    _tft->drawString("Motor output is DISABLED", LX, ly); ly+=LS+4;
    _tft->setTextColor(TFT_WHITE, C_FAULT_BG);
    _tft->drawString("Check wiring and power,", LX, ly); ly+=LS;
    _tft->drawString("then restart the controller.", LX, ly);
}

void UI::_drawAnimButtons() {
    for (uint8_t i=0; i<ANIM_PATTERN_COUNT; i++) _drawOneAnimButton(i, i==_selectedAnim);
    for (uint8_t i=ANIM_PATTERN_COUNT; i<ANIM_COLS*ANIM_ROWS; i++) {
        _tft->fillRect((i%ANIM_COLS)*ANIM_BTN_W+2, CONTENT_Y+(i/ANIM_COLS)*ANIM_BTN_H+2, ANIM_BTN_W-4, ANIM_BTN_H-4, C_BG);
    }
}

void UI::_drawOneAnimButton(uint8_t idx, bool selected) {
    int bx=(idx%ANIM_COLS)*ANIM_BTN_W, by=CONTENT_Y+(idx/ANIM_COLS)*ANIM_BTN_H;
    uint16_t bg = selected ? C_ANIM_SEL : C_ANIM_UNSEL;
    _tft->fillRect(bx+2, by+2, ANIM_BTN_W-4, ANIM_BTN_H-4, bg);
    _tft->drawRect(bx+2, by+2, ANIM_BTN_W-4, ANIM_BTN_H-4, C_TEXT);
    _tft->setTextColor(C_TEXT, bg);
    _tft->setTextDatum(MC_DATUM);
    _tft->setTextSize(2);
    _tft->drawString(ANIM_PATTERNS[idx].name, bx+ANIM_BTN_W/2, by+ANIM_BTN_H/2);
}

// ---------------------------------------------------------------------------
//  DMX mode drawing
// ---------------------------------------------------------------------------

void UI::_drawDMXContent(const uint8_t speeds[]) {
    for (uint8_t i = 0; i < NUM_MOTORS; i++) _drawDMXMotorRow(i, speeds[i]);
    _drawDMXChannelEditor();
}

void UI::_drawDMXMotorRow(uint8_t idx, uint8_t speed) {
    // 2-column × 4-row grid; each cell is 160×28 px
    const int COLS = 2;
    const int CW   = SCREEN_W / COLS;                     // 160
    const int CH   = DMX_MOTOR_H / (NUM_MOTORS / COLS);   // 28
    int cx = (idx % COLS) * CW;
    int cy = CONTENT_Y + (idx / COLS) * CH;

    _tft->fillRect(cx, cy, CW, CH, C_BG);
    _tft->drawRect(cx, cy, CW, CH, C_ZERO);

    // Motor label (size 1, left)
    char lbl[4]; snprintf(lbl, sizeof(lbl), "M%d", idx + 1);
    _tft->setTextColor(C_TEXT, C_BG);
    _tft->setTextDatum(ML_DATUM);
    _tft->setTextSize(1);
    _tft->drawString(lbl, cx + 4, cy + CH / 2);

    // Endstop dot
    uint16_t esDotCol = (_endstops & (1u << idx)) ? TFT_RED : C_ZERO;
    _tft->fillCircle(cx + 22, cy + CH / 2, 3, esDotCol);

    // Speed value (size 2, right-aligned, colored)
    int16_t delta = (int16_t)speed - MCP_SPEED_IDLE;
    int16_t pct   = (delta > 0) ? (delta * 100 / 128) : (delta * 100 / 127);
    uint16_t valCol = (delta > 0) ? C_FWD : (delta < 0) ? C_REV : C_TEXT;
    char val[8];
    if (delta == 0) snprintf(val, sizeof(val), "0%%");
    else            snprintf(val, sizeof(val), "%+d%%", (int)pct);
    _tft->setTextColor(valCol, C_BG);
    _tft->setTextDatum(MR_DATUM);
    _tft->setTextSize(2);
    _tft->drawString(val, cx + CW - 4, cy + CH / 2);
}

void UI::_drawDMXChannelEditor() {
    _tft->fillRect(0, DMX_CHAN_Y, SCREEN_W, DMX_CHAN_H, C_DMX_PANEL);
    _tft->drawFastHLine(0, DMX_CHAN_Y, SCREEN_W, C_ZERO);

    // Title
    _tft->setTextColor(C_TEXT, C_DMX_PANEL);
    _tft->setTextDatum(MC_DATUM);
    _tft->setTextSize(1);
    _tft->drawString("BASE DMX CHANNEL", SCREEN_W / 2, DMX_CHAN_Y + 9);

    const int BY = DCHN_BTN_Y, BH = DCHN_BTN_H;
    uint16_t btnBg = 0x2945;

    // [<<]
    _tft->fillRect(DCHN_LL_X+1, BY, DCHN_WLG-2, BH, btnBg);
    _tft->drawRect(DCHN_LL_X+1, BY, DCHN_WLG-2, BH, C_TEXT);
    _tft->setTextColor(C_TEXT, btnBg); _tft->setTextDatum(MC_DATUM);
    _tft->drawString("<<", DCHN_LL_X + DCHN_WLG/2, BY + BH/2);

    // [-]
    _tft->fillRect(DCHN_L_X+1, BY, DCHN_WSM-2, BH, btnBg);
    _tft->drawRect(DCHN_L_X+1, BY, DCHN_WSM-2, BH, C_TEXT);
    _tft->setTextColor(C_TEXT, btnBg);
    _tft->drawString("-", DCHN_L_X + DCHN_WSM/2, BY + BH/2);

    // [CH nnn]
    _tft->fillRect(DCHN_DSP_X+1, BY, DCHN_DSP_W-2, BH, C_DMX_CH_BG);
    _tft->drawRect(DCHN_DSP_X+1, BY, DCHN_DSP_W-2, BH, C_DMX_CH_TEXT);
    char chBuf[12]; snprintf(chBuf, sizeof(chBuf), "CH %03d", _dmxBaseChannel);
    _tft->setTextColor(C_DMX_CH_TEXT, C_DMX_CH_BG);
    _tft->drawString(chBuf, DCHN_DSP_X + DCHN_DSP_W/2, BY + BH/2);

    // [+]
    _tft->fillRect(DCHN_R_X+1, BY, DCHN_WSM-2, BH, btnBg);
    _tft->drawRect(DCHN_R_X+1, BY, DCHN_WSM-2, BH, C_TEXT);
    _tft->setTextColor(C_TEXT, btnBg);
    _tft->drawString("+", DCHN_R_X + DCHN_WSM/2, BY + BH/2);

    // [>>]
    _tft->fillRect(DCHN_RR_X+1, BY, DCHN_WLG-2, BH, btnBg);
    _tft->drawRect(DCHN_RR_X+1, BY, DCHN_WLG-2, BH, C_TEXT);
    _tft->setTextColor(C_TEXT, btnBg);
    _tft->drawString(">>", DCHN_RR_X + DCHN_WLG/2, BY + BH/2);

    // Status bar: link dot + channel range + LINKED/NO SIGNAL
    int statusY = DCHN_BTN_Y + DCHN_BTN_H + 4;
    _tft->fillRect(0, statusY, SCREEN_W, DMX_CHAN_Y + DMX_CHAN_H - statusY, C_DMX_PANEL);
    uint16_t linkCol = _prevLinked ? C_LINK_ON : C_LINK_OFF;
    _tft->fillCircle(10, statusY + 6, 4, linkCol);
    char rangeBuf[24];
    snprintf(rangeBuf, sizeof(rangeBuf), "Ch %03d - %03d",
             _dmxBaseChannel, _dmxBaseChannel + NUM_MOTORS - 1);
    _tft->setTextColor(C_TEXT, C_DMX_PANEL);
    _tft->setTextDatum(ML_DATUM);
    _tft->drawString(rangeBuf, 20, statusY + 6);
    _tft->setTextDatum(MR_DATUM);
    _tft->setTextColor(_prevLinked ? C_LINK_ON : TFT_RED, C_DMX_PANEL);
    _tft->drawString(_prevLinked ? "LINKED" : "NO SIGNAL", SCREEN_W - 4, statusY + 6);
}

// ---------------------------------------------------------------------------
//  Touch handling
// ---------------------------------------------------------------------------

void UI::_handleTouch(int sx, int sy) {
    // Slider drag latch
    if (!_motorFault && _activeDragRow >= 0) {
        if (sx >= SLIDER_X) {
            uint8_t newSpeed = _sliderXToSpeed(sx);
            if (newSpeed != _localSpeeds[_activeDragRow]) {
                _localSpeeds[_activeDragRow] = newSpeed;
                _drawSliderRow((uint8_t)_activeDragRow, newSpeed);
                _prevSpeeds[_activeDragRow] = newSpeed;
                _localChanged = true;
            }
        }
        return;
    }

    // Mode buttons
    if (sy >= BUTTON_Y && sy < CONTENT_Y) {
        AppState newState;
        if      (sx < BTN_W)   newState = STATE_DISABLED;
        else if (sx < BTN_W*2) newState = STATE_LOCAL_MANUAL;
        else if (sx < BTN_W*3) newState = STATE_LOCAL_ANIM;
        else                   newState = STATE_DMX;
        if (newState != _state) {
            _state = newState;
            _needsFullRedraw = true;
            _drawModeButtons();
        }
        return;
    }

    // Anim pattern buttons
    if (!_motorFault && _state == STATE_LOCAL_ANIM && sy >= CONTENT_Y) {
        int col=sx/ANIM_BTN_W, row=(sy-CONTENT_Y)/ANIM_BTN_H;
        int idx = row*ANIM_COLS + col;
        if (idx < 0 || idx >= (int)ANIM_PATTERN_COUNT) return;
        if ((uint8_t)idx != _selectedAnim) {
            uint8_t prev = _selectedAnim;
            _selectedAnim = (uint8_t)idx;
            _drawOneAnimButton(prev, false);
            _drawOneAnimButton(_selectedAnim, true);
            _localChanged = true;
        }
        return;
    }

    // Sliders
    if (!_motorFault && _state == STATE_LOCAL_MANUAL && sy >= CONTENT_Y) {
        int rowIdx = (sy - CONTENT_Y) / SLIDER_ROW_H;
        if (rowIdx < 0 || rowIdx >= NUM_MOTORS || sx < SLIDER_X) return;
        _activeDragRow = (int8_t)rowIdx;
        uint8_t newSpeed = _sliderXToSpeed(sx);
        if (newSpeed != _localSpeeds[rowIdx]) {
            _localSpeeds[rowIdx] = newSpeed;
            _drawSliderRow((uint8_t)rowIdx, newSpeed);
            _prevSpeeds[rowIdx] = newSpeed;
            _localChanged = true;
        }
        return;
    }

    // DMX channel editor buttons
    if (!_motorFault && _state == STATE_DMX &&
        sy >= DCHN_BTN_Y && sy < DCHN_BTN_Y + DCHN_BTN_H) {
        if (!_dmxBtnHeld) {
            int delta = 0;
            if      (sx < DCHN_L_X)   delta = -10;  // [<<]
            else if (sx < DCHN_DSP_X) delta = -1;   // [-]
            else if (sx < DCHN_R_X)   delta = 0;    // display (ignore)
            else if (sx < DCHN_RR_X)  delta = +1;   // [+]
            else                      delta = +10;  // [>>]
            if (delta != 0) {
                int16_t newCh = (int16_t)_dmxBaseChannel + delta;
                if (newCh < 1)   newCh = 1;
                if (newCh > 505) newCh = 505;
                _dmxBaseChannel = (uint16_t)newCh;
                _drawDMXChannelEditor();
                _localChanged = true;
                _dmxBtnHeld = true;
            }
        }
        return;
    }
}

int UI::_mapTouchX(int raw) const { return map(raw, TOUCH_X_MIN, TOUCH_X_MAX, 0, SCREEN_W); }
int UI::_mapTouchY(int raw) const { return map(raw, TOUCH_Y_MIN, TOUCH_Y_MAX, 0, SCREEN_H); }
