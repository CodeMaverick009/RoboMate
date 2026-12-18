ROBOMATE FINAL LIQUID GLASS v3.2 — WPA2-ENTERPRISE BUILD

This version keeps the Liquid Glass website hosted by the ESP32 at:
http://192.168.4.1

LOCAL ACCESS POINT (works independently of school Wi-Fi)
- SSID: RoboMate
- Password: studyrobot26
- Website: http://192.168.4.1

SCHOOL WI-FI CONFIGURATION
This build uses the Arduino-ESP32 WPA2-Enterprise PEAP connection method.
Open the .ino file and fill in these constants near the top:

const char* WIFI_SSID = "";
const char* WIFI_USERNAME = "";
const char* WIFI_PASSWORD = "";
const char* WIFI_IDENTITY = "";

Enter the school network name, username and password. WIFI_IDENTITY is
optional; when left blank, the firmware uses WIFI_USERNAME as the identity.
Do not share your school credentials or commit them to a public repository.

IMPORTANT AUTHENTICATION NOTE
WPA2-Enterprise can use different EAP methods. This firmware is configured
for PEAP (commonly paired with MSCHAPv2). If the school specifies EAP-TTLS,
EAP-TLS, a required anonymous identity, or a CA certificate, this configuration
must be adjusted to match the school's IT instructions. Do not guess certificate
or identity settings.

The ESP32 starts the RoboMate access point first. It remains available even if
the school network cannot be joined. NTP clock synchronization is attempted
only after the school Wi-Fi connection succeeds and the network permits NTP.

TIMER AND WEBSITE
- The website countdown animates locally between ESP32 status updates.
- The ESP32 remains the timer source of truth; the page polls the device.
- The website uses a Calibri/Arial system font stack and needs no external font.
- Tasks, schedule entries and settings are stored by the ESP32 Preferences system.

UPLOAD
1. Open RoboMate_Final_LiquidGlass_v3_2_Enterprise.ino in Arduino IDE.
2. Select your ESP32 board and COM port.
3. Enter school Wi-Fi settings if you are ready to configure them.
4. Compile and upload.
5. Connect your laptop to RoboMate and open http://192.168.4.1.

VALIDATION
The source changes and embedded JavaScript were checked for consistency.
The ESP32 Arduino toolchain and physical hardware were not available here,
so this build has not been compiled or hardware-tested in this environment.
