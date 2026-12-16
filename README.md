# RoboMate – Final Liquid Glass v3.1

**A smart desktop study assistant powered by ESP32**

## 1. Project Overview

RoboMate is a desktop study assistant designed to help students organize their schoolwork and manage focused study sessions.

It combines an ESP32 microcontroller, an ultrasonic distance sensor, a small TFT display, an RGB LED, a buzzer, and a rotary encoder. It also provides a web-based dashboard with a modern Liquid Glass design.

The system can manage tasks and schedules, control study and break sessions, and detect whether someone is sitting at their desk.

## 2. Hardware Components

- ESP32-WROOM-32E / ESP32 DevKit
- RB-TFT1.8 display (ST7735R, 128 × 160 pixels)
- HC-SR04 ultrasonic distance sensor
- KY-040 rotary encoder
- KY-009 RGB LED
- Buzzer
- Breadboard and jumper wires
- USB cable and power source

## 3. Wiring

| Component | Pin | ESP32 GPIO |
|---|---|---:|
| TFT display | SCL / SCK | 18 |
| TFT display | SDA / MOSI | 23 |
| TFT display | DC | 16 |
| TFT display | RES | 17 |
| TFT display | CS | 19 |
| Ultrasonic sensor | TRIG | 13 |
| Ultrasonic sensor | ECHO | 14 |
| Rotary encoder | CLK | 33 |
| Rotary encoder | DT | 27 |
| Rotary encoder | SW | 22 |
| RGB LED | Red | 25 |
| RGB LED | Green | 26 |
| RGB LED | Blue | 32 |
| Buzzer | Signal | 4 |

### Power connections

- TFT VCC → 3.3V
- TFT GND → GND
- HC-SR04 VCC → VIN / 5V
- HC-SR04 GND → GND
- Encoder + → 3.3V
- Encoder GND → GND
- All components share a common GND.

**Important:** The HC-SR04 ECHO pin outputs 5V. Use a voltage divider before connecting it to ESP32 GPIO14. ESP32 GPIO pins are designed for 3.3V logic.

## 4. Software and Libraries

The firmware is written in C++ using the Arduino framework.

Required libraries:

- Adafruit GFX Library
- Adafruit ST7735 and ST7789 Library
- ESP32 Arduino Core (includes WiFi, WebServer and Preferences)

The project uses ESP32 Preferences to save tasks, schedule entries, and settings in non-volatile storage.

## 5. Installation and Setup

1. Install the Arduino IDE.
2. Install the ESP32 board package.
3. Install the required display libraries.
4. Open `RoboMate_Final_LiquidGlass_v3_1.ino`.
5. Select the appropriate ESP32 board and COM port.
6. Compile and upload the firmware.
7. Wait for RoboMate to start.

### Connecting to the website

RoboMate creates its own Wi-Fi access point.

- **Wi-Fi name:** `RoboMate`
- **Password:** `studyrobot26`
- **Website:** [http://192.168.4.1](http://192.168.4.1)

Connect a laptop or other device to the RoboMate network and open the website in a browser.

The website is served directly by the ESP32.

### School Wi-Fi configuration

The firmware contains two optional Wi-Fi settings:

```cpp
const char* WIFI_SSID = "";
const char* WIFI_PASSWORD = "";
```

These are intentionally left blank so the school's Wi-Fi credentials can be entered later.

The RoboMate access point works independently of this optional connection. An internet connection is needed for NTP time synchronization, and the school network must permit it.

## 6. Main Features

### TFT Display

The small display provides a dashboard and device interface, including study information and navigation.

### Web Dashboard

The Liquid Glass website provides:

- Overview dashboard
- Task management
- Schedule management
- Focus timer
- Study insights
- Settings

### Task Management

Tasks can be managed through the website. Task information is stored on the ESP32 and synchronized with the dashboard.

The firmware supports up to 12 tasks.

### Schedule Management

Schedule entries can be added and managed through the website. The information is stored on the ESP32.

The firmware supports up to 12 schedule entries.

### Smart Study Timer

The study timer supports focus and break modes.

- Focus duration can be adjusted from 5 to 120 minutes.
- Break duration can be adjusted from 1 to 30 minutes.
- Timer settings are saved on the ESP32.
- Focus time pauses when the desk sensor detects an empty desk.
- Break time continues independently of desk presence.
- Completing a focus session increases the saved session count and switches to break mode.

### Desk Detection

The HC-SR04 ultrasonic distance sensor measures the distance in front of RoboMate to estimate whether someone is sitting at the desk.

### RGB LED and Buzzer

The RGB LED provides visual status feedback, while the buzzer provides audible feedback for device interactions.

### Rotary Encoder

The rotary encoder provides physical navigation and interaction with the device interface.

## 7. Data Storage

RoboMate uses ESP32 Preferences (non-volatile storage) to retain:

- Tasks
- Schedule entries
- Focus duration
- Break duration
- Completed study-session count

This means saved information can remain available after the device restarts.

## 8. System Architecture

The ESP32 acts as the central controller.

It:

- Reads the ultrasonic sensor.
- Controls the TFT display, RGB LED and buzzer.
- Manages the study timer.
- Stores tasks, schedules and settings.
- Hosts the web server.
- Exchanges data with the Liquid Glass website through HTTP endpoints.

The website communicates directly with the ESP32, so the browser does not need a separate database or local storage copy for the device's data.

## 9. Troubleshooting

| Problem | Possible solution |
|---|---|
| ESP32 does not upload | Check the selected board, COM port and USB connection. |
| Display stays blank | Check the SPI wiring and display initialization settings. |
| Website does not open | Connect to the RoboMate Wi-Fi network and open `http://192.168.4.1`. |
| Sensor readings are incorrect | Check the sensor wiring and ECHO voltage divider. |
| Clock does not synchronize | Check the optional Wi-Fi credentials and whether the network permits NTP access. |
| Settings are not retained | Check that the ESP32 Preferences initialization succeeds. |

## 10. Project Goal

The goal of RoboMate is to create a practical study companion that combines physical hardware with a web-based interface.

By bringing task management, scheduling, desk detection and a focus timer together in one device, RoboMate aims to make studying more organized and help students maintain focused study sessions.

---

**Project:** RoboMate  
**Firmware version:** Final Liquid Glass v3.1  
**Microcontroller:** ESP32-WROOM-32E / ESP32 DevKit  
**Interface:** TFT display and Liquid Glass web dashboard  
**Website address:** `http://192.168.4.1`

## Final Hand-in Checklist

- [ ] Firmware compiles successfully.
- [ ] TFT display starts and shows the interface.
- [ ] RoboMate Wi-Fi access point is available.
- [ ] Website opens at `http://192.168.4.1`.
- [ ] Tasks and schedule entries can be managed.
- [ ] Focus timer starts, pauses and resets correctly.
- [ ] Desk detection pauses focus time when the desk is empty.
- [ ] Settings remain saved after restarting the ESP32.
