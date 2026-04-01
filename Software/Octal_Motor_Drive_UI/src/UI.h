#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include "Config.h"
#include "MotorControlProtocol.h"
#include "Animations.h"

enum AppState { STATE_DISABLED, STATE_LOCAL_MANUAL, STATE_LOCAL_ANIM, STATE_ANIMCOM };

class UI {
public:
    void begin(TFT_eSPI& tft, SPIClass& vspiBus);
    bool update(const uint8_t speeds[], bool linked = false, const int8_t animComPercents[] = nullptr);
    AppState getState()        const { return _state; }
    void getLocalSpeeds(uint8_t out[]) const;
    uint8_t  getSelectedAnim()  const { return _selectedAnim; }
    uint16_t getRemoteChannel()    const { return _remoteBaseChannel; }
    void setRemoteChannel(uint16_t ch);
    void invalidate()              { _needsFullRedraw = true; }
    void setMotorFault(bool fault);
    void setEndstops(uint8_t mask);
private:
    static constexpr int HEADER_H=20, BUTTON_Y=20, BUTTON_H=40, CONTENT_Y=60, CONTENT_H=180, SCREEN_W=320, SCREEN_H=240, BTN_W=80;
    static constexpr int GRID_COLS=2, GRID_ROWS=4, CELL_W=160, CELL_H=45;
    static constexpr int SLIDER_ROW_H=CONTENT_H/NUM_MOTORS, SLIDER_LBL_W=30, SLIDER_VAL_W=58;
    static constexpr int SLIDER_X=SLIDER_LBL_W, SLIDER_W=SCREEN_W-SLIDER_LBL_W-SLIDER_VAL_W, SLIDER_MID_X=SLIDER_X+SLIDER_W/2;
    static constexpr int ANIM_COLS=2, ANIM_BTN_W=SCREEN_W/ANIM_COLS, ANIM_ROWS=4, ANIM_BTN_H=CONTENT_H/ANIM_ROWS;
    static constexpr int REMOTE_ROW_H=14, REMOTE_MOTOR_H=REMOTE_ROW_H*NUM_MOTORS, REMOTE_STATUS_Y=CONTENT_Y+REMOTE_MOTOR_H, REMOTE_STATUS_H=CONTENT_H-REMOTE_MOTOR_H;
    static constexpr int DCHN_BTN_Y=REMOTE_STATUS_Y+18, DCHN_BTN_H=28;
    static constexpr int DCHN_LL_X=0, DCHN_L_X=50, DCHN_DSP_X=95, DCHN_DSP_W=130, DCHN_R_X=225, DCHN_RR_X=270, DCHN_WLG=50, DCHN_WSM=45;
    static constexpr uint16_t C_BG=TFT_BLACK, C_HEADER=0x2945, C_TEXT=TFT_WHITE;
    static constexpr uint16_t C_FWD=TFT_GREEN, C_REV=TFT_RED, C_ZERO=0x4208;
    static constexpr uint16_t C_BTN_DIS=TFT_RED, C_BTN_LOC=TFT_GREEN, C_BTN_ANI=0xFD20, C_BTN_REMOTE=TFT_CYAN, C_BTN_OFF=0x4208;
    static constexpr uint16_t C_ANIM_SEL=0xFD20, C_ANIM_UNSEL=0x2945;
    static constexpr uint16_t C_SLIDER_TRACK=0x4208, C_SLIDER_HANDLE=TFT_YELLOW;
    static constexpr uint16_t C_LINK_ON=TFT_GREEN, C_LINK_OFF=0x4208;
    static constexpr uint16_t C_FAULT_BORDER=TFT_RED, C_FAULT_BG=0x2000, C_FAULT_TEXT=TFT_YELLOW;
    static constexpr uint16_t C_REMOTE_PANEL=0x1082, C_REMOTE_CH_BG=0x000F, C_REMOTE_CH_TEXT=TFT_CYAN;
    TFT_eSPI* _tft=nullptr; XPT2046_Touchscreen* _ts=nullptr;
    AppState _state=STATE_ANIMCOM;
    uint8_t _localSpeeds[NUM_MOTORS], _prevSpeeds[NUM_MOTORS];
    int8_t _animComPercents[NUM_MOTORS], _prevAnimComPercents[NUM_MOTORS];
    bool _prevLinked=false, _needsFullRedraw=true, _localChanged=false, _motorFault=false;
    bool _remoteBtnHeld=false, _showAnimComPercents=false;
    int8_t _activeDragRow=-1;
    uint8_t _endstops=0, _selectedAnim=0;
    uint16_t _remoteBaseChannel=1;
    void _drawAll(const uint8_t speeds[], bool linked);
    void _drawHeader(bool linked);
    void _drawModeButtons();
    void _drawContent(const uint8_t speeds[]);
    void _drawStatusGrid(const uint8_t speeds[]);
    void _drawStatusCell(uint8_t idx, uint8_t speed);
    void _drawSliders(const uint8_t speeds[]);
    void _drawSliderRow(uint8_t idx, uint8_t speed);
    void _drawFaultBox();
    void _drawAnimButtons();
    void _drawOneAnimButton(uint8_t idx, bool selected);
    void _drawAnimComContent(const uint8_t speeds[]);
    void _drawAnimComMotorRow(uint8_t idx, uint8_t speed, int16_t displayPct, bool useDisplayPct);
    void _drawAnimComStatus();
    int _mapTouchX(int raw) const;
    int _mapTouchY(int raw) const;
    void _handleTouch(int sx, int sy);
    int _sliderRowY(uint8_t i) const { return CONTENT_Y+i*SLIDER_ROW_H; }
    int _cellX(uint8_t i) const { return (i%GRID_COLS)*CELL_W; }
    int _cellY(uint8_t i) const { return CONTENT_Y+(i/GRID_COLS)*CELL_H; }
    int _remoteRowY(uint8_t i) const { return CONTENT_Y+i*REMOTE_ROW_H; }
    int    _speedToSliderX(uint8_t s) const { return SLIDER_X+(int)s*SLIDER_W/255; }
    uint8_t _sliderXToSpeed(int px)   const { int v=(int)(px-SLIDER_X)*255/SLIDER_W; return (uint8_t)constrain(v,0,255); }
};

