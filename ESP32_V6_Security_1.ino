/*
 * ================================================================
 *  Smart Home — ESP32  V6
 *  Role: FULL SECURITY CONTROLLER
 *  Auther: Seif Hussein
 * ================================================================
 *
 *  ESP32 PIN MAP
 *  ┌──────────────────────────────────────────────────────────┐
 *  │  KEYPAD 4×4                                              │
 *  │  Row1=GPIO13  Row2=GPIO12  Row3=GPIO14  Row4=GPIO27      │
 *  │  Col1=GPIO26  Col2=GPIO25  Col3=GPIO33  Col4=GPIO32      │
 *  ├──────────────────────────────────────────────────────────┤
 *  │  FINGERPRINT R307  (Hardware UART2)                      │
 *  │  GPIO16 (RX2) ← R307 TX                                 │
 *  │  GPIO17 (TX2) → R307 RX                                 │
 *  │  R307 VCC = 3.3V or 5V    R307 GND = GND               │
 *  ├──────────────────────────────────────────────────────────┤
 *  │  RFID RC522  (SPI)                                       │
 *  │  SS/SDA = GPIO5    SCK  = GPIO18                        │
 *  │  MOSI   = GPIO23   MISO = GPIO19                        │
 *  │  RST    = GPIO4    VCC  = 3.3V   GND = GND             │
 *  ├──────────────────────────────────────────────────────────┤
 *  │  UART0 → Arduino Uno                                     │
 *  │  GPIO1 (TX0) → Uno RX (D0)   direct 3.3V→5V OK        │
 *  │  GPIO3 (RX0) ← Uno TX (D1)   via voltage divider       │
 *  │                1kΩ between Uno TX and node              │
 *  │                2kΩ between node and GND                 │
 *  │                node → ESP32 RX0                         │
 *  └──────────────────────────────────────────────────────────┘
 *
 *  ACCESS METHODS (any one opens the door)
 *    1. Keypad    → type password + press '#'
 *    2. Fingerprint → place enrolled finger
 *    3. RFID      → tap allowed card/tag
 *    4. Blynk     → press "Open Door" button in app
 *
 *  BLYNK VIRTUAL PIN MAP
 *  ┌────┬──────────────────────┬────────────────────────────┐
 *  │ V0 │ Smoke raw            │ Gauge                      │
 *  │ V1 │ Gas alert 0/1        │ LED widget (red)           │
 *  │ V2 │ Temperature °C       │ Gauge + SuperChart         │
 *  │ V3 │ Humidity %           │ Gauge                      │
 *  │ V4 │ LDR raw              │ Gauge                      │
 *  │ V5 │ Soil moisture raw    │ Gauge                      │
 *  │ V6 │ Flame detected 0/1   │ LED widget (orange)        │
 *  │ V7 │ Fan state 0/1        │ LED widget (blue)          │
 *  │ V8 │ Pump state 0/1       │ LED widget (blue)          │
 *  │ V9 │ Door open 0/1        │ LED widget (green)         │
 *  │V10 │ Garage open 0/1      │ LED widget (green)         │
 *  │V11 │ Distance cm          │ Label / Gauge              │
 *  │V12 │ Fan override switch  │ Switch widget              │
 *  │V13 │ Pump override switch │ Switch widget              │
 *  │V14 │ Open door (remote)   │ Button (momentary)         │
 *  │V15 │ Open garage (remote) │ Button (momentary)         │
 *  │V16 │ Wrong attempts count │ Label                      │
 *  │V17 │ Event log            │ Terminal widget            │
 *  └────┴──────────────────────┴────────────────────────────┘
 * ================================================================
 */

// ── FILL THESE IN ────────────────────────────────────────────
#define BLYNK_TEMPLATE_ID   "TMPLxxxxxx"
#define BLYNK_TEMPLATE_NAME "SmartHomeV6"
#define BLYNK_AUTH_TOKEN    "YourAuthTokenHere"

#define WIFI_SSID           "YourWiFiName"
#define WIFI_PASSWORD       "YourWiFiPassword"

const String DOOR_PASSWORD = "1234";   // ← change this!

// ── Allowed RFID UIDs ─────────────────────────────────────────
// Each entry is the 4-byte UID printed as uppercase hex "AABBCCDD"
const String allowedUIDs[] = {
  "A1B2C3D4",   // ← replace with your card's UID
  "11223344"    // ← add more cards here
};
const int NUM_CARDS = sizeof(allowedUIDs) / sizeof(allowedUIDs[0]);

// ─────────────────────────────────────────────────────────────
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <ArduinoJson.h>
#include <Keypad.h>
#include <Adafruit_Fingerprint.h>
#include <SPI.h>
#include <MFRC522.h>

// ── Keypad 4×4 ───────────────────────────────────────────────
const byte KP_ROWS = 4, KP_COLS = 4;
char keys[KP_ROWS][KP_COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[KP_ROWS] = {13, 12, 14, 27};
byte colPins[KP_COLS] = {26, 25, 33, 32};
Keypad keypad(makeKeymap(keys), rowPins, colPins, KP_ROWS, KP_COLS);

// ── Fingerprint R307 on UART2 ────────────────────────────────
HardwareSerial fpSerial(2);               // UART2: RX=GPIO16 TX=GPIO17
Adafruit_Fingerprint finger(&fpSerial);

// ── RFID RC522 ───────────────────────────────────────────────
#define RFID_SS  5
#define RFID_RST 4
MFRC522 rfid(RFID_SS, RFID_RST);

// ── UART0 to Arduino Uno ─────────────────────────────────────
// Serial  = UART0 (GPIO1 TX / GPIO3 RX) — default Serial on ESP32
// Serial  baud 9600 matches Uno

// ── Virtual pin aliases ───────────────────────────────────────
#define VP_SMOKE      V0
#define VP_GAS        V1
#define VP_TEMP       V2
#define VP_HUM        V3
#define VP_LDR        V4
#define VP_SOIL       V5
#define VP_FLAME      V6
#define VP_FAN        V7
#define VP_PUMP       V8
#define VP_DOOR       V9
#define VP_GARAGE     V10
#define VP_DIST       V11
#define VP_FAN_SW     V12
#define VP_PUMP_SW    V13
#define VP_DOOR_BTN   V14
#define VP_GARAGE_BTN V15
#define VP_ATTEMPTS   V16
#define VP_LOG        V17

// ── Password / lockout state ──────────────────────────────────
String        inputBuf      = "";
int           wrongAttempts = 0;
bool          lockedOut     = false;
unsigned long lockoutStart  = 0;
const unsigned long LOCKOUT_MS  = 30000UL; // 30 s
const int          MAX_ATTEMPTS = 3;

// ── Previous sensor states (for change-only notifications) ────
bool prevGas    = false;
bool prevFlame  = false;
bool prevDoor   = false;
bool prevGarage = false;
bool prevPump   = false;

String   serialBuf = "";
BlynkTimer timer;

// ── Utility: log to Blynk Terminal + Serial ──────────────────
void blynkLog(const String& msg) {
  Blynk.virtualWrite(VP_LOG, msg + "\n");
  Serial.println("[LOG] " + msg);
}

// ─────────────────────────────────────────────────────────────
//  Access grant / deny — central functions
// ─────────────────────────────────────────────────────────────
void grantEntry(const String& reason) {
  wrongAttempts = 0;
  inputBuf      = "";
  Serial.println("CMD:unlock");          // → Arduino Uno
  Blynk.virtualWrite(VP_ATTEMPTS, 0);
  blynkLog("ACCESS GRANTED — " + reason);
  Blynk.logEvent("access_granted", "Granted: " + reason);
}

void denyEntry(const String& reason) {
  inputBuf = "";
  wrongAttempts++;
  Blynk.virtualWrite(VP_ATTEMPTS, wrongAttempts);

  String msg = "DENIED — " + reason +
               " (" + String(wrongAttempts) + "/" + String(MAX_ATTEMPTS) + ")";
  blynkLog(msg);

  if (wrongAttempts >= MAX_ATTEMPTS) {
    lockedOut    = true;
    lockoutStart = millis();
    Serial.println("CMD:lockout");       // → Arduino Uno
    Blynk.logEvent("lockout_alert",
                   "Lockout after " + String(MAX_ATTEMPTS) + " attempts");
    blynkLog("SYSTEM LOCKED — 30 seconds");
  } else {
    Serial.println("CMD:deny");          // → Arduino Uno
  }
}

// ─────────────────────────────────────────────────────────────
//  1. KEYPAD handler
//  '#' = confirm entry    '*' = clear buffer
// ─────────────────────────────────────────────────────────────
void handleKeypad() {
  // Check lockout expiry
  if (lockedOut) {
    if (millis() - lockoutStart >= LOCKOUT_MS) {
      lockedOut     = false;
      wrongAttempts = 0;
      Blynk.virtualWrite(VP_ATTEMPTS, 0);
      blynkLog("Lockout expired — system ready");
    }
    return; // ignore all keys while locked
  }

  char key = keypad.getKey();
  if (!key) return;

  if (key == '*') {
    // Clear input buffer
    inputBuf = "";
    return;
  }

  if (key == '#') {
    // Confirm
    if (inputBuf == DOOR_PASSWORD) {
      grantEntry("Keypad password");
    } else {
      denyEntry("Wrong password");
    }
    return;
  }

  // Accumulate digit (max 8 chars)
  if (inputBuf.length() < 8) inputBuf += key;
}

// ─────────────────────────────────────────────────────────────
//  2. FINGERPRINT handler
// ─────────────────────────────────────────────────────────────
void handleFingerprint() {
  if (lockedOut) return;

  uint8_t p = finger.getImage();
  if (p != FINGERPRINT_OK) return;         // no finger or error

  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) return;

  p = finger.fingerFastSearch();
  if (p == FINGERPRINT_OK) {
    // Match found
    grantEntry("Fingerprint ID:" + String(finger.fingerID));
  } else {
    // Finger present but no match
    denyEntry("Unknown fingerprint");
  }
}

// ─────────────────────────────────────────────────────────────
//  3. RFID handler
// ─────────────────────────────────────────────────────────────
void handleRFID() {
  if (lockedOut) return;
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial())   return;

  // Build UID string
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  Serial.println("[RFID] Card: " + uid);

  // Check against allowed list
  bool allowed = false;
  for (int i = 0; i < NUM_CARDS; i++) {
    if (uid == allowedUIDs[i]) { allowed = true; break; }
  }

  if (allowed) {
    grantEntry("RFID " + uid);
  } else {
    denyEntry("Unknown RFID " + uid);
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

// ─────────────────────────────────────────────────────────────
//  Blynk callbacks — controls sent from app to Arduino
// ─────────────────────────────────────────────────────────────

BLYNK_WRITE(V12) {   // Fan switch
  int v = param.asInt();
  Serial.println(v ? "CMD:fan:1" : "CMD:fan:0");
  blynkLog(v ? "Fan: manual ON" : "Fan: manual OFF");
}

BLYNK_WRITE(V13) {   // Pump switch
  int v = param.asInt();
  Serial.println(v ? "CMD:pump:1" : "CMD:pump:0");
  blynkLog(v ? "Pump: manual ON" : "Pump: manual OFF");
}

BLYNK_WRITE(V14) {   // Open door remotely
  if (param.asInt() == 1) {
    Serial.println("CMD:door:open");
    blynkLog("Door opened from Blynk");
  }
}

BLYNK_WRITE(V15) {   // Open garage remotely
  if (param.asInt() == 1) {
    Serial.println("CMD:garage:open");
    blynkLog("Garage opened from Blynk");
  }
}

// ─────────────────────────────────────────────────────────────
//  Parse JSON from Arduino Uno → push all values to Blynk
// ─────────────────────────────────────────────────────────────
void processPacket(const String& json) {
  JsonDocument doc;
  if (deserializeJson(doc, json) != DeserializationError::Ok) return;

  int   smoke  = doc["smoke"]  | 0;
  bool  gas    = (int)doc["gas"]    == 1;
  float temp   = doc["temp"]   | 0.0f;
  float hum    = doc["hum"]    | 0.0f;
  int   ldr    = doc["ldr"]    | 0;
  int   soil   = doc["soil"]   | 0;
  bool  flame  = (int)doc["flame"]  == 1;
  bool  fan    = (int)doc["fan"]    == 1;
  bool  pump   = (int)doc["pump"]   == 1;
  bool  door   = (int)doc["door"]   == 1;
  bool  garage = (int)doc["garage"] == 1;
  long  dist   = doc["dist"]   | -1;

  // Push readings to Blynk dashboard
  Blynk.virtualWrite(VP_SMOKE,  smoke);
  Blynk.virtualWrite(VP_GAS,    gas    ? 255 : 0);
  Blynk.virtualWrite(VP_TEMP,   temp);
  Blynk.virtualWrite(VP_HUM,    hum);
  Blynk.virtualWrite(VP_LDR,    ldr);
  Blynk.virtualWrite(VP_SOIL,   soil);
  Blynk.virtualWrite(VP_FLAME,  flame  ? 255 : 0);
  Blynk.virtualWrite(VP_FAN,    fan    ? 255 : 0);
  Blynk.virtualWrite(VP_PUMP,   pump   ? 255 : 0);
  Blynk.virtualWrite(VP_DOOR,   door   ? 255 : 0);
  Blynk.virtualWrite(VP_GARAGE, garage ? 255 : 0);
  if (dist > 0) Blynk.virtualWrite(VP_DIST, dist);

  // ── Notifications on state change only ──────────────────
  if (gas && !prevGas) {
    String m = "GAS ALERT! Smoke=" + String(smoke);
    Blynk.logEvent("gas_alert", m);
    blynkLog(m);
  }
  prevGas = gas;

  if (flame && !prevFlame) {
    Blynk.logEvent("flame_alert", "FLAME DETECTED!");
    blynkLog("FLAME DETECTED!");
  }
  prevFlame = flame;

  if (door && !prevDoor) {
    blynkLog("Door OPENED");
    Blynk.logEvent("door_event", "Door opened");
  } else if (!door && prevDoor) {
    blynkLog("Door CLOSED");
  }
  prevDoor = door;

  if (garage && !prevGarage) {
    blynkLog("Garage OPENED (IR triggered)");
    Blynk.logEvent("garage_event", "Garage opened by IR");
  } else if (!garage && prevGarage) {
    blynkLog("Garage CLOSED");
  }
  prevGarage = garage;

  if (pump && !prevPump)   blynkLog("Pump ON  — soil is dry");
  if (!pump && prevPump)   blynkLog("Pump OFF — soil is OK");
  prevPump = pump;
}

// ─────────────────────────────────────────────────────────────
void setup() {
  // UART0 to Arduino Uno (also used for USB debug when not connected to Uno)
  Serial.begin(9600);

  // Fingerprint R307 on UART2
  fpSerial.begin(57600, SERIAL_8N1, 16, 17); // RX=16, TX=17
  delay(100);
  if (finger.verifyPassword()) {
    Serial.println("[FP] Sensor found");
  } else {
    Serial.println("[FP] Sensor NOT found — check GPIO16/17");
  }
  finger.getTemplateCount();
  Serial.print("[FP] Enrolled templates: ");
  Serial.println(finger.templateCount);

  // SPI + RFID
  SPI.begin();
  rfid.PCD_Init();
  Serial.println("[RFID] Ready");

  // Blynk + Wi-Fi
  Serial.println("[Blynk] Connecting...");
  Blynk.begin(BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASSWORD);
  Serial.println("[Blynk] Connected");

  // Reconnect watchdog every 30 s
  timer.setInterval(30000L, []() {
    if (!Blynk.connected()) Blynk.connect();
  });

  Serial.println("[ESP32] Security controller ready");
}

// ─────────────────────────────────────────────────────────────
void loop() {
  Blynk.run();
  timer.run();

  // ── Security checks (all 3 methods) ─────────────────────
  handleKeypad();
  handleFingerprint();
  handleRFID();

  // ── Read JSON lines from Arduino Uno ─────────────────────
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n') {
      serialBuf.trim();
      if (serialBuf.startsWith("{")) processPacket(serialBuf);
      else if (serialBuf.startsWith("EVENT:")) blynkLog(serialBuf);
      serialBuf = "";
    } else {
      serialBuf += c;
      if (serialBuf.length() > 300) serialBuf = "";
    }
  }
}
