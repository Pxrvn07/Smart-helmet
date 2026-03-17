/*
  Smart Helmet - TRANSMITTER (Helmet Side)
  =========================================
  Pin Map:
  A0  -> MQ-3 Alcohol Sensor
  A1  -> IR Sensor (Wear Detection)
  A2  -> IR Sensor (Sleep Detection)
  D7  -> Passive Buzzer + LED (1KΩ resistor)
  D12 -> RF Transmitter DATA

  Libraries:
  - RadioHead (RH_ASK): https://www.airspayce.com/mikem/arduino/RadioHead/
  - SPI (built-in)
*/

#include <RH_ASK.h>
#include <SPI.h>

#define DEBUG_MODE 1  // Set 0 to disable serial prints

// ── Pins ──────────────────────────────────────────
const int alcoholSensorPin = A0;
const int wearSensorPin    = A1;
const int sleepSensorPin   = A2;
const int buzzerPin        = 7;

// ── Drowsiness Settings ────────────────────────────
const int           drowsinessThreshold  = 5;      // Signals needed within window
const unsigned long drowsinessTimeWindow = 10000;  // 10 second window
const unsigned long resetTime            = 5000;   // Reset after 5s of no signals

unsigned long sleepTimestamps[5]     = {0};
int           sleepIndex             = 0;
bool          isDrowsy               = false;
unsigned long lastSleepDetectionTime = 0;

// ── RF ─────────────────────────────────────────────
RH_ASK        rf_driver;
unsigned long lastSendTime           = 0;
const unsigned long sendInterval     = 50;  // Send every 50ms

// ── Buzzer ─────────────────────────────────────────
void buzzerOn()  { tone(buzzerPin, 2000); }   // 2000Hz passive buzzer
void buzzerOff() { noTone(buzzerPin); }

// ──────────────────────────────────────────────────
void setup() {
#if DEBUG_MODE
  Serial.begin(9600);
  Serial.println("========================");
  Serial.println("SMART HELMET - HELMET TX");
  Serial.println("Passive Buzzer @ 2000Hz");
  Serial.println("========================");
#endif

  rf_driver.init();

  // INPUT_PULLUP prevents floating pin false readings
  pinMode(wearSensorPin,    INPUT_PULLUP);
  pinMode(alcoholSensorPin, INPUT_PULLUP);
  pinMode(sleepSensorPin,   INPUT_PULLUP);
  pinMode(buzzerPin,        OUTPUT);
  buzzerOff();

#if DEBUG_MODE
  Serial.println("Helmet TX Ready...");
#endif
}

// ──────────────────────────────────────────────────
void loop() {
  unsigned long currentMillis = millis();

  // IR sensors are active LOW so invert with !
  int alcoholLevel = !digitalRead(alcoholSensorPin);
  int sleepSignal  = !digitalRead(sleepSensorPin);
  int helmetStatus = !digitalRead(wearSensorPin);

  // ── Drowsiness Time-Window Logic ──────────────────
  if (sleepSignal) {
    lastSleepDetectionTime      = currentMillis;
    sleepTimestamps[sleepIndex] = currentMillis;
    sleepIndex = (sleepIndex + 1) % drowsinessThreshold;

    int count = 0;
    for (int i = 0; i < drowsinessThreshold; i++) {
      if (currentMillis - sleepTimestamps[i] <= drowsinessTimeWindow) {
        count++;
      }
    }
    isDrowsy = (count >= drowsinessThreshold);
  }

  // Reset if no sleep signal for resetTime
  if (currentMillis - lastSleepDetectionTime > resetTime) {
    isDrowsy = false;
  }

  // ── Buzzer Alert ───────────────────────────────────
  if (isDrowsy) {
    buzzerOn();
  } else {
    buzzerOff();
  }

#if DEBUG_MODE
  Serial.print("Helmet: ");     Serial.print(helmetStatus);
  Serial.print(" | Alcohol: "); Serial.print(alcoholLevel);
  Serial.print(" | Drowsy: ");  Serial.println(isDrowsy ? "YES" : "NO");
#endif

  // ── RF Transmission ────────────────────────────────
  // Format: "helmetStatus,alcoholLevel,drowsy"
  // Example: "1,0,0" = helmet worn, no alcohol, not drowsy
  if (currentMillis - lastSendTime >= sendInterval) {
    lastSendTime = currentMillis;

    String data = String(helmetStatus) + "," +
                  String(alcoholLevel) + "," +
                  String(isDrowsy ? 1 : 0);

    char msg[data.length() + 1];
    data.toCharArray(msg, data.length() + 1);

    rf_driver.send((uint8_t *)msg, strlen(msg));
    rf_driver.waitPacketSent();
  }

  delay(10);
}
