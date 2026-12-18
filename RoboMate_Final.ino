
/*
=========================================================
                  ROBOMATE v3.2
             ESP32-WROOM-32E DESK ASSISTANT
=========================================================

FEATURES:
- Dark navy / cyan GUI
- Scrollable Tasks and Schedule
- KY-040 rotary encoder navigation
- Single click = Select
- Double click = Back
- KY-040 encoder only (no separate UP/DOWN buttons)
- Smart study timer with desk detection
- Automatic timer pause and resume
- RGB status LED
- Buzzer notifications
- Reduced screen flickering
- Hello / welcome startup animation
- Task completion checkmark animation
- Built-in Wi-Fi laptop dashboard

DISPLAY:
RB-TFT 1.8 inch
Assumed controller: ST7735
Resolution: 160 x 128 landscape

=========================================================
*/

// =======================================================
// 1. LIBRARIES
// =======================================================

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <string.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

// Forward declaration for the task-completion animation.
void taskCompleteAnimation();

// =======================================================
// 2. PIN CONFIGURATION
// =======================================================

// TFT DISPLAY
#define TFT_SCK   18
#define TFT_MOSI  23
#define TFT_CS    19
#define TFT_DC    16
#define TFT_RES   17

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RES);

// HC-SR04
#define TRIG_PIN 13
#define ECHO_PIN 14

// KY-009 RGB LED
#define LED_R 25
#define LED_G 26
#define LED_B 32

// Change to true for a common-anode RGB LED
const bool COMMON_ANODE = false;

// BUZZER
#define BUZZER_PIN 4

// KY-040
#define ENC_CLK 33
#define ENC_DT  27
#define ENC_SW  22

// Navigation uses the KY-040 encoder only.


// Local Wi-Fi dashboard (connect laptop to this network)
const char* AP_SSID = "RoboMate";
const char* AP_PASSWORD = "studyrobot26";
WebServer server(80);
Preferences preferences;

// Optional school WPA2-Enterprise Wi-Fi for internet time synchronization.
// Keep these blank until you are ready to enter the school's credentials.
const char* WIFI_SSID = "";       // School network name (SSID)
const char* WIFI_USERNAME = "";   // School login username
const char* WIFI_PASSWORD = "";   // School login password
const char* WIFI_IDENTITY = "";   // Optional outer identity; blank usually uses WIFI_USERNAME
// This build is configured for the common WPA2-Enterprise PEAP method.
bool clockSynced = false;

// =======================================================
// 3. COLOUR PALETTE
// =======================================================

#define C_BG       0x0841
#define C_PANEL    0x10A3
#define C_PANEL2   0x1945
#define C_CYAN     0x07FF
#define C_BLUE     0x249F
#define C_WHITE    0xFFFF
#define C_GREY     0x9CF3
#define C_GREEN    0x07E0
#define C_DARK_GREEN 0x0320
#define C_RED      0xF800
#define C_YELLOW   0xFFE0
#define C_BLACK    0x0000

// =======================================================
// 4. GLOBAL SETTINGS
// =======================================================

const int SCREEN_W = 160;
const int SCREEN_H = 128;

int focusDurationMinutes = 25;
int breakDurationMinutes = 5;
int settingsSelection = 0; // 0 = focus, 1 = break, 2 = save
int focusDurationSeconds() { return focusDurationMinutes * 60; }

extern int focusRemaining; // Defined in the study-timer section below.

void loadSavedSettings() {
  preferences.begin("robomate", true);
  focusDurationMinutes = preferences.getUChar("focus", 25);
  breakDurationMinutes = preferences.getUChar("break", 5);
  preferences.end();
  focusDurationMinutes = constrain(focusDurationMinutes, 5, 120);
  breakDurationMinutes = constrain(breakDurationMinutes, 1, 30);
  focusRemaining = focusDurationSeconds();
}

void saveSettings() {
  preferences.begin("robomate", false);
  preferences.putUChar("focus", (uint8_t)focusDurationMinutes);
  preferences.putUChar("break", (uint8_t)breakDurationMinutes);
  preferences.end();
}

// Desk detection thresholds
const float OCCUPIED_DISTANCE = 120.0;
const float EMPTY_DISTANCE = 150.0;

const unsigned long SENSOR_INTERVAL = 250;

// Require consecutive readings to change desk status
const int OCCUPIED_CONFIRMATIONS = 3;
const int EMPTY_CONFIRMATIONS = 4;

float distanceCM = -1;

bool deskOccupied = false;

int occupiedReadings = 0;
int emptyReadings = 0;

unsigned long lastSensorRead = 0;

// =======================================================
// 5. STUDY TIMER
// =======================================================

// timerRequested = user has started a study session.
// Actual countdown only runs while deskOccupied is true.

bool timerRequested = false;

int focusRemaining = 25 * 60;

unsigned long lastTimerTick = 0;

bool timerFinished = false;
bool breakMode = false;
int breakRemaining = 5 * 60;
uint32_t sessionsCompleted = 0;
int timerRemainingSeconds() { return breakMode ? breakRemaining : focusRemaining; }
void setTimerRemainingSeconds(int value) { if (breakMode) breakRemaining = value; else focusRemaining = value; }

// =======================================================
// 6. PAGE SYSTEM
// =======================================================

enum Page {
  HOME,
  MENU,
  TASKS,
  SCHEDULE,
  STUDY,
  SETTINGS,
  DESK
};

Page currentPage = HOME;

bool pageDirty = true;

int selectedHome = 0;
int selectedMenu = 0;
bool settingsEditing = false;

// =======================================================
// 7. DEMO TASK DATA
// =======================================================

struct Task {
  char name[72];
  bool completed;
  char category[16];
  char priority[12];
  char dueDate[12];
};
const int TASK_CAPACITY = 12;
int TASK_COUNT = 4;
Task tasks[TASK_CAPACITY] = {
  {"Review chemistry — acids and bases", false, "School", "High", ""},
  {"Finish biology notes", false, "School", "Medium", ""},
  {"Prepare physics practice", true, "School", "Medium", ""},
  {"Update RoboMate project log", true, "Project", "Low", ""}
};
int selectedTask = 0;

// =======================================================
// 8. DEMO SCHEDULE DATA
// =======================================================

struct ScheduleItem {
  char time[8];
  char title[72];
  int duration;
};
const int SCHEDULE_CAPACITY = 12;
int SCHEDULE_COUNT = 3;
ScheduleItem scheduleItems[SCHEDULE_CAPACITY] = {
  {"15:30", "Chemistry revision", 60},
  {"16:30", "Take a break", 20},
  {"17:00", "Biology notes", 45}
};
int selectedSchedule = 0;

// Four entries visible at once
const int VISIBLE_ITEMS = 4;

// =======================================================
// 10. KY-040 ROTARY ENCODER
// =======================================================

int encoderPosition = 0;
int encoderSteps = 0;

uint8_t lastEncoderState = 0;

const int8_t encoderTable[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

void updateEncoder() {

  uint8_t clk = digitalRead(ENC_CLK);
  uint8_t dt = digitalRead(ENC_DT);

  uint8_t state = (clk << 1) | dt;

  uint8_t index =
    (lastEncoderState << 2) | state;

  int movement = encoderTable[index];

  encoderSteps += movement;

  // One complete quadrature cycle
  if (encoderSteps >= 4) {

    encoderPosition++;
    encoderSteps = 0;
  }

  if (encoderSteps <= -4) {

    encoderPosition--;
    encoderSteps = 0;
  }

  lastEncoderState = state;
}

// =======================================================
// 11. ENCODER SINGLE / DOUBLE CLICK
// =======================================================

const unsigned long DOUBLE_CLICK_TIME = 300;

bool firstClickPending = false;

unsigned long firstClickTime = 0;

bool singleClickEvent = false;
bool doubleClickEvent = false;

void updateEncoderButton() {

  static bool wasPressed = false;

  bool reading = digitalRead(ENC_SW);

  // Simple stable-state tracking
  static bool stableReading = HIGH;
  static unsigned long changeTime = 0;

  if (reading != stableReading) {
    // Candidate change: debounce below
  }

  static bool lastRaw = HIGH;

  if (reading != lastRaw) {

    lastRaw = reading;
    changeTime = millis();
  }

  if (millis() - changeTime >= 35) {

    if (reading != stableReading) {

      stableReading = reading;

      if (stableReading == LOW) {
        wasPressed = true;
      }

      if (stableReading == HIGH && wasPressed) {

        wasPressed = false;

        if (
          firstClickPending &&
          millis() - firstClickTime <= DOUBLE_CLICK_TIME
        ) {

          firstClickPending = false;
          doubleClickEvent = true;
        }

        else {

          firstClickPending = true;
          firstClickTime = millis();
        }
      }
    }
  }

  // First click becomes a single click after waiting
  if (
    firstClickPending &&
    millis() - firstClickTime > DOUBLE_CLICK_TIME
  ) {

    firstClickPending = false;
    singleClickEvent = true;
  }
}

// =======================================================
// 12. RGB LED
// =======================================================

void setRGB(int r, int g, int b) {

  if (COMMON_ANODE) {

    r = 255 - r;
    g = 255 - g;
    b = 255 - b;
  }

  analogWrite(LED_R, r);
  analogWrite(LED_G, g);
  analogWrite(LED_B, b);
}

void updateRGB() {

  if (timerFinished) {

    setRGB(0, 255, 0);
  }

  else if (timerRequested && !deskOccupied) {

    // Waiting for user to return
    setRGB(255, 120, 0);
  }

  else if (timerRequested && deskOccupied) {

    // Active focus session
    setRGB(0, 0, 255);
  }

  else if (deskOccupied) {

    setRGB(0, 255, 0);
  }

  else {

    setRGB(255, 0, 0);
  }
}

// =======================================================
// 13. BUZZER
// =======================================================

void beep(int frequency, int duration) {

  tone(BUZZER_PIN, frequency, duration);
}

// =======================================================
// 14. ULTRASONIC SENSOR
// =======================================================

void updateDistance() {

  if (millis() - lastSensorRead < SENSOR_INTERVAL) {
    return;
  }
  lastSensorRead = millis();

  // HC-SR04 requires a clean LOW-HIGH-LOW trigger pulse.
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(3);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Maximum useful HC-SR04 range is about 400 cm.
  // 30000 us gives enough time for a full-range echo.
  const unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000UL);

  bool validReading = (duration >= 116UL && duration <= 23200UL);

  if (validReading) {
    // HC-SR04 distance in centimetres: echo time / 58.
    distanceCM = duration / 58.0f;
  } else {
    distanceCM = -1.0f;
  }

  // Print raw pulse and calculated distance for diagnosis in Serial Monitor.
  Serial.print("HC-SR04 | echo: ");
  Serial.print(duration);
  Serial.print(" us | distance: ");
  if (validReading) {
    Serial.print(distanceCM, 1);
    Serial.println(" cm");
  } else {
    Serial.println("NO ECHO / OUT OF RANGE");
  }

  // Confirm person present only from valid measurements.
  if (validReading &&
      distanceCM > 2.0f &&
      distanceCM < OCCUPIED_DISTANCE) {

    occupiedReadings++;
    emptyReadings = 0;

    if (occupiedReadings >= OCCUPIED_CONFIRMATIONS) {
      deskOccupied = true;
    }
  }
  // Confirm desk empty from a valid measurement beyond the empty threshold.
  else if (validReading && distanceCM > EMPTY_DISTANCE) {

    emptyReadings++;
    occupiedReadings = 0;

    if (emptyReadings >= EMPTY_CONFIRMATIONS) {
      deskOccupied = false;
    }
  }

  // Invalid readings and the hysteresis zone do not change desk status.
}

// =======================================================
// 15. SMART STUDY TIMER
// =======================================================

void updateTimer() {
  unsigned long now = millis();
  // Focus time pauses when the desk is empty. Break time runs independently.
  bool canCount = timerRequested && (breakMode || deskOccupied) && !timerFinished;
  if (!canCount) {
    lastTimerTick = now;
    return;
  }
  if (now - lastTimerTick >= 1000) {
    unsigned long elapsed = (now - lastTimerTick) / 1000;
    lastTimerTick += elapsed * 1000;
    int remaining = timerRemainingSeconds();
    if (elapsed >= (unsigned long)remaining) {
      setTimerRemainingSeconds(0);
      timerFinished = true;
      timerRequested = false;
      if (!breakMode) {
        sessionsCompleted++;
        preferences.begin("rmdata", false);
        preferences.putUInt("sessions", sessionsCompleted);
        preferences.end();
      }
      beep(2000, 400);
      pageDirty = true;
    } else {
      setTimerRemainingSeconds(remaining - (int)elapsed);
    }
  }
}

void startOrPauseTimer() {
  if (timerFinished || timerRemainingSeconds() <= 0) {
    setTimerRemainingSeconds(breakMode ? breakDurationMinutes * 60 : focusDurationSeconds());
    timerFinished = false;
    timerRequested = true;
    lastTimerTick = millis();
    beep(1500, 100);
  } else if (timerRequested) {
    timerRequested = false;
    beep(900, 80);
  } else {
    timerRequested = true;
    lastTimerTick = millis();
    beep(1500, 100);
  }
  pageDirty = true;
}

// =======================================================
// 16. DISPLAY HELPERS
// =======================================================

void drawBackground() {

  tft.fillScreen(C_BG);
}

void drawHeader(const char* title) {

  tft.fillRect(0, 0, SCREEN_W, 23, C_PANEL);

  tft.setTextSize(1);
  tft.setTextColor(C_CYAN);

  tft.setCursor(7, 8);
  tft.print("ROBOMATE");

  tft.setTextColor(C_WHITE);

  tft.setCursor(105, 8);
  tft.print(title);

  tft.drawFastHLine(
    0, 23, SCREEN_W, C_CYAN
  );
}

void drawFooter(const char* text) {

  tft.fillRect(0, 113, SCREEN_W, 15, C_BG);

  tft.drawFastHLine(
    0, 113, SCREEN_W, C_PANEL2
  );

  tft.setTextSize(1);
  tft.setTextColor(C_GREY);

  tft.setCursor(5, 116);
  tft.print(text);
}

// =======================================================
// 17. HOME MENU TILE
// =======================================================

void drawTile(
  int x,
  int y,
  const char* label,
  int index
) {

  uint16_t color =
    selectedHome == index ? C_BLUE : C_PANEL;

  tft.fillRoundRect(
    x, y, 72, 32, 5, color
  );

  if (selectedHome == index) {

    tft.drawRoundRect(
      x, y, 72, 32, 5, C_CYAN
    );
  }

  tft.setTextSize(1);
  tft.setTextColor(C_WHITE);

  int textWidth = strlen(label) * 6;

  tft.setCursor(
    x + (72 - textWidth) / 2,
    y + 13
  );

  tft.print(label);
}

// =======================================================
// 18. HOME SCREEN
// =======================================================


void drawHomeClock() {
  // Large, uncluttered clock area. The desk status lives in its own pill.
  tft.fillRect(7, 25, 146, 43, C_BG);
  struct tm timeInfo;
  tft.setTextColor(C_WHITE);
  tft.setTextSize(3);
  tft.setCursor(8, 29);
  if (getLocalTime(&timeInfo, 0)) {
    char timeText[6];
    strftime(timeText, sizeof(timeText), "%H:%M", &timeInfo);
    tft.print(timeText);
    tft.setTextSize(1);
    tft.setTextColor(C_GREY);
    char dateText[18];
    strftime(dateText, sizeof(dateText), "%A, %d %b", &timeInfo);
    tft.setCursor(9, 59);
    tft.print(dateText);
  } else {
    tft.setTextSize(3);
    tft.print("--:--");
    tft.setTextSize(1);
    tft.setTextColor(C_CYAN);
    tft.setCursor(9, 59);
    tft.print("CONNECT WI-FI FOR TIME");
  }
}

void drawHome() {
  drawBackground();

  // Header
  tft.fillRect(0, 0, SCREEN_W, 23, C_BG);
  tft.setTextSize(1);
  tft.setTextColor(C_CYAN);
  tft.setCursor(7, 7);
  tft.print("ROBOMATE");
  tft.setTextColor(C_GREY);
  tft.setCursor(105, 7);
  tft.print(WiFi.status() == WL_CONNECTED ? "ONLINE" : "LOCAL");
  tft.fillCircle(151, 10, 3, WiFi.status() == WL_CONNECTED ? C_GREEN : C_BLUE);
  tft.drawFastHLine(7, 22, 146, C_BLUE);

  drawHomeClock();
  drawHomeStatus();

  // Next-task card: keep the dashboard focused on the next action.
  tft.setTextSize(1);
  tft.setTextColor(C_GREY);
  tft.setCursor(8, 76);
  tft.print("UP NEXT");
  tft.fillRoundRect(7, 86, 146, 24, 6, C_PANEL);
  tft.drawRoundRect(7, 86, 146, 24, 6, C_PANEL2);
  tft.fillRoundRect(7, 86, 3, 24, 1, C_CYAN);

  tft.setTextColor(C_WHITE);
  tft.setCursor(15, 95);
  String nextTask = String(tasks[0].name);
  if (nextTask.length() > 22) nextTask = nextTask.substring(0, 21) + ".";
  if (nextTask.length() == 0) nextTask = "No tasks added yet";
  tft.print(nextTask);

  drawFooter("PRESS: OPEN MENU");
}

void drawHomeStatus() {
  // Compact live status pill at the upper-right of the clock area.
  tft.fillRoundRect(105, 29, 48, 17, 5, deskOccupied ? C_DARK_GREEN : C_PANEL2);
  tft.drawRoundRect(105, 29, 48, 17, 5, deskOccupied ? C_GREEN : C_YELLOW);
  tft.fillCircle(112, 37, 2, deskOccupied ? C_GREEN : C_YELLOW);
  tft.setTextSize(1);
  tft.setTextColor(deskOccupied ? C_GREEN : C_YELLOW);
  tft.setCursor(118, 34);
  tft.print(deskOccupied ? "ACTIVE" : "EMPTY");
}

// =======================================================
// 19. TASK LIST
// =======================================================

void drawTasks() {

  drawBackground();
  drawHeader("TASKS");

  tft.setTextSize(1);
  tft.setTextColor(C_CYAN);

  tft.setCursor(7, 29);
  tft.print("YOUR TASKS");

  int start = selectedTask;

  if (start > TASK_COUNT - VISIBLE_ITEMS) {
    start = TASK_COUNT - VISIBLE_ITEMS;
  }

  if (start < 0) {
    start = 0;
  }

  for (int i = 0; i < VISIBLE_ITEMS; i++) {

    int index = start + i;

    if (index >= TASK_COUNT) {
      break;
    }

    int y = 43 + i * 17;

    bool selected = index == selectedTask;

    if (selected) {

      tft.fillRoundRect(
        4, y - 2, 152, 15, 3, C_BLUE
      );

      tft.drawRoundRect(
        4, y - 2, 152, 15, 3, C_CYAN
      );
    }

    tft.setTextColor(
      tasks[index].completed ? C_GREEN :
      selected ? C_WHITE : C_GREY
    );

    tft.setCursor(8, y);

    tft.print(
      tasks[index].completed ? "[x] " : "[ ] "
    );

    tft.print(tasks[index].name);
  }

  drawFooter("PRESS: COMPLETE  DOUBLE: BACK");
}

// =======================================================
// 20. SCHEDULE LIST
// =======================================================

void drawSchedule() {

  drawBackground();
  drawHeader("SCHEDULE");

  tft.setTextSize(1);
  tft.setTextColor(C_CYAN);

  tft.setCursor(7, 29);
  tft.print("TODAY'S SCHEDULE");

  int start = selectedSchedule;

  if (start > SCHEDULE_COUNT - VISIBLE_ITEMS) {
    start = SCHEDULE_COUNT - VISIBLE_ITEMS;
  }

  if (start < 0) {
    start = 0;
  }

  for (int i = 0; i < VISIBLE_ITEMS; i++) {

    int index = start + i;

    if (index >= SCHEDULE_COUNT) {
      break;
    }

    int y = 44 + i * 17;

    if (index == selectedSchedule) {

      tft.fillRoundRect(
        4, y - 2, 152, 15, 3, C_BLUE
      );

      tft.drawRoundRect(
        4, y - 2, 152, 15, 3, C_CYAN
      );
    }

    tft.setTextColor(C_CYAN);
    tft.setCursor(8, y);

    tft.print(scheduleItems[index].time);

    tft.setTextColor(
      index == selectedSchedule ? C_WHITE : C_GREY
    );

    tft.setCursor(48, y);
    tft.print(scheduleItems[index].title);
  }

  drawFooter("ROTATE: SCROLL  DOUBLE: BACK");
}

// =======================================================
// 21. STUDY SCREEN
// =======================================================

void drawStudy() {

  drawBackground();
  drawHeader(breakMode ? "BREAK" : "STUDY");

  drawTimerValue();
  drawTimerStatus();

  drawFooter("PRESS: START / PAUSE");
}

void drawTimerValue() {

  tft.fillRect(20, 39, 120, 42, C_BG);

  int remaining = timerRemainingSeconds();
  int minutes = remaining / 60;
  int seconds = remaining % 60;

  char timeText[8];

  sprintf(
    timeText,
    "%02d:%02d",
    minutes,
    seconds
  );

  tft.setTextSize(3);
  tft.setTextColor(C_CYAN);

  tft.setCursor(36, 45);
  tft.print(timeText);
}

void drawTimerStatus() {

  tft.fillRect(5, 83, 150, 25, C_BG);

  tft.setTextSize(1);

  tft.setCursor(20, 88);

  if (timerFinished) {

    tft.setTextColor(C_GREEN);
    tft.print(breakMode ? "BREAK COMPLETE" : "SESSION COMPLETE");
  }

  else if (!timerRequested) {

    tft.setTextColor(C_WHITE);
    tft.print(breakMode ? "READY FOR BREAK" : "READY TO FOCUS");
  }

  else if (!breakMode && !deskOccupied) {

    tft.setTextColor(C_YELLOW);
    tft.print("PAUSED - DESK EMPTY");
  }

  else {

    tft.setTextColor(C_GREEN);
    tft.print(breakMode ? "BREAK IN PROGRESS" : "FOCUS SESSION ACTIVE");
  }
}

// =======================================================
// 22. SETTINGS SCREEN
// =======================================================

void drawSettings() {
  drawBackground();
  drawHeader("SETTINGS");

  tft.setTextSize(1);
  tft.setTextColor(C_GREY);
  tft.setCursor(8, 31);
  tft.print("STUDY PREFERENCES");

  const char* labels[] = {"Focus length", "Break length", "Save settings"};
  for (int i = 0; i < 3; i++) {
    int y = 46 + i * 22;
    if (i == settingsSelection) {
      tft.fillRoundRect(6, y - 3, 148, 19, 4, C_BLUE);
      tft.drawRoundRect(6, y - 3, 148, 19, 4, settingsEditing ? C_GREEN : C_CYAN);
    }
    tft.setTextColor(i == settingsSelection ? C_WHITE : C_GREY);
    tft.setCursor(12, y + 2);
    tft.print(labels[i]);

    tft.setTextColor(C_CYAN);
    tft.setCursor(119, y + 2);
    if (i == 0) {
      tft.print(focusDurationMinutes);
      tft.print("m");
    } else if (i == 1) {
      tft.print(breakDurationMinutes);
      tft.print("m");
    } else {
      tft.print("OK");
    }
  }

  drawFooter(settingsEditing ? "TURN: ADJUST  PRESS: DONE" : "DOUBLE CLICK: BACK");
}

// =======================================================
// 23. DESK MONITOR SCREEN
// =======================================================

void drawDesk() {

  drawBackground();
  drawHeader("DESK");

  drawDeskStatus();
  drawDistanceValue();

  drawFooter("ULTRASONIC SENSOR");
}

void drawDeskStatus() {

  tft.fillRect(5, 34, 150, 22, C_BG);

  tft.setTextSize(1);
  tft.setTextColor(C_WHITE);

  tft.setCursor(8, 42);
  tft.print("OCCUPANCY:");

  tft.setTextColor(
    deskOccupied ? C_GREEN : C_RED
  );

  tft.setCursor(88, 42);

  tft.print(
    deskOccupied ? "ACTIVE" : "EMPTY"
  );
}

void drawDistanceValue() {

  tft.fillRect(5, 60, 150, 25, C_BG);

  tft.setTextSize(1);
  tft.setTextColor(C_WHITE);

  tft.setCursor(8, 68);
  tft.print("DISTANCE:");

  tft.setTextColor(C_CYAN);
  tft.setCursor(75, 68);

  if (distanceCM < 0) {

    tft.print("NO READING");
  }

  else {

    tft.print(distanceCM, 1);
    tft.print(" cm");
  }
}

// =======================================================
// MENU SCREEN
// =======================================================

void drawMenu() {
  drawBackground();
  drawHeader("MENU");

  const char* labels[] = {"TASKS", "SCHEDULE", "STUDY", "SETTINGS", "DESK"};
  for (int i = 0; i < 5; i++) {
    int y = 31 + i * 17;
    if (i == selectedMenu) {
      tft.fillRoundRect(7, y - 2, 146, 15, 3, C_BLUE);
      tft.drawRoundRect(7, y - 2, 146, 15, 3, C_CYAN);
    }
    tft.setTextSize(1);
    tft.setTextColor(i == selectedMenu ? C_WHITE : C_GREY);
    tft.setCursor(15, y + 1);
    tft.print(labels[i]);
    if (i == selectedMenu) {
      tft.setTextColor(C_CYAN);
      tft.setCursor(137, y + 1);
      tft.print(">");
    }
  }
  drawFooter("TURN: SELECT  PRESS: OPEN");
}

// =======================================================
// 24. PAGE DRAWING
// =======================================================

void renderPage() {

  if (!pageDirty) {
    return;
  }

  pageDirty = false;

  switch (currentPage) {

    case HOME:
      drawHome();
      break;

    case MENU:
      drawMenu();
      break;

    case TASKS:
      drawTasks();
      break;

    case SCHEDULE:
      drawSchedule();
      break;

    case STUDY:
      drawStudy();
      break;

    case SETTINGS:
      drawSettings();
      break;

    case DESK:
      drawDesk();
      break;
  }
}

// =======================================================
// 25. DYNAMIC DISPLAY UPDATES
// =======================================================

void updateDynamicDisplay() {

  static unsigned long lastHomeClockUpdate = 0;
  if (currentPage == HOME && millis() - lastHomeClockUpdate >= 60000) {
    lastHomeClockUpdate = millis();
    drawHomeClock();
  }

  static bool previousDeskState = false;
  static int previousSeconds = -1;

  static unsigned long lastDeskDisplay = 0;

  // Update home occupancy indicator only when it changes
  if (
    currentPage == HOME &&
    deskOccupied != previousDeskState
  ) {

    drawHomeStatus();
  }

  // Update study timer once per second
  if (currentPage == STUDY) {

    if (timerRemainingSeconds() != previousSeconds) {

      drawTimerValue();
      drawTimerStatus();

      previousSeconds = timerRemainingSeconds();
    }

    // Status may change even if the remaining time does not.
    static bool previousTimerRunning = false;
    static bool previousFinished = false;
    static bool previousOccupied = false;

    if (
      previousTimerRunning != timerRequested ||
      previousFinished != timerFinished ||
      previousOccupied != deskOccupied
    ) {

      drawTimerStatus();

      previousTimerRunning = timerRequested;
      previousFinished = timerFinished;
      previousOccupied = deskOccupied;
    }
  }

  // Update desk readings without redrawing the entire page
  if (
    currentPage == DESK &&
    millis() - lastDeskDisplay >= 300
  ) {

    lastDeskDisplay = millis();

    drawDeskStatus();
    drawDistanceValue();
  }

  previousDeskState = deskOccupied;
}

// =======================================================
// 26. MENU NAVIGATION
// =======================================================

void moveSelection(int direction) {

  if (currentPage == HOME) {
    currentPage = MENU;
    selectedMenu = direction > 0 ? 0 : 4;
  }

  else if (currentPage == MENU) {
    selectedMenu += direction;
    if (selectedMenu < 0) selectedMenu = 4;
    if (selectedMenu > 4) selectedMenu = 0;
  }

  else if (currentPage == TASKS) {

    selectedTask += direction;

    if (selectedTask < 0) {
      selectedTask = TASK_COUNT - 1;
    }

    if (selectedTask >= TASK_COUNT) {
      selectedTask = 0;
    }
  }

  else if (currentPage == SCHEDULE) {

    selectedSchedule += direction;

    if (selectedSchedule < 0) {
      selectedSchedule = SCHEDULE_COUNT - 1;
    }

    if (selectedSchedule >= SCHEDULE_COUNT) {
      selectedSchedule = 0;
    }
  }
  else if (currentPage == SETTINGS) {
    if (!settingsEditing) {
      settingsSelection += direction;
      if (settingsSelection < 0) settingsSelection = 2;
      if (settingsSelection > 2) settingsSelection = 0;
    } else if (settingsSelection == 0) {
      focusDurationMinutes = constrain(focusDurationMinutes + direction * 5, 5, 120);
      focusRemaining = focusDurationSeconds();
      timerRequested = false;
      timerFinished = false;
    } else if (settingsSelection == 1) {
      breakDurationMinutes = constrain(breakDurationMinutes + direction, 1, 30);
    }
  }

  pageDirty = true;

  beep(1100, 25);
}

// =======================================================
// 27. SELECT ACTION
// =======================================================

void selectCurrent() {

  if (currentPage == HOME) {
    currentPage = MENU;
  }

  else if (currentPage == MENU) {
    switch (selectedMenu) {
      case 0: currentPage = TASKS; break;
      case 1: currentPage = SCHEDULE; break;
      case 2: currentPage = STUDY; break;
      case 3: currentPage = SETTINGS; break;
      case 4: currentPage = DESK; break;
    }
  }

  else if (currentPage == TASKS) {

    tasks[selectedTask].completed =
      !tasks[selectedTask].completed;
    if (tasks[selectedTask].completed) taskCompleteAnimation();
  }

  else if (currentPage == STUDY) {

    startOrPauseTimer();
  }

  else if (currentPage == SCHEDULE) {

    // Schedule selection is read-only for now.
    beep(1400, 50);
  }

  else if (currentPage == SETTINGS) {
    if (settingsSelection == 2 && !settingsEditing) {
      saveSettings();
      beep(1800, 100);
    } else {
      settingsEditing = !settingsEditing;
      if (!settingsEditing) saveSettings();
      beep(settingsEditing ? 1400 : 1700, 60);
    }
  }

  else if (currentPage == DESK) {

    // No action needed.
    beep(1400, 50);
  }

  pageDirty = true;

  beep(1600, 35);
}

// =======================================================
// 28. BACK ACTION
// =======================================================

void goBack() {

  if (currentPage != HOME) {

    if (currentPage == SETTINGS) {
      settingsEditing = false;
      saveSettings();
    }
    currentPage = HOME;

    pageDirty = true;

    beep(900, 50);
  }
}

// =======================================================
// 29. INPUT PROCESSING
// =======================================================

void updateInputs() {

  static int previousEncoder = 0;

  updateEncoder();
  updateEncoderButton();

  // Encoder rotation
  if (encoderPosition != previousEncoder) {

    int direction =
      encoderPosition > previousEncoder ? 1 : -1;

    previousEncoder = encoderPosition;

    moveSelection(direction);
  }

  // Single click
  if (singleClickEvent) {

    singleClickEvent = false;

    selectCurrent();
  }

  // Double click
  if (doubleClickEvent) {

    doubleClickEvent = false;

    goBack();
  }
}

// =======================================================
// LAPTOP WEB DASHBOARD
// Connect to Wi-Fi: RoboMate / studyrobot26
// Open http://192.168.4.1
// =======================================================

String jsonEscape(const char* input) {
  String out;
  while (*input) { char c=*input++; if(c=='\\'||c=='"') out+='\\'; if(c=='\n') out+="\\n"; else if(c!='\r') out+=c; }
  return out;
}
void copyArg(char* dest, size_t cap, const String& value) { value.substring(0, cap-1).toCharArray(dest, cap); }

void saveDeviceData() {
  preferences.begin("rmdata", false);
  preferences.putBool("initialized", true);
  preferences.putUChar("taskCount", (uint8_t)TASK_COUNT);
  preferences.putUChar("eventCount", (uint8_t)SCHEDULE_COUNT);
  preferences.putUInt("sessions", sessionsCompleted);
  for (int i=0; i<TASK_COUNT; i++) {
    String k = String("t") + i;
    preferences.putString((k+"n").c_str(), tasks[i].name);
    preferences.putString((k+"c").c_str(), tasks[i].category);
    preferences.putString((k+"p").c_str(), tasks[i].priority);
    preferences.putString((k+"d").c_str(), tasks[i].dueDate);
    preferences.putBool((k+"x").c_str(), tasks[i].completed);
  }
  for (int i=0; i<SCHEDULE_COUNT; i++) {
    String k = String("e") + i;
    preferences.putString((k+"t").c_str(), scheduleItems[i].time);
    preferences.putString((k+"n").c_str(), scheduleItems[i].title);
    preferences.putUShort((k+"d").c_str(), (uint16_t)scheduleItems[i].duration);
  }
  preferences.end();
}

void loadDeviceData() {
  preferences.begin("rmdata", true);
  bool initialized = preferences.getBool("initialized", false);
  if (initialized) {
    TASK_COUNT = min((int)preferences.getUChar("taskCount", 0), TASK_CAPACITY);
    SCHEDULE_COUNT = min((int)preferences.getUChar("eventCount", 0), SCHEDULE_CAPACITY);
    for (int i=0; i<TASK_COUNT; i++) {
      String k = String("t") + i;
      String v;
      v=preferences.getString((k+"n").c_str(), ""); copyArg(tasks[i].name,sizeof(tasks[i].name),v);
      v=preferences.getString((k+"c").c_str(), "School"); copyArg(tasks[i].category,sizeof(tasks[i].category),v);
      v=preferences.getString((k+"p").c_str(), "Medium"); copyArg(tasks[i].priority,sizeof(tasks[i].priority),v);
      v=preferences.getString((k+"d").c_str(), ""); copyArg(tasks[i].dueDate,sizeof(tasks[i].dueDate),v);
      tasks[i].completed=preferences.getBool((k+"x").c_str(), false);
    }
    for (int i=0; i<SCHEDULE_COUNT; i++) {
      String k = String("e") + i;
      String v;
      v=preferences.getString((k+"t").c_str(), "09:00"); copyArg(scheduleItems[i].time,sizeof(scheduleItems[i].time),v);
      v=preferences.getString((k+"n").c_str(), ""); copyArg(scheduleItems[i].title,sizeof(scheduleItems[i].title),v);
      scheduleItems[i].duration=preferences.getUShort((k+"d").c_str(), 30);
    }
  }
  sessionsCompleted = preferences.getUInt("sessions", 0);
  preferences.end();
  if (!initialized) saveDeviceData();
  selectedTask = constrain(selectedTask, 0, max(0,TASK_COUNT-1));
  selectedSchedule = constrain(selectedSchedule, 0, max(0,SCHEDULE_COUNT-1));
}

String makeDashboard() {
  return String(F(R"RMSITE(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>RoboMate</title><style>
:root{--bg:#091525;--ice:#8edcf0;--muted:#9aadc0;--line:#ffffff18;--glass:linear-gradient(145deg,#1f3a53bb,#0e1f31bb)}*{box-sizing:border-box}body{margin:0;background:radial-gradient(ellipse at 75% 0,#1b3c58 0,transparent 36%),var(--bg);color:#f2f6fa;font:14px Calibri, Arial, sans-serif;min-height:100vh}.app{display:grid;grid-template-columns:235px 1fr;gap:18px;padding:18px;max-width:1500px;margin:auto}.glass{background:var(--glass);border:1px solid var(--line);backdrop-filter:blur(22px);box-shadow:0 18px 50px #0003,inset 0 1px #ffffff0b}.side{height:calc(100vh - 36px);min-height:620px;position:sticky;top:18px;border-radius:22px;padding:22px 14px;display:flex;flex-direction:column}.brand{font:800 19px Calibri, Arial, sans-serif;padding:0 9px 35px}.brand span{color:var(--ice)}.sub{display:block;color:var(--muted);font:9px Calibri, Arial, sans-serif;letter-spacing:1.6px;margin-top:3px}.label,.eyebrow{font-size:10px;letter-spacing:1.7px;color:#8daec5;font-weight:700}.label{padding:0 10px 12px}nav{display:grid;gap:5px}.nav{border:1px solid transparent;background:none;color:#b9cad7;border-radius:11px;padding:12px;text-align:left;cursor:pointer;font:600 13px Calibri, Arial, sans-serif}.nav b{display:inline-block;width:28px;color:#8daec5;font-size:17px}.nav.active,.nav:hover{background:#8edcf019;border-color:#8edcf01c;color:white}.nav.active b{color:var(--ice)}.bottom{margin-top:auto}.device{border:1px solid var(--line);border-radius:12px;padding:12px;margin:12px 0;color:#b9cad7;font-size:11px}.dot{display:inline-block;width:7px;height:7px;border-radius:50%;background:#72d9b1;margin-right:7px}.main{padding:4px 16px}.top{height:48px;display:flex;justify-content:space-between;align-items:center;color:var(--muted);font-size:12px;margin-bottom:32px}.top strong{color:#eef5f9}.page{display:none}.page.active{display:block;animation:up .3s}@keyframes up{from{opacity:0;transform:translateY(5px)}to{opacity:1;transform:none}}h1,h2{font-family:Calibri, Arial, sans-serif;margin:8px 0}h1{font-size:36px;letter-spacing:-1px}h2{font-size:18px}.ice{color:var(--ice)}.muted{color:var(--muted)}.head{display:flex;justify-content:space-between;align-items:center;gap:15px;margin-bottom:23px}.btn{border:1px solid #c0f1ff55;background:linear-gradient(120deg,#8edcf0,#5bbbd7);color:#092035;border-radius:10px;padding:11px 15px;font-weight:700;cursor:pointer}.soft{border:1px solid var(--line);background:#ffffff09;color:#dceaf2;border-radius:10px;padding:10px 13px;cursor:pointer}.grid{display:grid;grid-template-columns:repeat(3,1fr);gap:13px;margin-bottom:14px}.card{border-radius:17px;padding:18px}.statname{font-size:11px;color:#a8bdce}.num{font:700 29px Calibri, Arial, sans-serif;margin:12px 0}.tiny{font-size:10px;color:var(--muted)}.bar{height:5px;background:#29445b;border-radius:9px;overflow:hidden}.bar i{display:block;height:100%;background:var(--ice);width:43%}.cols{display:grid;grid-template-columns:1.5fr .85fr;gap:14px;margin-bottom:14px}.row{display:flex;align-items:center;gap:10px;padding:12px 0;border-top:1px solid #ffffff0d}.row:first-child{border:0}.row .name{flex:1;font-size:12px}.row small{display:block;color:var(--muted);font-size:10px;margin-top:4px}.tag{font-size:9px;color:var(--ice);background:#8edcf018;padding:5px 8px;border-radius:20px}.check{accent-color:#8edcf0}.ring{width:145px;height:145px;margin:15px auto;border-radius:50%;display:grid;place-items:center;background:radial-gradient(circle,#142b40 60%,transparent 62%),conic-gradient(var(--ice) 0 72%,#ffffff15 72%)}.ring strong{font:700 29px Calibri, Arial, sans-serif}.ring small{display:block;text-align:center;color:var(--muted);font-size:9px}.full{width:100%}.events{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}.event{padding:12px;border:1px solid var(--line);border-radius:12px;background:#ffffff06}.event b{font-size:11px}.event small{display:block;color:var(--muted);margin-top:5px}.toolbar{display:flex;gap:8px;margin-bottom:12px}.toolbar input,.toolbar select,input,select{background:#06132188;color:#edf5fa;border:1px solid var(--line);border-radius:9px;padding:10px;font:12px Calibri, Arial, sans-serif}.toolbar input{flex:1}.list{padding:18px;border-radius:17px}.timeline .row{align-items:flex-start}.time{color:var(--ice);font-weight:700;width:55px}.focusbox{max-width:680px;margin:auto;text-align:center;padding:30px}.big{width:225px;height:225px;margin:25px auto}.big strong{font-size:42px}.setting{display:flex;justify-content:space-between;align-items:center;border-top:1px solid var(--line);padding:15px 0;font-size:12px}.bars{height:180px;display:flex;align-items:end;justify-content:space-around;gap:15px}.bars i{display:block;width:27px;border-radius:7px 7px 2px 2px;background:linear-gradient(#a1e7f2,#397e9d)}footer{color:#607b91;font-size:9px;letter-spacing:1.5px;padding:24px 2px}dialog{background:#142b40;color:#f2f6fa;border:1px solid var(--line);border-radius:16px;padding:22px;width:min(420px,90vw)}dialog label{display:block;margin:12px 0;color:#b9cad7;font-size:11px}dialog input,dialog select{display:block;width:100%;margin-top:6px}dialog::backdrop{background:#000a;backdrop-filter:blur(5px)}.actions{display:flex;justify-content:end;gap:8px;margin-top:18px}@media(max-width:800px){.app{grid-template-columns:1fr;padding:9px}.side{height:auto;min-height:0;position:static;padding:13px}.brand{padding-bottom:12px}.label,.bottom{display:none}nav{display:flex;overflow:auto}.nav{white-space:nowrap;padding:9px}.main{padding:0 4px}.cols{grid-template-columns:1fr}.grid{grid-template-columns:1fr 1fr}.grid .card:last-child{grid-column:span 2}.head{align-items:flex-start;flex-direction:column}.events{grid-template-columns:1fr}.top{margin-bottom:20px}}
</style></head><body><div class="app"><aside class="side glass"><div class="brand">◈ RoboMate<span class="sub">STUDY COMPANION</span></div><div class="label">WORKSPACE</div><nav id="nav"><button class="nav active" data-page="overview"><b>◫</b>Overview</button><button class="nav" data-page="tasks"><b>☷</b>Tasks</button><button class="nav" data-page="schedule"><b>▦</b>Schedule</button><button class="nav" data-page="focus"><b>◷</b>Focus</button><button class="nav" data-page="insights"><b>⌁</b>Insights</button></nav><div class="bottom"><button class="nav" data-page="settings"><b>⚙</b>Settings</button><div class="device"><span class="dot"></span><b>RoboMate device</b><small class="sub">ESP32 DEVICE · LIVE SYNC</small></div></div></aside><main class="main"><header class="top"><span>Workspace　/　<strong id="crumb">Overview</strong></span><span id="date"></span></header>
<section class="page active" id="overview"><div class="head"><div><div class="eyebrow">YOUR SPACE, YOUR PACE</div><h1>Good to see you<span class="ice">.</span></h1><p class="muted">A little progress adds up. Here's your day at a glance.</p></div><button class="btn" data-go="focus">＋ Start focus session</button></div><div class="grid"><article class="card glass"><div class="statname">Tasks completed</div><div class="num" id="done">2 / 4</div><div class="bar"><i id="progress"></i></div><p class="tiny">Keep your momentum going</p></article><article class="card glass"><div class="statname">Focus time</div><div class="num" id="sessions">0 sessions</div><p class="tiny">Your focused work adds up.</p></article><article class="card glass"><div class="statname">Next up</div><div class="num" id="next">Chemistry</div><p class="tiny" id="nexttime">Today · 15:30</p></article></div><div class="cols"><article class="card glass"><div class="eyebrow">YOUR PRIORITIES</div><h2>Today's tasks</h2><div id="overviewtasks"></div></article><article class="card glass"><div class="eyebrow">MAKE SPACE TO THINK</div><h2>Focus session</h2><div class="ring"><div><strong id="minitimer">25:00</strong><small>FOCUS</small></div></div><button class="btn full" data-go="focus">Open focus timer</button></article></div><article class="card glass"><div class="eyebrow">COMING UP</div><h2>Your schedule</h2><div class="events" id="overviewevents"></div></article></section>
<section class="page" id="tasks"><div class="head"><div><div class="eyebrow">STAY ON TOP OF IT</div><h1>Your tasks<span class="ice">.</span></h1></div><button class="btn" id="addtask">＋ Add task</button></div><div class="toolbar"><input id="search" placeholder="Search tasks"><select id="filter"><option value="all">All tasks</option><option value="open">Active</option><option value="done">Completed</option></select></div><article class="list glass" id="tasklist"></article></section>
<section class="page" id="schedule"><div class="head"><div><div class="eyebrow">MAKE TIME FOR WHAT MATTERS</div><h1>Your schedule<span class="ice">.</span></h1></div><button class="btn" id="addevent">＋ Add event</button></div><article class="list glass"><h2>Today</h2><div id="eventlist" class="timeline"></div></article></section>
<section class="page" id="focus"><div class="head"><div><div class="eyebrow">PROTECT YOUR ATTENTION</div><h1>Focus mode<span class="ice">.</span></h1></div></div><div class="cols"><article class="card glass focusbox"><div><button class="soft mode active" data-mode="focus">Focus</button> <button class="soft mode" data-mode="break">Break</button></div><div class="ring big"><div><strong id="timer">25:00</strong><small id="timerlabel">MINUTES OF FOCUS</small></div></div><button class="btn" id="toggle">Start session</button> <button class="soft" id="reset">Reset</button></article><article class="card glass"><div class="eyebrow">YOUR RHYTHM</div><h2>Session settings</h2><div class="setting">Focus minutes <input id="focusmin" type="number" min="5" max="120" value="25"></div><div class="setting">Break minutes <input id="breakmin" type="number" min="1" max="30" value="5"></div><button class="soft full" id="save">Save preferences</button></article></div></section>
<section class="page" id="insights"><div class="head"><div><div class="eyebrow">SMALL STEPS, REAL PROGRESS</div><h1>Your insights<span class="ice">.</span></h1></div></div><div class="grid"><article class="card glass"><div class="statname">Tasks completed</div><div class="num" id="insdone">2</div></article><article class="card glass"><div class="statname">Focus sessions</div><div class="num" id="inssessions">0</div></article><article class="card glass"><div class="statname">Planned events</div><div class="num" id="insevents">3</div></article></div><article class="card glass"><h2>Weekly rhythm</h2><p class="tiny">Illustrative activity preview</p><div class="bars"><i style="height:42%"></i><i style="height:68%"></i><i style="height:52%"></i><i style="height:84%"></i><i style="height:60%"></i><i style="height:25%"></i><i style="height:12%"></i></div></article></section>
<section class="page" id="settings"><div class="head"><div><div class="eyebrow">MAKE IT YOURS</div><h1>Settings<span class="ice">.</span></h1></div></div><article class="card glass"><h2>Workspace preferences</h2><div class="setting">Theme <b>Liquid Glass · Midnight navy</b></div><div class="setting">Accent <b>Ice blue</b></div><div class="setting">ESP32 connection <b id="deviceconnection">Connecting…</b></div><div class="setting">Device storage <b>ESP32 RAM + saved settings</b></div><p class="tiny">Tasks, schedule, and focus settings are synchronized directly with your RoboMate device at 192.168.4.1. Tasks, schedule, and preferences are saved on the ESP32 and remain after reboot.</p></article></section><footer>ROBOMATE　·　A CALMER WAY TO GET THINGS DONE</footer></main></div>
<dialog id="taskdialog"><form method="dialog" id="taskform"><h2>Add a task</h2><label>Task name<input id="tasktitle" required maxlength="70"></label><label>Category<select id="category"><option>School</option><option>Personal</option><option>Project</option></select></label><label>Priority<select id="priority"><option>Medium</option><option>High</option><option>Low</option></select></label><label>Due date<input id="due" type="date"></label><div class="actions"><button class="soft" value="cancel">Cancel</button><button class="btn" id="save-task" value="default">Save task</button></div></form></dialog>
<dialog id="eventdialog"><form method="dialog" id="eventform"><h2>Add event</h2><label>Event<input id="eventtitle" required></label><label>Time<input id="eventtime" type="time" value="15:30" required></label><label>Duration (minutes)<input id="eventduration" type="number" value="60" min="5"></label><div class="actions"><button class="soft" value="cancel">Cancel</button><button class="btn" id="save-event" value="default">Save event</button></div></form></dialog>
<script>
const $=s=>document.querySelector(s);let tasks=[],events=[],focus=25,brk=5,sessions=0,mode='focus',left=1500,running=false,edit=null,deviceOnline=false;
$('#date').textContent=new Date().toLocaleDateString(undefined,{weekday:'short',month:'short',day:'numeric'});
async function api(path){const r=await fetch(path,{cache:'no-store'});if(!r.ok)throw Error('Device request failed');return r.json().catch(()=>({ok:true}));}
function esc(s){return String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
function row(t){return `<div class="row"><input class="check" type="checkbox" data-check="${t.id}" ${t.done?'checked':''}><div class="name">${esc(t.title)}<small>${esc(t.category)} · ${t.date||'No due date'}</small></div><span class="tag">${esc(t.priority)}</span><button class="soft" data-edit="${t.id}">Edit</button><button class="soft" data-del="${t.id}">×</button></div>`}
function render(){let done=tasks.filter(t=>t.done).length;$('#done').textContent=`${done} / ${tasks.length}`;$('#progress').style.width=(tasks.length?done/tasks.length*100:0)+'%';$('#overviewtasks').innerHTML=tasks.slice(0,4).map(row).join('');$('#tasklist').innerHTML=tasks.map(row).join('')||'<p class="muted">No tasks yet.</p>';let sorted=[...events].sort((a,b)=>a.time.localeCompare(b.time));$('#overviewevents').innerHTML=sorted.slice(0,3).map(e=>`<div class="event"><b>${esc(e.title)}</b><small>${esc(e.time)} · ${e.duration} min</small></div>`).join('');$('#eventlist').innerHTML=sorted.map(e=>`<div class="row"><div class="time">${esc(e.time)}</div><div class="name">${esc(e.title)}<small>${e.duration} minutes</small></div><button class="soft" data-eventdel="${e.id}">Remove</button></div>`).join('');$('#next').textContent=sorted[0]?.title||'Nothing planned';$('#nexttime').textContent=sorted[0]?`Today · ${sorted[0].time}`:'Add an event';$('#sessions').textContent=sessions+' sessions';$('#insdone').textContent=done;$('#inssessions').textContent=sessions;$('#insevents').textContent=events.length;
document.querySelectorAll('[data-check]').forEach(x=>x.onchange=async()=>{let t=tasks.find(t=>t.id==x.dataset.check);if(t){t.done=x.checked;await taskRequest('update',t);await refresh()}});
document.querySelectorAll('[data-del]').forEach(x=>x.onclick=async()=>{await taskRequest('delete',{id:+x.dataset.del});await refresh()});document.querySelectorAll('[data-edit]').forEach(x=>x.onclick=()=>openTask(+x.dataset.edit));document.querySelectorAll('[data-eventdel]').forEach(x=>x.onclick=async()=>{await eventRequest('delete',{id:+x.dataset.eventdel});await refresh()});}
function go(p){document.querySelectorAll('.page').forEach(x=>x.classList.toggle('active',x.id===p));document.querySelectorAll('.nav').forEach(x=>x.classList.toggle('active',x.dataset.page===p));$('#crumb').textContent=p[0].toUpperCase()+p.slice(1)}
document.querySelectorAll('[data-page]').forEach(x=>x.onclick=()=>go(x.dataset.page));document.querySelectorAll('[data-go]').forEach(x=>x.onclick=()=>go(x.dataset.go));
function openTask(id){edit=id||null;let t=tasks.find(x=>x.id===id);$('#tasktitle').value=t?.title||'';$('#category').value=t?.category||'School';$('#priority').value=t?.priority||'Medium';$('#due').value=t?.date||'';$('#taskdialog').showModal()}
async function taskRequest(op,t){let q=new URLSearchParams({op,...Object.fromEntries(Object.entries(t).map(([k,v])=>[k,String(v)]))});let r=await fetch('/api/task?'+q);if(!r.ok)throw Error('Task update failed (device may be full)');}
async function eventRequest(op,e){let q=new URLSearchParams({op,...Object.fromEntries(Object.entries(e).map(([k,v])=>[k,String(v)]))});let r=await fetch('/api/event?'+q);if(!r.ok)throw Error('Schedule update failed (device may be full)');}
$('#addtask').onclick=()=>openTask();$('#taskform').onsubmit=async e=>{if(e.submitter.id!=='save-task')return;e.preventDefault();let o={id:edit||0,title:$('#tasktitle').value.trim(),category:$('#category').value,priority:$('#priority').value,date:$('#due').value,done:edit?(tasks.find(t=>t.id===edit)?.done||false):false};await taskRequest(edit?'update':'add',o);$('#taskdialog').close();await refresh()};
$('#search').oninput=filterTasks;$('#filter').onchange=filterTasks;function filterTasks(){let q=$('#search').value.toLowerCase(),f=$('#filter').value;document.querySelectorAll('#tasklist .row').forEach(r=>{let id=r.querySelector('[data-check]').dataset.check,t=tasks.find(x=>x.id==id);r.style.display=t&&t.title.toLowerCase().includes(q)&&(f==='all'||(f==='done'?t.done:!t.done))?'flex':'none'})}
$('#addevent').onclick=()=>$('#eventdialog').showModal();$('#eventform').onsubmit=async e=>{if(e.submitter.id!=='save-event')return;e.preventDefault();await eventRequest('add',{title:$('#eventtitle').value.trim(),time:$('#eventtime').value,duration:+$('#eventduration').value});$('#eventdialog').close();await refresh()};
let timerSyncedAt=Date.now(),timerCanTick=false;
function paintTimer(){const shown=Math.max(0,left-(timerCanTick?Math.floor((Date.now()-timerSyncedAt)/1000):0));const s=`${String(Math.floor(shown/60)).padStart(2,'0')}:${String(shown%60).padStart(2,'0')}`;$('#timer').textContent=s;$('#minitimer').textContent=s;}
function tick(d){left=Number(d.seconds)||0;mode=d.mode||'focus';timerSyncedAt=Date.now();timerCanTick=!!d.running&&(mode==='break'||!!d.deskOccupied)&&!d.finished;document.querySelectorAll('.mode').forEach(y=>y.classList.toggle('active',y.dataset.mode===mode));$('#timerlabel').textContent=mode==='focus'?'MINUTES OF FOCUS':'TIME TO RESET';paintTimer();$('#toggle').textContent=d.running?'Pause':'Start session';}
setInterval(paintTimer,250);
async function study(action,selectedMode){let q='/study?action='+encodeURIComponent(action);if(selectedMode)q+='&mode='+encodeURIComponent(selectedMode);const r=await fetch(q);if(!r.ok)throw Error('Timer command failed');await refresh()}
$('#toggle').onclick=()=>study(running?'pause':'start');$('#reset').onclick=()=>study('reset');
document.querySelectorAll('[data-mode]').forEach(x=>x.onclick=async()=>{mode=x.dataset.mode;await study('mode',mode)});
$('#focusmin').value=focus;$('#breakmin').value=brk;$('#save').onclick=async()=>{focus=Math.max(5,Math.min(120,+$('#focusmin').value||25));brk=Math.max(1,Math.min(30,+$('#breakmin').value||5));const r=await fetch(`/settings?focus=${focus}&break=${brk}`);if(!r.ok)throw Error('Could not save settings');await refresh()};
async function refresh(){try{let d=await api('/api');if(d.finished&&d.mode==='focus'){await fetch('/study?action=mode&mode=break');d=await api('/api')}deviceOnline=true;tasks=d.tasks||[];events=d.events||[];focus=d.duration||25;brk=d.breakDuration||5;sessions=d.sessions||0;running=!!d.running;$('#deviceconnection').textContent='Connected · 192.168.4.1';$('#deviceconnection').style.color='#72d9b1';let dev=$('.device .sub');if(dev)dev.textContent='ESP32 DEVICE · LIVE SYNC';$('#focusmin').value=focus;$('#breakmin').value=brk;$('#status').textContent=d.status+(d.mode==='focus'?(d.deskOccupied?' · Desk detected':' · Desk empty'):'');tick(d);render()}catch(e){deviceOnline=false;$('#deviceconnection').textContent='Connection unavailable';$('#deviceconnection').style.color='#ff9b9b';$('#status').textContent='Cannot reach RoboMate at 192.168.4.1';let dev=$('.device .sub');if(dev)dev.textContent='DEVICE OFFLINE';}}
setInterval(refresh,1500);refresh();
</script></body></html>)RMSITE"));
}

void startWebDashboard() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  // Connect to school WPA2-Enterprise using PEAP username/password.
  // The RoboMate access point remains active even if school Wi-Fi is unavailable.
  if (strlen(WIFI_SSID) > 0 && strlen(WIFI_USERNAME) > 0 && strlen(WIFI_PASSWORD) > 0) {
    const char* eapIdentity = (strlen(WIFI_IDENTITY) > 0) ? WIFI_IDENTITY : WIFI_USERNAME;
    Serial.println("Connecting to school WPA2-Enterprise Wi-Fi (PEAP)...");
    WiFi.begin(WIFI_SSID, WPA2_AUTH_PEAP, eapIdentity, WIFI_USERNAME, WIFI_PASSWORD);
    unsigned long wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 20000) {
      delay(250);
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.print("School Wi-Fi connected. IP: ");
      Serial.println(WiFi.localIP());
      configTzTime("CET-1CEST,M3.5.0/2,M10.5.0/3", "pool.ntp.org", "time.google.com");
    } else {
      Serial.println("School Wi-Fi connection failed; RoboMate AP remains available.");
    }
  } else {
    Serial.println("School Wi-Fi credentials not configured; using RoboMate AP only.");
  }
  server.on("/", HTTP_GET, [](){ server.send(200, "text/html; charset=utf-8", makeDashboard()); });
  server.on("/api", HTTP_GET, [](){
    String status;
    if (timerFinished) status = breakMode ? "Break complete" : "Focus complete";
    else if (timerRequested && !breakMode && !deskOccupied) status = "Paused - desk empty";
    else if (timerRequested) status = breakMode ? "Break active" : "Focus active";
    else status = "Ready";
    String j = "{\"seconds\":" + String(timerRemainingSeconds()) + ",\"duration\":" + String(focusDurationMinutes) + ",\"breakDuration\":" + String(breakDurationMinutes) + ",\"running\":" + String(timerRequested ? "true" : "false") + ",\"finished\":" + String(timerFinished ? "true" : "false") + ",\"mode\":\"" + String(breakMode ? "break" : "focus") + "\",\"deskOccupied\":" + String(deskOccupied ? "true" : "false") + ",\"sessions\":" + String(sessionsCompleted) + ",\"status\":\"" + status + "\",\"tasks\":[";
    for(int i=0;i<TASK_COUNT;i++) {
      if(i) j += ",";
      j += "{\"id\":" + String(i+1) + ",\"title\":\"" + jsonEscape(tasks[i].name) + "\",\"category\":\"" + jsonEscape(tasks[i].category) + "\",\"priority\":\"" + jsonEscape(tasks[i].priority) + "\",\"date\":\"" + jsonEscape(tasks[i].dueDate) + "\",\"done\":" + String(tasks[i].completed ? "true" : "false") + "}";
    }
    j += "],\"events\":[";
    for(int i=0;i<SCHEDULE_COUNT;i++) {
      if(i) j += ",";
      j += "{\"id\":" + String(i+1) + ",\"time\":\"" + jsonEscape(scheduleItems[i].time) + "\",\"title\":\"" + jsonEscape(scheduleItems[i].title) + "\",\"duration\":" + String(scheduleItems[i].duration) + "}";
    }
    j += "]}";
    server.send(200,"application/json",j);
  });
  server.on("/api/task", HTTP_GET, [](){
    String op=server.arg("op"); int id=server.arg("id").toInt()-1;
    if(op=="add" && TASK_COUNT<TASK_CAPACITY){
      Task &t=tasks[TASK_COUNT++]; memset(&t,0,sizeof(t));
      copyArg(t.name,sizeof(t.name),server.arg("title"));
      copyArg(t.category,sizeof(t.category),server.arg("category"));
      copyArg(t.priority,sizeof(t.priority),server.arg("priority"));
      copyArg(t.dueDate,sizeof(t.dueDate),server.arg("date"));
      t.completed=server.arg("done")=="true";
    } else if(op=="update"&&id>=0&&id<TASK_COUNT){
      Task&t=tasks[id]; copyArg(t.name,sizeof(t.name),server.arg("title"));
      copyArg(t.category,sizeof(t.category),server.arg("category"));
      copyArg(t.priority,sizeof(t.priority),server.arg("priority"));
      copyArg(t.dueDate,sizeof(t.dueDate),server.arg("date"));
      t.completed=server.arg("done")=="true";
    } else if(op=="delete"&&id>=0&&id<TASK_COUNT){
      for(int i=id;i<TASK_COUNT-1;i++)tasks[i]=tasks[i+1]; TASK_COUNT--;
      if(selectedTask>=TASK_COUNT)selectedTask=max(0,TASK_COUNT-1);
    } else { server.send(400,"application/json","{\"ok\":false}"); return; }
    saveDeviceData(); pageDirty=true; server.send(200,"application/json","{\"ok\":true}");
  });
  server.on("/api/event", HTTP_GET, [](){
    String op=server.arg("op"); int id=server.arg("id").toInt()-1;
    if(op=="add"&&SCHEDULE_COUNT<SCHEDULE_CAPACITY){
      ScheduleItem&e=scheduleItems[SCHEDULE_COUNT++]; memset(&e,0,sizeof(e));
      copyArg(e.title,sizeof(e.title),server.arg("title"));
      copyArg(e.time,sizeof(e.time),server.arg("time"));
      e.duration=constrain(server.arg("duration").toInt(),5,1440);
    } else if(op=="delete"&&id>=0&&id<SCHEDULE_COUNT){
      for(int i=id;i<SCHEDULE_COUNT-1;i++)scheduleItems[i]=scheduleItems[i+1]; SCHEDULE_COUNT--;
      if(selectedSchedule>=SCHEDULE_COUNT)selectedSchedule=max(0,SCHEDULE_COUNT-1);
    } else { server.send(400,"application/json","{\"ok\":false}"); return; }
    saveDeviceData(); pageDirty=true; server.send(200,"application/json","{\"ok\":true}");
  });
  server.on("/settings", HTTP_GET, [](){
    if(server.hasArg("focus"))focusDurationMinutes=constrain(server.arg("focus").toInt(),5,120);
    if(server.hasArg("break"))breakDurationMinutes=constrain(server.arg("break").toInt(),1,30);
    saveSettings();
    if(!breakMode) focusRemaining=focusDurationSeconds(); else breakRemaining=breakDurationMinutes*60;
    timerRequested=false;timerFinished=false;lastTimerTick=millis();pageDirty=true;
    server.send(200,"text/plain","OK");
  });
  server.on("/study", HTTP_GET, [](){
    String a=server.arg("action");
    if(a=="mode") {
      breakMode = server.arg("mode")=="break";
      timerRequested=false; timerFinished=false;
      setTimerRemainingSeconds(breakMode ? breakDurationMinutes*60 : focusDurationSeconds());
    } else if(a=="start") {
      if(timerFinished || timerRemainingSeconds()==0) {
        setTimerRemainingSeconds(breakMode ? breakDurationMinutes*60 : focusDurationSeconds());
        timerFinished=false;
      }
      timerRequested=true; lastTimerTick=millis();
    } else if(a=="pause") timerRequested=false;
    else if(a=="reset") {
      timerRequested=false;timerFinished=false;
      setTimerRemainingSeconds(breakMode ? breakDurationMinutes*60 : focusDurationSeconds());
    }
    pageDirty=true;server.send(200,"text/plain","OK");
  });
  server.begin();
}

void startupAnimation() {
  tft.fillScreen(C_BG);
  tft.setTextColor(C_CYAN); tft.setTextSize(2); tft.setCursor(28,48); tft.print("HELLO!");
  tft.drawFastHLine(35,72,90,C_CYAN); delay(650);
  tft.fillScreen(C_BG); tft.setTextSize(1); tft.setTextColor(C_WHITE); tft.setCursor(20,48); tft.print("WELCOME TO");
  tft.setTextSize(2); tft.setTextColor(C_CYAN); tft.setCursor(16,65); tft.print("ROBOMATE");
  for(int x=20;x<=140;x+=12){ tft.drawFastHLine(20,98,x-20,C_BLUE); delay(45); }
  delay(250);
}

void taskCompleteAnimation() {
  // Brief checkmark animation; keeps the rest of the interface intact.
  tft.fillRoundRect(34,43,92,48,7,C_PANEL);
  tft.drawRoundRect(34,43,92,48,7,C_CYAN);
  for(int i=0;i<3;i++){ tft.drawLine(65,67,75+i*2,77,C_GREEN); delay(35); }
  tft.drawLine(75,77,96,54,C_GREEN);
  tft.setTextSize(1); tft.setTextColor(C_WHITE); tft.setCursor(51,99); tft.print("TASK DONE!");
  beep(1700,90); delay(420);
}

// =======================================================
// 30. SETUP
// =======================================================

void setup() {

  Serial.begin(115200);

  // Ultrasonic sensor
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  digitalWrite(TRIG_PIN, LOW);

  // RGB LED
  pinMode(LED_R, OUTPUT);
  pinMode(LED_G, OUTPUT);
  pinMode(LED_B, OUTPUT);

  // Buzzer
  pinMode(BUZZER_PIN, OUTPUT);

  // KY-040
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);

  // Initial encoder state
  lastEncoderState =
    (digitalRead(ENC_CLK) << 1) |
     digitalRead(ENC_DT);

  // TFT SPI
  SPI.begin(
    TFT_SCK,
    -1,
    TFT_MOSI,
    TFT_CS
  );

  tft.initR(INITR_BLACKTAB);

  tft.setRotation(1);

  tft.fillScreen(C_BG);

  // Restore user settings from ESP32 non-volatile storage.
  loadSavedSettings();
  loadDeviceData();
  breakRemaining = breakDurationMinutes * 60;

  // Initialize timer reference
  lastTimerTick = millis();

  startupAnimation();
  startWebDashboard();

  // Startup status
  setRGB(0, 0, 255);

  beep(1500, 100);

  pageDirty = true;

  renderPage();

  Serial.println();
  Serial.println("=========================");
  Serial.println(" ROBOMATE v3.2 ENTERPRISE STARTED");
  Serial.println("=========================");
}

// =======================================================
// 31. MAIN LOOP
// =======================================================

void loop() {

  server.handleClient();
  updateDistance();

  updateTimer();

  updateInputs();

  updateRGB();

  renderPage();

  updateDynamicDisplay();
}

