# RoboMate

**A smart desktop study assistant powered by an ESP32**

RoboMate is a desktop study assistant designed to help students organize schoolwork and build more focused study routines. It combines a physical device with a browser-based dashboard. The device measures distance near the desk, runs a focus/break timer, and provides information through a small TFT display. The dashboard provides a larger interface for tasks, schedules, and study sessions.

> **Documentation note:** This README describes the RoboMate Liquid Glass v3.1 firmware source currently available with the project. Features or wiring not implemented in that source are identified rather than assumed.

---

## Contents

- [1. Project overview](#1-project-overview)
- [2. Features](#2-features)
- [3. Hardware](#3-hardware)
- [4. Wiring](#4-wiring)
- [5. Safety notes](#5-safety-notes)
- [6. Software requirements](#6-software-requirements)
- [7. Installation](#7-installation)
- [8. Connecting to the dashboard](#8-connecting-to-the-dashboard)
- [9. Using RoboMate](#9-using-robomate)
- [10. Desk detection](#10-desk-detection)
- [11. Data storage](#11-data-storage)
- [12. System architecture](#12-system-architecture)
- [13. Troubleshooting](#13-troubleshooting)
- [14. Current implementation notes](#14-current-implementation-notes)
- [15. Project information](#15-project-information)

---

## 1. Project overview

RoboMate is intended to make studying at a desk more structured. Instead of repeatedly checking a phone for the remaining study time, a student can use the device's display or open the RoboMate dashboard in a browser.

The ESP32 is the central controller. It reads the ultrasonic sensor, controls the display and feedback components, runs the timer, stores data, and hosts the local web dashboard.

### Design

The enclosure is a compact wedge-shaped desktop device. The front panel contains:

- An HC-SR04 ultrasonic distance sensor.
- An RB-TFT 1.8-inch display.
- A KY-040 rotary encoder.
- Two planned/physical navigation buttons.
- Status lighting along the side edges.

The internal electronics are based on an ESP32-WROOM-32E development board.

## 2. Features

### Device interface

- Small TFT display for device status and study information.
- KY-040 rotary encoder for navigating the device interface.
- RGB LED for visual feedback.
- Buzzer for audible feedback.
- Startup and interface animations.

### Web dashboard

The dashboard uses a dark midnight-navy interface with ice-blue accents and a Liquid Glass visual style. It is served directly by the ESP32 and includes:

- **Overview** – a summary of tasks, focus sessions, and upcoming schedule items.
- **Tasks** – add, edit, complete, search, filter, and remove tasks.
- **Schedule** – add and remove planned events.
- **Focus** – start, pause, reset, and switch between focus and break modes.
- **Insights** – a summary of completed tasks, focus sessions, and planned events.
- **Settings** – focus and break duration preferences and device connection status.

### Focus timer

- Default focus duration: **25 minutes**.
- Default break duration: **5 minutes**.
- Focus duration can be set from **5 to 120 minutes**.
- Break duration can be set from **1 to 30 minutes**.
- During focus mode, the countdown pauses when the desk is detected as empty.
- During break mode, the countdown continues independently of desk presence.
- When a focus session finishes, the session counter increases and the dashboard can switch to break mode.

### Tasks and schedule

- The firmware has capacity for up to **12 tasks**.
- The firmware has capacity for up to **12 schedule entries**.
- Task information includes a name, category, priority, due date, and completion state.
- Schedule entries include a title, time, and duration.

## 3. Hardware

| Component | Purpose |
|---|---|
| ESP32-WROOM-32E / ESP32 DevKit | Main microcontroller; runs the firmware and web server |
| RB-TFT 1.8-inch display (ST7735R) | Displays device information |
| HC-SR04 ultrasonic sensor | Measures distance to estimate desk occupancy |
| KY-040 rotary encoder | Physical navigation and selection |
| KY-009 RGB LED | Visual status feedback |
| Buzzer | Audible feedback |
| Two pushbuttons | Planned/physical extra controls; see implementation note below |
| Breadboard and jumper wires | Prototyping and connections |
| USB cable and suitable power source | Powers and programs the ESP32 |

## 4. Wiring

The following pin map matches the available v3.1 firmware.

### TFT display — RB-TFT 1.8-inch (ST7735R)

| Display pin | ESP32 connection |
|---|---:|
| VCC | 3V3 |
| GND | GND |
| SCL / SCK | GPIO 18 |
| SDA / MOSI | GPIO 23 |
| DC | GPIO 16 |
| RES | GPIO 17 |
| CS | GPIO 19 |

The display uses SPI. On this module, **SDA is the SPI MOSI data line**, not an I²C SDA connection.

The display controller is initialized in the firmware with `INITR_BLACKTAB` and rotated to landscape using `setRotation(1)`. The resulting logical screen size is 160 × 128 pixels.

### HC-SR04 ultrasonic sensor

| Sensor pin | ESP32 connection |
|---|---:|
| VCC | VIN / 5V |
| GND | GND |
| TRIG | GPIO 13 |
| ECHO | GPIO 14 through a voltage divider |

### KY-040 rotary encoder

| Encoder pin | ESP32 connection |
|---|---:|
| CLK | GPIO 33 |
| DT | GPIO 27 |
| SW | GPIO 22 |
| + | 3V3 |
| GND | GND |

The firmware uses the encoder for navigation. A single click selects an item; a double click goes back.

### KY-009 RGB LED

| LED channel | ESP32 GPIO |
|---|---:|
| Red | GPIO 25 |
| Green | GPIO 26 |
| Blue | GPIO 32 |

The current firmware sets `COMMON_ANODE` to `false`, which assumes a common-cathode LED arrangement. Check the actual module type before wiring.

### Buzzer

| Buzzer connection | ESP32 connection |
|---|---:|
| Signal | GPIO 4 |
| GND | GND |

### Common ground

All components must share a common GND with the ESP32.

## 5. Safety notes

- **ESP32 GPIO pins use 3.3V logic. Do not connect a 5V signal directly to an ESP32 GPIO.**
- The HC-SR04 ECHO pin can output 5V. Use a suitable voltage divider between ECHO and GPIO 14.
- Power the TFT display from 3.3V as specified in this wiring plan.
- Use appropriate current-limiting resistors for the RGB LED if they are not already included on the module.
- Disconnect USB power before changing wiring.
- Check the pin labels on the actual modules; labels and layouts can vary between manufacturers.

## 6. Software requirements

### Development environment

- Arduino IDE.
- ESP32 board support package for Arduino.
- USB data cable suitable for programming the ESP32.

### Libraries

Install these libraries through the Arduino IDE Library Manager:

- **Adafruit GFX Library**
- **Adafruit ST7735 and ST7789 Library**

The firmware also uses ESP32 Arduino core features, including:

- `SPI`
- `WiFi`
- `WebServer`
- `Preferences`
- `time`

These are provided by the ESP32 Arduino core.

## 7. Installation

1. Install the Arduino IDE.
2. Install ESP32 board support using the Arduino IDE Boards Manager.
3. Install the Adafruit GFX and Adafruit ST7735/ST7789 libraries.
4. Open `RoboMate_Final_LiquidGlass_v3_1.ino`.
5. Select the matching ESP32 board, such as **ESP32 Dev Module**.
6. Select the correct serial/COM port.
7. Connect the ESP32 by USB.
8. Compile and upload the sketch.
9. Open the Serial Monitor if you need to inspect sensor readings or startup messages.

The exact board selection and upload settings can depend on the ESP32 development board and installed board-package version.

## 8. Connecting to the dashboard

The firmware starts a Wi-Fi access point on the ESP32.

| Setting | Value |
|---|---|
| Wi-Fi name (SSID) | `RoboMate` |
| Wi-Fi password | `studyrobot26` |
| Dashboard address | `http://192.168.4.1` |

1. Power on RoboMate.
2. On the laptop or other device, open the Wi-Fi network list.
3. Connect to **RoboMate** using the password above.
4. Open a browser.
5. Visit **http://192.168.4.1**.

The dashboard is embedded in the firmware and served by the ESP32. The laptop and RoboMate communicate over the local Wi-Fi connection; an internet connection is not required for the local dashboard.

### Optional internet connection and clock synchronization

The v3.1 source contains optional station-mode Wi-Fi settings:

```cpp
const char* WIFI_SSID = "";
const char* WIFI_PASSWORD = "";
```

They are blank in the source. The RoboMate access point works independently of these optional settings.

**School network note:** the school's Wi-Fi uses WPA2-Enterprise authentication. The simple SSID/password settings above are not, by themselves, a complete WPA2-Enterprise configuration. Do not assume the v3.1 sketch can join that network as-is. The school network connection requires a separately implemented and tested Enterprise EAP configuration. Do not put personal or school network credentials in a public copy of this README.

Internet access is only needed for network time synchronization in this firmware. NTP synchronization also depends on the network allowing access to the configured time servers.

## 9. Using RoboMate

### Tasks

1. Open the **Tasks** page.
2. Select **Add task**.
3. Enter the task name.
4. Choose a category and priority.
5. Optionally add a due date.
6. Save the task.
7. Mark it complete when finished, or edit/remove it when needed.

### Schedule

1. Open the **Schedule** page.
2. Select **Add event**.
3. Enter the event title, time, and duration.
4. Save the event.
5. Remove an event when it is no longer needed.

### Focus timer

1. Open the **Focus** page.
2. Choose **Focus** or **Break** mode.
3. Set the desired focus and break durations.
4. Save the preferences.
5. Press **Start session**.
6. Use **Pause** or **Reset** when needed.

In focus mode, the timer only counts down while the desk is detected as occupied. In break mode, desk presence does not pause the countdown.

### Physical controls

The KY-040 encoder is used to navigate the on-device interface. In the current firmware, a single click selects and a double click returns to the previous screen.

## 10. Desk detection

RoboMate uses an HC-SR04 ultrasonic sensor to measure distance. It does **not** identify a person. The firmware uses distance thresholds and consecutive valid readings to estimate whether the desk is occupied.

Current firmware settings:

| Setting | Value |
|---|---:|
| Occupied threshold | Below 120 cm |
| Empty threshold | Above 150 cm |
| Occupied confirmations | 3 consecutive valid readings |
| Empty confirmations | 4 consecutive valid readings |
| Sensor interval | 250 ms |

The gap between 120 cm and 150 cm is a hysteresis zone. Readings in this zone do not immediately change the current desk status. Invalid readings also do not change the status.

These values are starting points, not universal measurements. The sensor should be tested in its final position because desk layout, chair position, nearby objects, and reflections can affect the readings.

## 11. Data storage

The firmware uses ESP32 **Preferences**, which stores selected data in non-volatile memory.

The current source saves:

- Tasks, including their category, priority, due date, and completion state.
- Schedule entries, including their time, title, and duration.
- Focus duration.
- Break duration.
- Completed focus-session count.

Saved data can remain available after the ESP32 restarts. The live countdown state itself should not be assumed to resume from the exact same second after a power loss.

## 12. System architecture

```text
                 ┌────────────────────────┐
                 │       RoboMate         │
                 │     ESP32-WROOM-32E    │
                 └───────────┬────────────┘
                             │
       ┌─────────────────────┼──────────────────────┐
       │                     │                      │
       ▼                     ▼                      ▼
┌─────────────┐       ┌─────────────┐        ┌──────────────┐
│ HC-SR04     │       │ TFT display │        │ Encoder      │
│ Distance    │       │ ST7735R     │        │ KY-040       │
└─────────────┘       └─────────────┘        └──────────────┘
       │                     │                      │
       └─────────────────────┼──────────────────────┘
                             │
                             ▼
                    ┌────────────────┐
                    │ ESP32 firmware │
                    │ Timer + logic  │
                    │ Preferences    │
                    │ Web server     │
                    └───────┬────────┘
                            │ Wi-Fi access point
                            ▼
                    ┌────────────────┐
                    │ Laptop browser │
                    │ RoboMate UI    │
                    └────────────────┘
```

The ESP32 is responsible for hardware control, timer logic, persistent storage, and the HTTP server. The browser dashboard requests current device data from the ESP32 and sends task, schedule, and timer actions back to it.

## 13. Troubleshooting

| Problem | Things to check |
|---|---|
| ESP32 does not upload | Check the USB data cable, selected board, COM port, and USB connection. |
| TFT stays blank | Check VCC/GND, SPI wiring, CS/DC/RES pins, and the display initialization settings. |
| Display is rotated incorrectly | Check `tft.setRotation(1)` and the screen orientation. |
| Dashboard does not open | Confirm that the device is powered on, connect to the RoboMate Wi-Fi network, and open `http://192.168.4.1`. |
| Dashboard says device unavailable | Check that the laptop is still connected to RoboMate and refresh the page. |
| Sensor shows no echo or invalid distance | Check TRIG/ECHO wiring, common GND, sensor direction, and the ECHO voltage divider. |
| Desk status changes unpredictably | Check sensor placement and test the 120 cm / 150 cm thresholds in the actual setup. |
| Timer pauses unexpectedly | Check whether the sensor currently reports the desk as empty; focus mode is presence-dependent. |
| Settings or tasks do not remain after reboot | Check that Preferences initialization and save operations are working. |
| Clock does not synchronize | Check whether optional Wi-Fi is configured and whether the network permits NTP traffic. |

## 14. Current implementation notes

These notes prevent the documentation from promising functionality that is not present in the v3.1 source:

- The available v3.1 sketch uses the KY-040 encoder for local navigation.
- The project design includes two pushbuttons, but the available v3.1 source does not define GPIO assignments or button-handling code for separate pushbuttons. Add and test those before treating them as working firmware features.
- The school WPA2-Enterprise connection is not configured in the available v3.1 source. The local RoboMate access point is separate and remains the intended way to open the dashboard.
- The HC-SR04 provides distance measurements only; it cannot recognize a person.
- The exact physical dimensions of the enclosure should be measured from the finished prototype before they are described as final dimensions.
- This README documents the source configuration. It does not claim that the firmware has been compiled or that every function has been tested on the physical device.

## 15. Project information

| Item | Details |
|---|---|
| Project | RoboMate |
| Description | Smart desktop study assistant |
| Firmware documented | Final Liquid Glass v3.1 |
| Microcontroller | ESP32-WROOM-32E / ESP32 DevKit |
| Display | RB-TFT 1.8-inch, ST7735R |
| Firmware language | C++ (Arduino framework) |
| Web interface | Embedded Liquid Glass dashboard |
| Local dashboard | `http://192.168.4.1` |

### Final test checklist

Use this checklist when testing the finished prototype:

- [ ] Firmware compiles in the Arduino IDE.
- [ ] Firmware uploads successfully to the ESP32.
- [ ] TFT display initializes and shows the device interface.
- [ ] Encoder rotation and click actions work.
- [ ] HC-SR04 readings are valid in the final sensor position.
- [ ] ECHO voltage divider is installed and checked.
- [ ] Focus timer starts, pauses, resumes, and resets as expected.
- [ ] Break timer runs independently of desk presence.
- [ ] RGB LED and buzzer provide the intended feedback.
- [ ] RoboMate Wi-Fi access point is available.
- [ ] Dashboard opens at `http://192.168.4.1`.
- [ ] Tasks and schedule entries can be added and managed.
- [ ] Saved tasks, schedule entries, and preferences remain after restart.
- [ ] Final enclosure and wiring have been checked.

---

**RoboMate — A calmer way to get things done.**
