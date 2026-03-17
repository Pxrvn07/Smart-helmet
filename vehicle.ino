/*
  Smart Helmet - RECEIVER (Vehicle Side)
  ========================================
  Pin Map:
  D4  -> L298N IN1 (Motor control)
  D5  -> Passive Buzzer
  D11 -> RF Receiver DATA
  A4  -> LCD SDA (I2C)
  A5  -> LCD SCL (I2C)

  L298N Motor Driver:
  ENA -> Jumper ON
  IN1 -> Arduino Pin 4
  IN2 -> GND
  VCC -> External PSU (+)
  GND -> PSU(-) + Arduino GND

  IMPORTANT:
  Always use external PSU for motor.
  Never power motor from Arduino 5V pin.

  Libraries:
  - RadioHead (RH_ASK): https://www.airspayce.com/mikem/arduino/RadioHead/
  - LiquidCrystal_I2C: Search in Arduino Library Manager
  - Wire (built-in)
  - SPI (built-in)
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <RH_ASK.h>
#include <SPI.h>

// Change 0x27 to 0x3F if LCD stays blank
LiquidCrystal_I2C lcd(0x27, 16, 2);
RH_ASK rf_driver;

const int motorPin  = 4;  // L298N IN1
const int buzzerPin = 5;

int  helmetStatus = 0;
int  alcoholLevel = 0;
int  sleepStatus  = 0;
bool engineState  = false;

bool          firstSignalReceived = false;  // Prevents false theft alert on boot
bool          isOffline           = false;  // Tracks offline state
unsigned long lastReceivedTime    = 0;
const unsigned long timeout       = 10000;  // 10 seconds before theft alert

int           page               = 0;
int           lastPage           = -1;
unsigned long lastPageSwitch     = 0;
const unsigned long pageInterval = 3000;  // Switch LCD page every 3 seconds

// ── Buzzer ─────────────────────────────────────────
void buzzerOn()  { tone(buzzerPin, 2000); }  // 2000Hz passive buzzer
void buzzerOff() { noTone(buzzerPin); }

// ── Engine Control ─────────────────────────────────
// Single function controls motor — prevents conflicts
void setEngine(bool state) {
  engineState = state;
  digitalWrite(motorPin, state ? HIGH : LOW);
  Serial.print("Engine: ");
  Serial.println(state ? "ON" : "OFF");
}

// ──────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println("=========================");
  Serial.println("SMART HELMET - VEHICLE RX");
  Serial.println("Motor Driver Version");
  Serial.println("Passive Buzzer @ 2000Hz");
  Serial.println("=========================");

  rf_driver.init();

  pinMode(motorPin,  OUTPUT);
  pinMode(buzzerPin, OUTPUT);

  // Motor OFF on boot
  digitalWrite(motorPin, LOW);
  buzzerOff();

  // LCD init — use lcd.begin(16,2) if this gives error
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Smart Helmet");
  lcd.setCursor(0, 1);
  lcd.print("Engine: OFF");
  delay(1500);
  lcd.clear();

  Serial.println("Engine OFF - Waiting for helmet...");
}

// ──────────────────────────────────────────────────
void loop() {
  uint8_t buf[20];
  uint8_t buflen = sizeof(buf);

  // ── RF Receive ────────────────────────────────────
  if (rf_driver.recv(buf, &buflen)) {
    buf[buflen] = '\0';  // Null terminate safely
    String str_out = String((char*)buf);

    lastReceivedTime    = millis();
    firstSignalReceived = true;

    // Recover from offline state
    if (isOffline) {
      isOffline = false;
      buzzerOff();
      page = 0;
      lastPage = -1;
      lcd.clear();
      Serial.println("Signal recovered - back online!");
    }

    // Split "1,0,0" by commas
    int comma1 = str_out.indexOf(',');
    int comma2 = str_out.lastIndexOf(',');

    if (comma1 > 0 && comma2 > comma1) {
      helmetStatus = str_out.substring(0, comma1).toInt();
      alcoholLevel = str_out.substring(comma1 + 1, comma2).toInt();
      sleepStatus  = str_out.substring(comma2 + 1).toInt();

      // Engine ON only if helmet worn AND no alcohol
      if (helmetStatus == 1 && alcoholLevel == 0) {
        setEngine(true);
      } else {
        setEngine(false);
      }

      // Buzzer on alcohol or drowsiness
      if (sleepStatus || alcoholLevel) {
        buzzerOn();
      } else {
        buzzerOff();
      }

      Serial.print("Helmet: ");   Serial.print(helmetStatus);
      Serial.print(" Alcohol: "); Serial.print(alcoholLevel);
      Serial.print(" Sleep: ");   Serial.print(sleepStatus);
      Serial.print(" Engine: ");  Serial.println(engineState ? "ON" : "OFF");
    }
  }

  // ── Theft Detection ───────────────────────────────
  // Only triggers AFTER first signal received
  if (firstSignalReceived && millis() - lastReceivedTime > timeout) {
    if (!isOffline) {
      isOffline = true;
      setEngine(false);
      buzzerOn();
      lcd.clear();
      Serial.println("NO SIGNAL - THEFT ALERT!");
    }

    lcd.setCursor(0, 0);
    lcd.print("!! ALERT !!     ");
    lcd.setCursor(0, 1);
    lcd.print("Engine: OFF     ");
    return;
  }

  // ── LCD Page Switch every 3 seconds ──────────────
  if (millis() - lastPageSwitch > pageInterval) {
    lastPageSwitch = millis();
    page = (page + 1) % 2;  // Toggles 0 → 1 → 0
  }

  if (page != lastPage) {
    lcd.clear();
    lastPage = page;
  }

  // ── LCD Display ───────────────────────────────────
  switch (page) {
    case 0:  // Page 1: Helmet + Alcohol
      lcd.setCursor(0, 0);
      lcd.print("Helmet: ");
      lcd.print(helmetStatus ? "YES " : "NO  ");
      lcd.setCursor(0, 1);
      lcd.print("Alcohol:");
      lcd.print(alcoholLevel ? "YES " : "NO  ");
      break;

    case 1:  // Page 2: Drowsy + Engine
      lcd.setCursor(0, 0);
      lcd.print("Drowsy: ");
      lcd.print(sleepStatus ? "YES " : "NO  ");
      lcd.setCursor(0, 1);
      lcd.print("Engine: ");
      lcd.print(engineState ? "ON  " : "OFF ");
      break;
  }
}
