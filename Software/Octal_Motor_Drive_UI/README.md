# ESP32 CYD – PlatformIO Starter Project

## Board: ESP32-2432S028R ("Cheap Yellow Display")

### Hardware Summary
| Function       | GPIO  | Notes                              |
|----------------|-------|------------------------------------|
| TFT MISO       | 12    | HSPI                               |
| TFT MOSI       | 13    | HSPI                               |
| TFT SCLK       | 14    | HSPI                               |
| TFT CS         | 15    |                                    |
| TFT DC         | 2     |                                    |
| TFT RST        | -1    | Tied to 3V3 on board               |
| TFT Backlight  | 21    | HIGH = on                          |
| Touch CS       | 33    | Shares HSPI with display           |
| RGB LED Red    | 4     | Active LOW                         |
| RGB LED Green  | 16    | Active LOW                         |
| RGB LED Blue   | 17    | Active LOW                         |
| SD Card CS     | 5     | Uses VSPI                          |
| I2C SDA        | 22    | CN1 expansion connector            |
| I2C SCL        | 27    | CN1 expansion connector            |

### Libraries Used
- **TFT_eSPI** by Bodmer – display driver
- **XPT2046_Touchscreen** by Paul Stoffregen – touch driver

### Key Design Decisions
- **HSPI is used** for the display and touch (`USE_HSPI_PORT` flag).  
  The SD card occupies VSPI (pins 5/18/19/23), so the display must use HSPI.
- **TFT_eSPI is configured entirely via `-D` build flags** in `platformio.ini`.  
  No `User_Setup.h` file is needed; `USER_SETUP_LOADED` tells the library to skip its default.
- **I2C** is initialised with `Wire.begin(22, 27)` matching the physical expansion connector.

### Getting Started
1. Open this folder in VS Code with the PlatformIO extension installed.
2. PlatformIO will automatically install the required libraries on first build.
3. Select **Upload** (→) to flash the board.
4. Open the Serial Monitor at **115200 baud** to see the I2C scan results and touch coordinates.

### Touch Calibration
The constants `TOUCH_X_MIN/MAX` and `TOUCH_Y_MIN/MAX` in `main.cpp` are typical values for the
CYD but vary between units. Run the sketch and note the raw values printed to Serial when you
touch each corner, then update the constants to match your board.
