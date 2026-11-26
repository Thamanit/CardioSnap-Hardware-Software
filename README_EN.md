# CardioSnap Hardware & Software

[ภาษาไทย](README_TH.md)

## About

CardioSnap is a prototype for reading and displaying ECG, PCG, PPG, and body temperature signals. It uses an ESP32-C3 and provides real-time monitoring through a web browser.

> **Note:** This project is an educational and experimental prototype. It is not a medical device and must not be used for diagnosis or treatment decisions.

## Features

- Read and display ECG and PCG signals in real time
- Display heart rate from ECG and PPG, estimated SpO2, and temperature
- Detect ECG lead-off status
- Record approximately 30 seconds of data and download ECG, PPG, and TEMP (CSV) and PCG (WAV) files
- Show device status on an OLED display

## Main Hardware

- ESP32-C3 Super Mini
- ECG analog front end with lead-off outputs
- PCG sensor
- MAX30102 for PPG
- MLX90614 for temperature
- 128 × 32 SSD1306 OLED display

## Pin Connections

| Signal/Device | GPIO or connection |
| --- | --- |
| ECG analog | GPIO 0 |
| PCG analog | GPIO 1 |
| ECG Lead Off (+) | GPIO 4 |
| ECG Lead Off (-) | GPIO 3 |
| I2C SDA | GPIO 8 |
| I2C SCL | GPIO 9 |
| OLED I2C address | `0x3C` |
| MAX30102 and MLX90614 | I2C |

Check the circuit diagram and the voltage requirements of each component before connecting the hardware.

## Sampling Rates

| Signal | Firmware setting |
| --- | --- |
| ECG | 250 Hz |
| PCG | 500 Hz |
| PPG | 100 Hz |
| Temperature | 2 Hz |

## Software Requirements

- Arduino IDE
- ESP32 Arduino Core and an ESP32-C3 board definition
- `SparkFun MAX3010x Sensor Library`
- `Adafruit MLX90614`
- `Adafruit GFX Library`
- `Adafruit SSD1306`

`WiFi`, `WebServer`, and `Wire` are included with the ESP32 Arduino Core.

## Upload and Use

1. Open `ECG_MI_PPG_C_W3_V3_028/ECG_MI_PPG_C_W3_V3_028.ino` in Arduino IDE.
2. Install the libraries listed above and select the board that matches your ESP32-C3.
3. Check the wiring and configure the Wi-Fi access point in the `.ino` file before uploading.
4. Upload the firmware, then connect a phone or computer to the device's Wi-Fi access point.
5. Open `http://192.168.4.1` in a web browser to view the monitoring page.
6. Press the recording button to capture approximately 30 seconds of data. The files will be downloaded by the browser.

**Before public release or real-world use:** Change the Wi-Fi access point password configured in the `.ino` file. Do not publish passwords or other secrets in a public repository.

## Project Files

- `ECG_MI_PPG_C_W3_V3_028/ECG_MI_PPG_C_W3_V3_028.ino` — Main firmware and sensor reading
- `ECG_MI_PPG_C_W3_V3_028/app_httpd.cpp` — Web page and HTTP endpoints
- `ECG_MI_PPG_C_W3_V3_028/app_httpd.h` — Shared data and web function declarations
- `CardioSnap_Software_Report_Manual_TH.docx` and `CardioSnap_Software_Report_Manual_EN.docx` — Software manuals
- `CardioSnap_Wiring_Report_TH.docx` and `CardioSnap_Wiring_Report_EN.docx` — Wiring reports
