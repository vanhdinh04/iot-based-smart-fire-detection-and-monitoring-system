// Blynk configuration
#include "secrets.h"

#define BLYNK_PRINT Serial
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

// Wi-Fi configuration
char ssid[] = WIFI_SSID;
char pass[] = WIFI_PASSWORD;
// HiveMQ Cloud MQTT configuration
const char* mqtt_server = MQTT_SERVER;
const int   mqtt_port   = MQTT_PORT;
const char* mqtt_user = MQTT_USERNAME;
const char* mqtt_pass = MQTT_PASSWORD;
WiFiClientSecure espClient;
PubSubClient mqttClient(espClient);

// OLED configuration
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
#define SCREEN_ADDRESS 0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
bool oledOK = false;

// DHT22 configuration
#define DHTPIN  4
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// GPIO assignments
#define MQ2_PIN       34 // MQ-2 gas sensor 
#define FLAME_PIN     35 // Flame sensor  
#define LED_ALARM_PIN 25 // Red alarm LED
#define BUZZER_PIN    26 // Fire alarm buzzer
#define LED_WIFI_PIN  27 // Wi-Fi status LED

// Fire detection parameters
// Temperature thresholds (°C)
#define TEMP_WARN_L   35.0
#define TEMP_WARN_H   45.0
#define TEMP_DANGER   55.0

// Gas thresholds (ppm)
#define GAS_WARN_L    2000
#define GAS_DANGER    5000

// Flame intensity thresholds (0-100)
#define FLAME_WARN_L  20
#define FLAME_WARN_H  50
#define FLAME_DANGER  75

// Risk score (0-9)
#define SCORE_WARNING 3        // >= 3: preliminary warning
#define SCORE_FIRE    5        // >= 5: enter FIRE state immediately
#define CONFIRM_TIME  10000UL  // Confirm warning for 10 seconds before entering FIRE

// Three-state fire state machine
enum FireState { STATE_NORMAL = 0, STATE_WARNING = 1, STATE_FIRE = 2 };
FireState currentState = STATE_NORMAL;
unsigned long warningStart = 0;
bool alertSent = false;

// Sensor data
float temperature = 0, humidity = 0;
int   gasPPM      = 0;     // Estimated gas concentration (ppm)
int   flameLevel  = 0;     // Flame intensity (0-100)
int   fireScore   = 0;     // Risk score (0-9)

// Buzzer control
bool manualBuzzerState = false;

BlynkTimer timer;

// Map MQ-2 ADC readings (0-4095) to an estimated 0-10000 ppm
int convertGasToPPM(int adcValue) {
  int ppm = map(adcValue, 0, 4095, 0, 10000);
  if (ppm < 0) ppm = 0;
  if (ppm > 10000) ppm = 10000;
  return ppm;
}

// Map flame sensor ADC readings (0-4095) to intensity 0-100
int convertFlameToLevel(int adcValue) {
  int level = map(adcValue, 0, 4095, 100, 0);
  if (level < 0) level = 0;
  if (level > 100) level = 100;
  return level;
}

// Risk score calculation (0-9)
void calculateRiskScore() {
  fireScore = 0;
  // Temperature
  if      (temperature > TEMP_DANGER) fireScore += 3;
  else if (temperature > TEMP_WARN_H) fireScore += 2;
  else if (temperature > TEMP_WARN_L) fireScore += 1;
  // Gas
  if      (gasPPM > GAS_DANGER) fireScore += 3;
  else if (gasPPM > GAS_WARN_L) fireScore += 1;
  // Flame intensity
  if      (flameLevel > FLAME_DANGER) fireScore += 3;
  else if (flameLevel > FLAME_WARN_H) fireScore += 2;
  else if (flameLevel > FLAME_WARN_L) fireScore += 1;
}

// Three-state fire state machine
void updateFireState() {
  switch (currentState) {
    case STATE_NORMAL:
      if (fireScore >= SCORE_FIRE) {
        currentState = STATE_FIRE;
        alertSent = false;
      } else if (fireScore >= SCORE_WARNING) {
        currentState = STATE_WARNING;
        warningStart = millis();
      }
      break;

    case STATE_WARNING:
      if (fireScore < SCORE_WARNING) {
        currentState = STATE_NORMAL;
      } else if (fireScore >= SCORE_FIRE) {
        currentState = STATE_FIRE;
        alertSent = false;
      } else if (millis() - warningStart >= CONFIRM_TIME) {
        currentState = STATE_FIRE;
        alertSent = false;
      }
      break;

    case STATE_FIRE:
      break;
  }
}

// Buzzer control
void updateBuzzer() {
  bool shouldBeep = (currentState == STATE_FIRE) || manualBuzzerState;
  digitalWrite(BUZZER_PIN, shouldBeep ? HIGH : LOW);
}

// MQTT
void setup_mqtt() {
  espClient.setInsecure();
  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setKeepAlive(60);
}

void reconnect_mqtt() {
  if (!mqttClient.connected()) {
    String clientId = "ESP32_FireAlarm_";
    clientId += String(random(0xffff), HEX);
    if (mqttClient.connect(clientId.c_str(), mqtt_user, mqtt_pass)) {
      Serial.println("MQTT connected!");
    } else {
      Serial.print("MQTT error, rc=");
      Serial.println(mqttClient.state());
    }
  }
}

void sendDataToMQTT() {
  if (!mqttClient.connected()) return;
  mqttClient.publish("hust/fire/temp",  String(temperature).c_str());
  mqttClient.publish("hust/fire/humi",  String(humidity).c_str());
  mqttClient.publish("hust/fire/gas",   String(gasPPM).c_str());
  mqttClient.publish("hust/fire/flame", String(flameLevel).c_str());
  mqttClient.publish("hust/fire/score", String(fireScore).c_str());

  if (currentState == STATE_FIRE) {
    if (!alertSent) {
      alertSent = true;
      mqttClient.publish("hust/fire/alarm", "ALARM_TRIGGERED", true);
    }
  } else {
    mqttClient.publish("hust/fire/alarm", "SAFE", true);
  }
}

// Blynk callbacks
BLYNK_WRITE(V4) {   // Manual buzzer switch
  manualBuzzerState = param.asInt();
}

BLYNK_WRITE(V5) {   // System reset button
  if (param.asInt() == 1) {
    currentState = STATE_NORMAL;
    alertSent = false;
    fireScore = 0;
    digitalWrite(LED_ALARM_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
    if (mqttClient.connected())
      mqttClient.publish("hust/fire/alarm", "SAFE", true);
    Serial.println("System reset!");
  }
}

void sendDataToBlynk() {
  Blynk.virtualWrite(V0, temperature);
  Blynk.virtualWrite(V1, humidity);
  Blynk.virtualWrite(V2, gasPPM);
  Blynk.virtualWrite(V3, flameLevel);
  Blynk.virtualWrite(V6, fireScore);
  Blynk.virtualWrite(V7, (int)currentState);
}

// Wi-Fi status LED
void checkWiFiStatus() {
  if (WiFi.status() == WL_CONNECTED) {
    digitalWrite(LED_WIFI_PIN, HIGH);
  } else {
    digitalWrite(LED_WIFI_PIN, !digitalRead(LED_WIFI_PIN));
  }
}

// OLED display
void updateOLED() {
  if (!oledOK) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  if (currentState == STATE_FIRE) {
    if ((millis() / 400) % 2 == 0) {
      display.setCursor(10, 5);
      display.println(F("!!! FIRE ALERT !!!"));
      display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
    }
    display.setCursor(5, 25);
    display.print(F("Temp: ")); display.print(temperature, 1); display.println(F(" C"));
    display.setCursor(5, 37);
    display.print(F("Gas: ")); display.print(gasPPM); display.println(F(" ppm"));
    display.setCursor(5, 49);
    display.print(F("Risk score: ")); display.print(fireScore); display.println(F("/9"));
  } else {
    display.setCursor(0, 0);
    display.println(F("ENVIRONMENT DATA"));
    display.drawLine(0, 10, 128, 10, SSD1306_WHITE);
    display.setCursor(0, 14);
    display.print(F("Temp: ")); display.print(temperature, 1); display.println(F(" C"));
    display.print(F("Humidity: ")); display.print(humidity, 1); display.println(F(" %"));
    display.print(F("Gas: ")); display.print(gasPPM); display.println(F(" ppm"));
    display.print(F("Flame: ")); display.print(flameLevel); display.println(F("/100"));

    display.setCursor(0, 56);
    if (currentState == STATE_WARNING) {
      unsigned long remainingSeconds = (CONFIRM_TIME - (millis() - warningStart)) / 1000;
      display.print(F("WARNING: "));
      display.print(remainingSeconds); display.print(F("s"));
    } else {
      display.print(F("State: NORMAL"));
    }
  }
  display.display();
}

// Read sensors every 2 seconds
void sensorRoutine() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h)) humidity = h;
  if (!isnan(t)) temperature = t;

  int gasADC   = analogRead(MQ2_PIN);
  int flameADC = analogRead(FLAME_PIN);
  gasPPM     = convertGasToPPM(gasADC);
  flameLevel = convertFlameToLevel(flameADC);

  calculateRiskScore();
  updateFireState();

  if (currentState == STATE_FIRE) {
    digitalWrite(LED_ALARM_PIN, HIGH);
    Blynk.logEvent("fire_alert", "Fire detected! High risk score.");
  } else if (currentState == STATE_WARNING) {
    digitalWrite(LED_ALARM_PIN, !digitalRead(LED_ALARM_PIN));
  } else {
    digitalWrite(LED_ALARM_PIN, LOW);
  }

  sendDataToBlynk();
  sendDataToMQTT();

  Serial.printf("T=%.1fC H=%.1f%% Gas=%dppm Flame=%d/100 Score=%d/9 State=%d\n",
                temperature, humidity, gasPPM, flameLevel, fireScore, currentState);
}

// Setup
void setup() {
  Serial.begin(115200);

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_ALARM_PIN, OUTPUT);
  pinMode(LED_WIFI_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_ALARM_PIN, LOW);
  digitalWrite(LED_WIFI_PIN, LOW);

  dht.begin();

  if (display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    oledOK = true;
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(10, 25);
    display.println(F("FIRE DETECTION SYSTEM"));
    display.setCursor(10, 40);
    display.println(F("Connecting to Wi-Fi..."));
    display.display();
  } else {
    Serial.println(F("OLED initialization failed; running without display"));
  }

  Serial.print(F("Connecting to Wi-Fi"));
  WiFi.begin(ssid, pass);
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    digitalWrite(LED_WIFI_PIN, !digitalRead(LED_WIFI_PIN));
    Serial.print(F("."));
  }
  digitalWrite(LED_WIFI_PIN, HIGH);
  Serial.println(F("\nWi-Fi connected!"));

  setup_mqtt();
  Blynk.config(BLYNK_AUTH_TOKEN);
  Blynk.connect();

  timer.setInterval(2000L, sensorRoutine);
  timer.setInterval(1000L, updateOLED);
  timer.setInterval(500L,  checkWiFiStatus);
}

// Main loop
void loop() {
  Blynk.run();
  timer.run();

  if (!mqttClient.connected()) reconnect_mqtt();
  mqttClient.loop();

  updateBuzzer();
}
