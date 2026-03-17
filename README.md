# 🪖 Smart Helmet using Arduino & RF Communication

![Arduino](https://img.shields.io/badge/Arduino-UNO-blue?logo=arduino)
![RF](https://img.shields.io/badge/RF-433MHz-green)
![License](https://img.shields.io/badge/License-MIT-yellow)
![Status](https://img.shields.io/badge/Status-Working-brightgreen)

An Arduino-based Smart Helmet system with two-way RF communication between helmet and vehicle. Prevents vehicle ignition without helmet, detects alcohol/drowsiness, and alerts on theft.

> **Reference Project:** [Smart Helmet using Arduino - Circuit Digest](https://circuitdigest.com/microcontroller-projects/smart-helmet-using-arduino)

---

## 📋 Table of Contents

- [Features](#features)
- [Hardware Required](#hardware-required)
- [Circuit Connections](#circuit-connections)
- [Libraries Required](#libraries-required)
- [How It Works](#how-it-works)
- [Code Explanation](#code-explanation)
- [Known Issues & Fixes](#known-issues--fixes)
- [Demo](#demo)
- [License](#license)

---

## ✨ Features

| Feature | Description |
|---|---|
| 🪖 Wear Detection | Engine only starts when helmet is worn |
| 🍺 Alcohol Detection | Engine blocked if alcohol detected |
| 😴 Drowsiness Detection | Time-window logic — buzzer alert on helmet and vehicle |
| 🔒 Theft Detection | Alarm triggers if helmet goes out of RF range |

---

## 🛒 Hardware Required

### Helmet Side (Transmitter)
| Component | Quantity |
|---|---|
| Arduino UNO | 1 |
| 433MHz RF Transmitter Module | 1 |
| IR Sensor Module | 2 (wear + sleep detection) |
| MQ-3 Alcohol Sensor | 1 |
| Passive Buzzer | 1 |
| LED | 1 |
| 1KΩ Resistor | 1 |
| 17cm Antenna Wire (soldered) | 1 |
| Jumper Wires | As required |

### Vehicle Side (Receiver)
| Component | Quantity |
|---|---|
| Arduino UNO | 1 |
| 433MHz RF Receiver Module | 1 |
| 16x2 LCD with I2C Module | 1 |
| L298N Motor Driver | 1 |
| BO Motor (demo engine) | 1 |
| Passive Buzzer | 1 |
| 17cm Antenna Wire (soldered) | 1 |
| External 5V PSU (for motor) | 1 |
| Jumper Wires | As required |

---

## 🔌 Circuit Connections

### Helmet Side (Transmitter)

| Component | Arduino Pin |
|---|---|
| MQ-3 Alcohol Sensor OUT | A0 |
| IR Sensor 1 OUT (Wear) | A1 |
| IR Sensor 2 OUT (Sleep) | A2 |
| Passive Buzzer (+) | D7 |
| RF Transmitter DATA | D12 |
| All VCC | 5V |
| All GND | GND |

### Vehicle Side (Receiver)

| Component | Arduino Pin |
|---|---|
| RF Receiver DATA | D11 |
| L298N IN1 (Motor) | D4 |
| Passive Buzzer (+) | D5 |
| LCD SDA | A4 |
| LCD SCL | A5 |
| All VCC | 5V |
| All GND | GND |

### L298N Motor Driver

| L298N Pin | Connect to |
|---|---|
| VCC | External PSU (+) |
| GND | PSU(-) + Arduino GND |
| ENA | Jumper ON |
| IN1 | Arduino Pin 4 |
| IN2 | GND |
| OUT1 | Motor(+) |
| OUT2 | Motor(-) |

> ⚠️ **IMPORTANT:** Always use external PSU for motor. Never power motor from Arduino 5V pin.

---

## 📚 Libraries Required

Install these from Arduino IDE → Sketch → Include Library → Manage Libraries:

| Library | Purpose | Install |
|---|---|---|
| RadioHead (RH_ASK) | RF 433MHz communication | [Download](https://www.airspayce.com/mikem/arduino/RadioHead/) |
| LiquidCrystal_I2C | I2C LCD display | Search in Library Manager |
| Wire | I2C communication | Built-in |
| SPI | SPI communication | Built-in |

> **Note:** RadioHead must be installed manually as a ZIP file from the link above.

---

## ⚙️ How It Works

```
HELMET                              VEHICLE
──────                              ───────
Read sensors every 50ms             Wait for RF signal
        ↓                                  ↓
Build string "1,0,0"            Receive "helmetStatus,alcohol,drowsy"
        ↓                                  ↓
Send via RF 433MHz ──────────→  Split string by commas
        ↓                                  ↓
Check drowsiness                    Control motor via L298N
        ↓                                  ↓
Buzz if drowsy                      Update LCD display
        ↓                                  ↓
Repeat                              Check 10s timeout → theft alert
```

### Data Format
```
"1,0,0"
 | | |
 | | └── Drowsy   (1=yes, 0=no)
 | └──── Alcohol  (1=yes, 0=no)
 └────── Helmet   (1=worn, 0=not worn)
```

### Engine Logic
```
Helmet worn (1) AND Alcohol not detected (0) → Motor ON
Any other combination                         → Motor OFF
```

### Drowsiness Detection
- Uses a **circular buffer** to store last 5 blink timestamps
- If 5 blinks detected within **10 second window** → drowsy
- Resets automatically after **5 seconds** of no sleep signal
- Ignores normal blinking, only triggers on prolonged eye closure

### Theft Detection
- Starts **10 second countdown** after first RF signal received
- If no signal for 10 seconds → theft alert + motor OFF + buzzer
- Automatically recovers when signal returns

---

## 💡 Code Explanation

### Helmet (Transmitter)

```cpp
// INPUT_PULLUP prevents floating pin false readings
pinMode(wearSensorPin, INPUT_PULLUP);

// IR sensors are active LOW — invert with !
int helmetStatus = !digitalRead(wearSensorPin);

// Circular buffer drowsiness detection
sleepTimestamps[sleepIndex] = currentMillis;
sleepIndex = (sleepIndex + 1) % drowsinessThreshold;

// Send every 50ms
String data = String(helmetStatus) + "," + String(alcoholLevel) + "," + String(isDrowsy ? 1 : 0);
rf_driver.send((uint8_t *)msg, strlen(msg));
```

### Vehicle (Receiver)

```cpp
// firstSignalReceived prevents false theft alert on boot
if (firstSignalReceived && millis() - lastReceivedTime > timeout) {
  // theft alert
}

// setEngine() is the only place relay/motor is controlled
void setEngine(bool state) {
  digitalWrite(motorPin, state ? HIGH : LOW);
}

// millis() used everywhere — never delay() — keeps RF receiving active
if (millis() - lastPageSwitch > pageInterval) {
  page = (page + 1) % 2;
}
```

---

## 🐛 Known Issues & Fixes

| Issue | Cause | Fix |
|---|---|---|
| RF signal drops randomly | Weak ASK module | Solder 17cm antenna wire to ANT pin |
| LCD shows garbage | Motor current spike | Separate PSU for motor |
| False theft alert on boot | Timer starts at 0 | `firstSignalReceived` flag added |
| Relay always ON | Active LOW relay | `digitalWrite(HIGH)` = OFF |
| Drowsiness always YES | Floating sensor pins | `INPUT_PULLUP` on all sensor pins |
| Arduino browns out | All components on 5V pin | Use 7805 regulator for sensors |
| RF modules too close | Signal overpowers receiver | Keep 50cm+ apart |

---

## ⚠️ Important Hardware Notes

1. **Antenna** — Solder exactly **17.3cm wire** to ANT pin on both RF modules. Without this, range is nearly zero.

2. **Motor Power** — Always use **external PSU for motor**. Never connect motor power to Arduino 5V pin. This kills the Arduino.

3. **Relay (if used)** — Always power relay VCC from **external 5V**, not Arduino 5V pin. Two Arduinos were lost learning this lesson.

4. **Arduino VIN** — Accepts **7V to 12V**. Do not use 3S LiPo (12.6V fully charged) — exceeds limit.

5. **RF Modules** — Keep transmitter and receiver **at least 50cm apart** during testing. Too close causes interference.

---

## 📁 Repository Structure

```
Smart-Helmet-Arduino/
│
├── helmet/
│   └── helmet.ino          ← Transmitter code (upload to helmet Arduino)
│
├── vehicle/
│   └── vehicle.ino         ← Receiver code (upload to vehicle Arduino)
│
├── test_codes/
│   ├── rf_ping_helmet.ino  ← RF transmitter test
│   ├── rf_ping_vehicle.ino ← RF receiver test
│   └── vehicle_tester.ino  ← Full component test with serial commands
│
└── README.md
```

---

## 🔧 Serial Monitor Settings

| Arduino | Baud Rate |
|---|---|
| Helmet (Transmitter) | 9600 |
| Vehicle (Receiver) | 115200 |

---

## 📺 Reference

- [Circuit Digest - Smart Helmet using Arduino](https://circuitdigest.com/microcontroller-projects/smart-helmet-using-arduino)
- [RadioHead Library Documentation](https://www.airspayce.com/mikem/arduino/RadioHead/)
- [433MHz RF Module Tutorial](https://mytectutor.com/433mhz-rf-transmitter-and-receiver-modules-with-arduino/)

---

## 📄 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

---

## 🙏 Acknowledgements

- [Circuit Digest](https://circuitdigest.com) for the original project reference
- [RadioHead Library](https://www.airspayce.com/mikem/arduino/RadioHead/) by Mike McCauley

---

> Built with ❤️ and a lot of burnt Arduinos 😄
