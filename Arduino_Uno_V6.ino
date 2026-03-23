/*
 * ================================================================
 *  Smart Home — Arduino Uno  V6
 *  Role: Sensors + Actuators ONLY
 *  Security (Keypad / Fingerprint / RFID) is handled by ESP32
 *  Auther: Seif Hussein
 * ================================================================
 *
 *  PIN MAP  (20 pins — all accounted for)
 *  ┌──────────────────────────────────────────────────────────┐
 *  │  COMMUNICATION                                           │
 *  │  D0 (RX) ← ESP32 TX0 (GPIO1)   commands in             │
 *  │  D1 (TX) → ESP32 RX0 (GPIO3)   JSON sensor data out    │
 *  │            via voltage divider: 1kΩ + 2kΩ              │
 *  ├──────────────────────────────────────────────────────────┤
 *  │  SENSORS                                                 │
 *  │  D2   DHT11                                             │
 *  │  D3   Flame sensor   (LOW = flame detected)             │
 *  │  D4   IR sensor      (LOW = object detected)            │
 *  │  D5   Ultrasonic TRIG                                   │
 *  │  D6   Ultrasonic ECHO                                   │
 *  │  A0   Smoke MQ2      (analog)                           │
 *  │  A1   LDR            (analog)                           │
 *  │  A2   Soil moisture  (analog)                           │
 *  ├──────────────────────────────────────────────────────────┤
 *  │  ACTUATORS                                               │
 *  │  D7   Fan relay      (HIGH = ON)                        │
 *  │  D8   Water pump relay (HIGH = ON)                      │
 *  │  D9   Door servo     (PWM)                              │
 *  │  D10  Garage servo   (PWM)                              │
 *  ├──────────────────────────────────────────────────────────┤
 *  │  INDICATORS                                              │
 *  │  D11  Green LED      (access granted — from ESP32 cmd)  │
 *  │  D12  Red LED        (alert — smoke / flame / denied)   │
 *  │  D13  Buzzer                                            │
 *  │  A4   LCD SDA  (I2C — fixed hardware pin)               │
 *  │  A5   LCD SCL  (I2C — fixed hardware pin)               │
 *  └──────────────────────────────────────────────────────────┘
 *
 *  COMMANDS RECEIVED FROM ESP32  (newline terminated)
 *    CMD:unlock       → open door, green LED, 2 beeps
 *    CMD:deny         → red LED, 3 long beeps
 *    CMD:lockout      → red LED flash, 5 beeps, LCD message
 *    CMD:fan:1        → fan ON  (Blynk manual override)
 *    CMD:fan:0        → fan OFF (Blynk manual override)
 *    CMD:fan:auto     → fan returns to auto temp control
 *    CMD:pump:1       → pump ON  (Blynk manual override)
 *    CMD:pump:0       → pump OFF (Blynk manual override)
 *    CMD:pump:auto    → pump returns to auto soil control
 *    CMD:door:open    → open door remotely from Blynk
 *    CMD:garage:open  → open garage remotely from Blynk
 *
 *  JSON SENT TO ESP32  (every ~900 ms)
 *    {"smoke":320,"gas":0,"temp":27.5,"hum":60.0,
 *     "ldr":512,"soil":380,"flame":0,"fan":1,
 *     "pump":0,"door":0,"garage":0,"dist":45}
 *
 *  LIBRARIES  (Arduino Library Manager)
 *    DHT sensor library   — Adafruit
 *    LiquidCrystal I2C   — Frank de Brabander
 *    Servo               — built-in
 * ================================================================
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <Servo.h>

// ── LCD ──────────────────────────────────────────────────────
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ── Pin definitions ──────────────────────────────────────────
#define DHT_PIN       2
#define FLAME_PIN     3
#define IR_PIN        4
#define TRIG_PIN      5
#define ECHO_PIN      6
#define FAN_PIN       7
#define PUMP_PIN      8
#define DOOR_PIN      9
#define GARAGE_PIN    10
#define GREEN_LED     11
#define RED_LED       12
#define BUZZER_PIN    13

#define SMOKE_PIN     A0
#define LDR_PIN       A1
#define SOIL_PIN      A2
// A4 = SDA (LCD)  A5 = SCL (LCD) — don't touch

// ── Thresholds ───────────────────────────────────────────────
#define SMOKE_THRESHOLD   500     // MQ2 analog — above = gas alert
#define TEMP_FAN_ON       28.0f   // °C — fan auto ON above this
#define SOIL_DRY_VAL      400     // analog — below = dry → pump ON
#define DOOR_OPEN_MS      5000UL  // ms door stays open
#define GARAGE_OPEN_MS    6000UL  // ms garage stays open
#define GREEN_LED_MS      3000UL  // ms green LED stays on after access

// ── Objects ───────────────────────────────────────────────────
DHT   dht(DHT_PIN, DHT11);
Servo doorServo;
Servo garageServo;

// ── Runtime state ─────────────────────────────────────────────
bool  doorOpen        = false;
bool  garageOpen      = false;
bool  fanOverride     = false;
bool  fanOverrideVal  = false;
bool  pumpOverride    = false;
bool  pumpOverrideVal = false;
bool  greenLedOn      = false;

unsigned long doorOpenTime    = 0;
unsigned long garageOpenTime  = 0;
unsigned long greenLedTime    = 0;
unsigned long lastPacketTime  = 0;
const unsigned long PACKET_MS = 900UL;

String uartBuf = "";

// ── Helpers ───────────────────────────────────────────────────
void beep(int times, int onMs = 120, int offMs = 80) {
  for (int i = 0; i < times; i++) {
    digitalWrite(BUZZER_PIN, HIGH); delay(onMs);
    digitalWrite(BUZZER_PIN, LOW);
    if (i < times - 1) delay(offMs);
  }
}

void lcdMsg(const char* r0, const char* r1 = "                ") {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(r0);
  lcd.setCursor(0, 1); lcd.print(r1);
}

// ── Door control ──────────────────────────────────────────────
void openDoor(const char* reason = "") {
  doorServo.write(90);
  doorOpen     = true;
  doorOpenTime = millis();
  // Green LED on for access-granted visual
  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(RED_LED,   LOW);
  greenLedOn   = true;
  greenLedTime = millis();
  beep(2, 100, 60);
  lcdMsg("Door: OPEN", reason);
  Serial.println(F("EVENT:door_open"));
}

void closeDoor() {
  doorServo.write(0);
  doorOpen = false;
  Serial.println(F("EVENT:door_close"));
}

// ── Garage control ────────────────────────────────────────────
void openGarage() {
  garageServo.write(90);
  garageOpen     = true;
  garageOpenTime = millis();
  beep(1, 200);
  lcdMsg("Garage: OPEN", "IR detected");
  Serial.println(F("EVENT:garage_open"));
}

void closeGarage() {
  garageServo.write(0);
  garageOpen = false;
  Serial.println(F("EVENT:garage_close"));
}

// ── Ultrasonic distance (cm), returns -1 on timeout ──────────
long getDistance() {
  digitalWrite(TRIG_PIN, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long dur = pulseIn(ECHO_PIN, HIGH, 30000UL);
  return dur == 0 ? -1 : dur / 58;
}

// ── Handle commands from ESP32 ────────────────────────────────
void handleCommand(const String& cmd) {

  // ── Security commands (sent by ESP32 after auth check) ──
  if (cmd == "CMD:unlock") {
    openDoor("Auth OK");
  }
  else if (cmd == "CMD:deny") {
    digitalWrite(RED_LED, HIGH);
    beep(3, 300, 100);
    delay(600);
    digitalWrite(RED_LED, LOW);
    lcdMsg("Access DENIED", "Try again");
    delay(800);
    lcdMsg("Ready", "");
  }
  else if (cmd == "CMD:lockout") {
    for (int i = 0; i < 5; i++) {
      digitalWrite(RED_LED,    HIGH);
      digitalWrite(BUZZER_PIN, HIGH); delay(200);
      digitalWrite(RED_LED,    LOW);
      digitalWrite(BUZZER_PIN, LOW);  delay(100);
    }
    lcdMsg("!! LOCKED OUT !!", "Wait 30 seconds");
    Serial.println(F("EVENT:lockout"));
  }

  // ── Fan override ────────────────────────────────────────
  else if (cmd == "CMD:fan:1")    { fanOverride = true;  fanOverrideVal = true;  }
  else if (cmd == "CMD:fan:0")    { fanOverride = true;  fanOverrideVal = false; }
  else if (cmd == "CMD:fan:auto") { fanOverride = false; }

  // ── Pump override ───────────────────────────────────────
  else if (cmd == "CMD:pump:1")    { pumpOverride = true;  pumpOverrideVal = true;  }
  else if (cmd == "CMD:pump:0")    { pumpOverride = true;  pumpOverrideVal = false; }
  else if (cmd == "CMD:pump:auto") { pumpOverride = false; }

  // ── Remote open from Blynk ──────────────────────────────
  else if (cmd == "CMD:door:open")   { openDoor("Blynk remote"); }
  else if (cmd == "CMD:garage:open") { openGarage(); }
}

// ── Build & send JSON packet to ESP32 ────────────────────────
void sendPacket(int smoke, bool gas, float temp, float hum,
                int ldr,  int soil, bool flame, bool fan,
                bool pump, bool door, bool garage, long dist) {
  Serial.print(F("{"));
  Serial.print(F("\"smoke\":")); Serial.print(smoke);              Serial.print(F(","));
  Serial.print(F("\"gas\":"  )); Serial.print(gas   ? 1 : 0);     Serial.print(F(","));
  Serial.print(F("\"temp\":")); Serial.print(isnan(temp) ? 0 : temp, 1); Serial.print(F(","));
  Serial.print(F("\"hum\":"  )); Serial.print(isnan(hum)  ? 0 : hum,  1); Serial.print(F(","));
  Serial.print(F("\"ldr\":"  )); Serial.print(ldr);                Serial.print(F(","));
  Serial.print(F("\"soil\":"  )); Serial.print(soil);              Serial.print(F(","));
  Serial.print(F("\"flame\":")); Serial.print(flame ? 1 : 0);      Serial.print(F(","));
  Serial.print(F("\"fan\":"  )); Serial.print(fan   ? 1 : 0);      Serial.print(F(","));
  Serial.print(F("\"pump\":"  )); Serial.print(pump  ? 1 : 0);     Serial.print(F(","));
  Serial.print(F("\"door\":"  )); Serial.print(door  ? 1 : 0);     Serial.print(F(","));
  Serial.print(F("\"garage\":")); Serial.print(garage ? 1 : 0);    Serial.print(F(","));
  Serial.print(F("\"dist\":"  )); Serial.print(dist);
  Serial.println(F("}"));
}

// ─────────────────────────────────────────────────────────────
void setup() {
  // Output pins
  pinMode(FAN_PIN,    OUTPUT); digitalWrite(FAN_PIN,    LOW);
  pinMode(PUMP_PIN,   OUTPUT); digitalWrite(PUMP_PIN,   LOW);
  pinMode(GREEN_LED,  OUTPUT); digitalWrite(GREEN_LED,  LOW);
  pinMode(RED_LED,    OUTPUT); digitalWrite(RED_LED,    LOW);
  pinMode(BUZZER_PIN, OUTPUT); digitalWrite(BUZZER_PIN, LOW);
  pinMode(TRIG_PIN,   OUTPUT); digitalWrite(TRIG_PIN,   LOW);

  // Input pins
  pinMode(FLAME_PIN, INPUT);
  pinMode(IR_PIN,    INPUT);
  pinMode(ECHO_PIN,  INPUT);

  // Servos
  doorServo.attach(DOOR_PIN);     doorServo.write(0);
  garageServo.attach(GARAGE_PIN); garageServo.write(0);

  // LCD
  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcdMsg("Smart Home V6", "Starting...");

  // UART to ESP32
  Serial.begin(9600);

  // DHT
  dht.begin();

  delay(1500);
  lcdMsg("System Ready", "");
}

// ─────────────────────────────────────────────────────────────
void loop() {

  // ── 1. Read commands from ESP32 ───────────────────────────
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n') {
      uartBuf.trim();
      if (uartBuf.startsWith("CMD:")) handleCommand(uartBuf);
      uartBuf = "";
    } else {
      uartBuf += c;
      if (uartBuf.length() > 64) uartBuf = "";
    }
  }

  // ── 2. Read all sensors ───────────────────────────────────
  int   smokeVal = analogRead(SMOKE_PIN);
  bool  gasAlert = (smokeVal > SMOKE_THRESHOLD);
  bool  flameOn  = (digitalRead(FLAME_PIN) == LOW);
  float temp     = dht.readTemperature();
  float hum      = dht.readHumidity();
  int   ldrVal   = analogRead(LDR_PIN);
  int   soilVal  = analogRead(SOIL_PIN);
  bool  soilDry  = (soilVal < SOIL_DRY_VAL);
  bool  irDetect = (digitalRead(IR_PIN) == LOW);
  long  dist     = getDistance();

  // ── 3. Fan: auto or Blynk override ───────────────────────
  bool fanOn = fanOverride
               ? fanOverrideVal
               : (!isnan(temp) && temp >= TEMP_FAN_ON);
  digitalWrite(FAN_PIN, fanOn ? HIGH : LOW);

  // ── 4. Pump: auto soil or Blynk override ─────────────────
  bool pumpOn = pumpOverride
                ? pumpOverrideVal
                : soilDry;
  digitalWrite(PUMP_PIN, pumpOn ? HIGH : LOW);

  // ── 5. Smoke / Flame alarm ────────────────────────────────
  if (gasAlert || flameOn) {
    digitalWrite(BUZZER_PIN, HIGH);
    digitalWrite(RED_LED,    HIGH);
    digitalWrite(GREEN_LED,  LOW);
    lcdMsg(flameOn ? "!! FLAME !!" : "!! GAS/SMOKE !!", "EVACUATE NOW");
  } else {
    // Only silence buzzer/red if not in lockout
    digitalWrite(BUZZER_PIN, LOW);
    if (!greenLedOn) digitalWrite(RED_LED, LOW);
  }

  // ── 6. IR triggers garage ─────────────────────────────────
  if (irDetect && !garageOpen) openGarage();

  // ── 7. Auto-close door & garage ──────────────────────────
  if (doorOpen   && millis() - doorOpenTime   >= DOOR_OPEN_MS)   closeDoor();
  if (garageOpen && millis() - garageOpenTime >= GARAGE_OPEN_MS) closeGarage();

  // ── 8. Green LED auto-off ─────────────────────────────────
  if (greenLedOn && millis() - greenLedTime >= GREEN_LED_MS) {
    digitalWrite(GREEN_LED, LOW);
    greenLedOn = false;
  }

  // ── 9. LCD idle status ────────────────────────────────────
  if (!gasAlert && !flameOn && !doorOpen && !garageOpen) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("T:");
    isnan(temp) ? lcd.print("Err") : (lcd.print(temp, 1), lcd.print("C"));
    lcd.print(" S:");
    lcd.print(gasAlert ? "!" : "OK");
    lcd.setCursor(0, 1);
    lcd.print("Fan:");
    lcd.print(fanOn  ? "ON " : "OFF");
    lcd.print(" Pump:");
    lcd.print(pumpOn ? "ON" : "OFF");
  }

  // ── 10. Send JSON to ESP32 ────────────────────────────────
  if (millis() - lastPacketTime >= PACKET_MS) {
    sendPacket(smokeVal, gasAlert, temp, hum,
               ldrVal, soilVal, flameOn, fanOn,
               pumpOn, doorOpen, garageOpen, dist);
    lastPacketTime = millis();
  }

  delay(50);
}
