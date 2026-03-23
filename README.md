# 🏠 Smart Home System — V6

A dual-microcontroller IoT smart home system built with **Arduino Uno** and **ESP32**.  
The Arduino handles all sensors and actuators, while the ESP32 acts as a full security controller with remote monitoring via **Blynk IoT**.

---

## 📐 System Architecture

```
┌─────────────────────────────────┐        ┌──────────────────────────────────┐
│        Arduino Uno              │        │            ESP32                 │
│    (Sensors & Actuators)        │        │      (Security & IoT)            │
│                                 │        │                                  │
│  • Smoke sensor (MQ2)           │        │  • Keypad 4×4                    │
│  • Flame sensor                 │◄──────►│  • Fingerprint R307              │
│  • DHT11 (Temp + Humidity)      │  UART  │  • RFID RC522                    │
│  • LDR (Light)                  │  9600  │  • Password logic                │
│  • Soil moisture sensor         │  baud  │  • Blynk IoT dashboard           │
│  • IR sensor                    │        │  • Wi-Fi connectivity            │
│  • Ultrasonic HC-SR04           │        │                                  │
│  • Door servo                   │        └──────────────────────────────────┘
│  • Garage servo                 │                        │
│  • Fan relay                    │                        │ Wi-Fi
│  • Water pump relay             │                        ▼
│  • Green / Red LED              │               ┌────────────────┐
│  • Buzzer                       │               │  Blynk Cloud   │
│  • LCD I2C 16×2                 │               │  Mobile App    │
└─────────────────────────────────┘               └────────────────┘
```

---

## ✨ Features

### 🔒 Security (ESP32)
| Method | Description |
|--------|-------------|
| Keypad password | 4-digit code — `#` confirm, `*` clear |
| Fingerprint R307 | Optical fingerprint sensor — up to 162 templates |
| RFID RC522 | Card / tag authentication |
| Blynk remote | Open door from anywhere via app |
| Lockout protection | 3 wrong attempts → 30-second lockout |

### 🌡️ Sensors (Arduino Uno)
| Sensor | Function |
|--------|----------|
| MQ2 smoke | Gas / smoke detection with alert |
| Flame sensor | Fire detection with alarm |
| DHT11 | Temperature + humidity monitoring |
| LDR | Ambient light measurement |
| Soil moisture | Auto water pump control |
| IR sensor | Garage auto-open trigger |
| Ultrasonic HC-SR04 | Distance measurement |

### ⚙️ Actuators (Arduino Uno)
| Actuator | Trigger |
|----------|---------|
| Door servo | Fingerprint / password / RFID / Blynk |
| Garage servo | IR sensor detection / Blynk |
| Fan relay | Auto above 28°C or manual via Blynk |
| Water pump relay | Auto when soil is dry or manual via Blynk |
| Green LED | Access granted indicator (3 seconds) |
| Red LED | Alert indicator (smoke / flame / denied) |
| Buzzer | Audio feedback for all events |
| LCD 16×2 | Local status display |

---

## 🔌 Pin Map

### Arduino Uno

| Pin | Component | Notes |
|-----|-----------|-------|
| `D0` (RX) | ← ESP32 TX | Commands in |
| `D1` (TX) | → ESP32 RX | JSON data out |
| `D2` | DHT11 | Temp + humidity |
| `D3` | Flame sensor | `LOW` = flame |
| `D4` | IR sensor | `LOW` = object detected |
| `D5` | Ultrasonic TRIG | |
| `D6` | Ultrasonic ECHO | |
| `D7` | Fan relay | `HIGH` = ON |
| `D8` | Water pump relay | `HIGH` = ON |
| `D9` | Door servo | PWM |
| `D10` | Garage servo | PWM |
| `D11` | Green LED | Access granted |
| `D12` | Red LED | Alert |
| `D13` | Buzzer | |
| `A0` | Smoke MQ2 | Analog |
| `A1` | LDR | Analog |
| `A2` | Soil moisture | Analog |
| `A4` | LCD SDA | I2C (fixed) |
| `A5` | LCD SCL | I2C (fixed) |

### ESP32

| Pin(s) | Component | Protocol |
|--------|-----------|----------|
| `GPIO13,12,14,27` | Keypad rows 1–4 | Digital |
| `GPIO26,25,33,32` | Keypad cols 1–4 | Digital |
| `GPIO16` (RX2) | Fingerprint R307 TX | UART2 |
| `GPIO17` (TX2) | Fingerprint R307 RX | UART2 |
| `GPIO5` (SS) | RFID RC522 | SPI |
| `GPIO18` (SCK) | RFID RC522 | SPI |
| `GPIO23` (MOSI) | RFID RC522 | SPI |
| `GPIO19` (MISO) | RFID RC522 | SPI |
| `GPIO4` (RST) | RFID RC522 | SPI |
| `GPIO1` (TX0) | → Arduino Uno RX | UART0 |
| `GPIO3` (RX0) | ← Arduino Uno TX | UART0 |

---

## ⚡ UART Wiring (Voltage Divider)

Arduino Uno outputs **5V** on TX. ESP32 GPIO tolerates only **3.3V**.  
A voltage divider is required on **one wire only** (Uno TX → ESP32 RX):

```
Arduino D1 (TX) ──[ 1kΩ ]──┬── ESP32 GPIO3 (RX0)
                            │
                          [ 2kΩ ]
                            │
                           GND

ESP32 GPIO1 (TX0) ──────────── Arduino D0 (RX)   ← direct, no divider needed
```

> ⚠️ **Always connect GND between both boards.**

---

## 📲 Blynk Virtual Pin Map

| V-Pin | Widget | Data |
|-------|--------|------|
| `V0` | Gauge | Smoke raw value |
| `V1` | LED (red) | Gas alert |
| `V2` | Gauge + SuperChart | Temperature °C |
| `V3` | Gauge | Humidity % |
| `V4` | Gauge | LDR raw value |
| `V5` | Gauge | Soil moisture raw |
| `V6` | LED (orange) | Flame detected |
| `V7` | LED (blue) | Fan state |
| `V8` | LED (blue) | Pump state |
| `V9` | LED (green) | Door open/closed |
| `V10` | LED (green) | Garage open/closed |
| `V11` | Label | Distance (cm) |
| `V12` | Switch | Fan manual override |
| `V13` | Switch | Pump manual override |
| `V14` | Button (momentary) | Open door remotely |
| `V15` | Button (momentary) | Open garage remotely |
| `V16` | Label | Wrong attempts count |
| `V17` | Terminal | Live event log |

---

## 🚀 Getting Started

### 1. Install Libraries

**Arduino IDE (for both boards):**

| Library | Install via |
|---------|------------|
| `DHT sensor library` | Library Manager — Adafruit |
| `LiquidCrystal I2C` | Library Manager — Frank de Brabander |
| `Adafruit Fingerprint Sensor Library` | Library Manager — Adafruit |
| `Keypad` | Library Manager — Mark Stanley |
| `MFRC522` | Library Manager — GithubCommunity |
| `Blynk` ≥ 1.3.2 | Library Manager — Volodymyr Shymanskyy |
| `ArduinoJson` ≥ 7.x | Library Manager — Benoit Blanchon |

### 2. Configure ESP32 Code

Open `ESP32_V6_Security.ino` and fill in:

```cpp
#define BLYNK_TEMPLATE_ID   "TMPLxxxxxx"   // from Blynk console
#define BLYNK_TEMPLATE_NAME "SmartHomeV6"
#define BLYNK_AUTH_TOKEN    "YourTokenHere"

#define WIFI_SSID           "YourWiFiName"
#define WIFI_PASSWORD       "YourWiFiPassword"

const String DOOR_PASSWORD = "1234";       // change this!
```

### 3. Find Your RFID Card UID

1. Upload `ESP32_V6_Security.ino` to ESP32
2. Open **Serial Monitor** at `115200` baud
3. Tap your card on the RFID reader
4. Copy the printed UID (e.g. `A1B2C3D4`) into the code:

```cpp
const String allowedUIDs[] = {
  "A1B2C3D4",   // your card UID here
};
```

### 4. Enroll Fingerprints

1. Open **File → Examples → Adafruit Fingerprint Sensor Library → enroll**
2. Upload that example to the ESP32 (connected to R307 on GPIO16/17)
3. Follow Serial Monitor instructions to register finger IDs 1, 2, 3...
4. Re-upload `ESP32_V6_Security.ino`

### 5. Set Up Blynk App

1. Download **Blynk IoT** app (Android / iOS)
2. Create account → **New Template** → Device: ESP32 → Connection: Wi-Fi
3. Create a **New Device** → copy the Auth Token
4. Add widgets and assign them to virtual pins `V0`–`V17` as listed above
5. Create **Automation Events**: `gas_alert`, `flame_alert`, `access_granted`, `lockout_alert`, `door_event`, `garage_event`

### 6. Upload Code

```
1. Upload Arduino_Uno_V6.ino   → Arduino Uno
2. Upload ESP32_V6_Security.ino → ESP32
3. Connect both boards via UART with the voltage divider
4. Power both boards
```

---

## 🔄 UART Protocol

### Arduino Uno → ESP32 (JSON every ~900 ms)

```json
{
  "smoke": 320,
  "gas": 0,
  "temp": 27.5,
  "hum": 60.0,
  "ldr": 512,
  "soil": 380,
  "flame": 0,
  "fan": 1,
  "pump": 0,
  "door": 0,
  "garage": 0,
  "dist": 45
}
```

### ESP32 → Arduino Uno (Commands)

| Command | Action |
|---------|--------|
| `CMD:unlock` | Open door, green LED, 2 beeps |
| `CMD:deny` | Red LED, 3 long beeps |
| `CMD:lockout` | Red LED flash, 5 beeps, 30s lock |
| `CMD:fan:1` | Fan ON (Blynk override) |
| `CMD:fan:0` | Fan OFF (Blynk override) |
| `CMD:fan:auto` | Fan returns to auto temp control |
| `CMD:pump:1` | Pump ON (Blynk override) |
| `CMD:pump:0` | Pump OFF (Blynk override) |
| `CMD:pump:auto` | Pump returns to auto soil control |
| `CMD:door:open` | Open door (Blynk remote) |
| `CMD:garage:open` | Open garage (Blynk remote) |

---

## 📁 File Structure

```
smart-home/
├── Arduino_Uno_V6.ino          # Arduino Uno — sensors & actuators
├── ESP32_V6_Security.ino       # ESP32 — security & Blynk IoT
└── README.md                   # This file
```

---

## 🛠️ Hardware List

| Component | Qty | Notes |
|-----------|-----|-------|
| Arduino Uno | 1 | R3 or compatible |
| ESP32 DevKit | 1 | 30-pin or 38-pin |
| Fingerprint R307 | 1 | UART, 57600 baud |
| RFID RC522 | 1 | SPI, 3.3V |
| Keypad 4×4 | 1 | Membrane type |
| MQ2 smoke sensor | 1 | Analog output |
| DHT11 | 1 | Temp + humidity |
| Flame sensor | 1 | Digital output |
| IR sensor | 1 | Digital output |
| LDR module | 1 | Analog output |
| Soil moisture sensor | 1 | Analog output |
| Ultrasonic HC-SR04 | 1 | 5V |
| SG90 servo × 2 | 2 | Door + Garage |
| 5V relay module × 2 | 2 | Fan + Pump |
| LCD 16×2 I2C | 1 | I2C addr 0x27 |
| Green LED | 1 | + 220Ω resistor |
| Red LED | 1 | + 220Ω resistor |
| Buzzer (active) | 1 | 5V |
| Resistors | 2 | 1kΩ + 2kΩ (voltage divider) |

---

## 📋 Default Settings

| Setting | Default | Where to change |
|---------|---------|----------------|
| Door password | `1234` | `DOOR_PASSWORD` in ESP32 code |
| Fan auto-on temp | `28.0°C` | `TEMP_FAN_ON` in Uno code |
| Soil dry threshold | `400` (analog) | `SOIL_DRY_VAL` in Uno code |
| Smoke alert threshold | `500` (analog) | `SMOKE_THRESHOLD` in Uno code |
| Door open duration | `5 seconds` | `DOOR_OPEN_MS` in Uno code |
| Garage open duration | `6 seconds` | `GARAGE_OPEN_MS` in Uno code |
| Wrong attempts before lockout | `3` | `MAX_ATTEMPTS` in ESP32 code |
| Lockout duration | `30 seconds` | `LOCKOUT_MS` in ESP32 code |

---

## 📄 License

MIT License — free to use, modify, and distribute.
