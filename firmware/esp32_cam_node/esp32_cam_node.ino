#include <Arduino.h>
#include "secrets.h"
#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ESP_Mail_Client.h>

// ESP32-CAM pin configuration
#define PWDN_GPIO_NUM   32
#define RESET_GPIO_NUM  -1
#define XCLK_GPIO_NUM    0
#define SIOD_GPIO_NUM   26
#define SIOC_GPIO_NUM   27
#define Y9_GPIO_NUM     35
#define Y8_GPIO_NUM     34
#define Y7_GPIO_NUM     39
#define Y6_GPIO_NUM     36
#define Y5_GPIO_NUM     21
#define Y4_GPIO_NUM     19
#define Y3_GPIO_NUM     18
#define Y2_GPIO_NUM      5
#define VSYNC_GPIO_NUM  25
#define HREF_GPIO_NUM   23
#define PCLK_GPIO_NUM   22
#define FLASH_LED_PIN    4

// Wi-Fi configuration
const char* ssid     = WIFI_SSID;
const char* password = WIFI_PASSWORD;
// HiveMQ Cloud configuration
const char* mqtt_server = MQTT_SERVER;
const int   mqtt_port   = MQTT_PORT;
const char* mqtt_user = MQTT_USERNAME;
const char* mqtt_pass = MQTT_PASSWORD;
// Gmail SMTP configuration


// MQTT topics
#define TOPIC_ALERT     "hust/fire/alarm"
#define TOPIC_CAM_ACK   "hust/fire/camera_status"

// Image capture settings
#define CAPTURE_COOLDOWN 30000UL    // 30-second cooldown to prevent repeated emails

// Global objects and state
SMTPSession   smtp;
WiFiClientSecure espClient;
PubSubClient  client(espClient);

bool   emailPending  = false;
bool   cameraReady   = false;
unsigned long lastCaptureTime = 0;       // Cooldown timestamp

// MQTT reconnect non-blocking
unsigned long lastReconnectAttempt = 0;
const unsigned long RECONNECT_INTERVAL = 5000;

// Sensor data received from the ESP32 node
float recvTemp  = 0;
int   recvGas   = 0;
int   recvFlame = 0;
int   recvScore = 0;

// Capture and email one high-quality image
bool captureAndSendImage() {
  Session_Config config;
  config.server.host_name  = SMTP_HOST;
  config.server.port       = SMTP_PORT;
  config.login.email       = AUTHOR_EMAIL;
  config.login.password    = AUTHOR_PASSWORD;
  config.login.user_domain = "";

  SMTP_Message message;
  message.sender.name  = "Fire Alarm Camera";
  message.sender.email = AUTHOR_EMAIL;
  message.subject      = "FIRE ALERT: FIRE DETECTED - SCENE PHOTO";
  message.addRecipient("Administrator", RECIPIENT_EMAIL);

  // HTML email body
  String htmlMsg;
  htmlMsg  = "<div style='font-family:sans-serif'>";
  htmlMsg += "<h2 style='color:red'>FIRE DETECTION SYSTEM</h2>";
  htmlMsg += "<p><b>Sensor readings at detection:</b></p><ul>";
  htmlMsg += "<li>Temperature: " + String(recvTemp, 1) + " &deg;C</li>";
  htmlMsg += "<li>Gas concentration: " + String(recvGas) + " ppm</li>";
  htmlMsg += "<li>Flame intensity: " + String(recvFlame) + "/100</li>";
  htmlMsg += "<li>Risk score: " + String(recvScore) + "/9</li></ul>";
  htmlMsg += "<p>The scene image is attached below.</p>";
  htmlMsg += "<p style='color:red'><b>Emergency services: 114</b></p></div>";
  message.html.content = htmlMsg.c_str();

  // Capture one frame
  digitalWrite(FLASH_LED_PIN, HIGH);
  delay(200);
  camera_fb_t* fb = esp_camera_fb_get();
  delay(50);
  digitalWrite(FLASH_LED_PIN, LOW);

  if (!fb) {
    Serial.println("[CAM] Failed to capture an image.");
    return false;
  }
  Serial.printf("[CAM] Captured image: %d bytes\n", fb->len);

  // Attach the image
  SMTP_Attachment att;
  att.descr.filename = "fire_scene.jpg";
  att.descr.mime     = "image/jpg";
  att.blob.data      = fb->buf;
  att.blob.size      = fb->len;
  att.descr.transfer_encoding = Content_Transfer_Encoding::enc_base64;
  message.addAttachment(att);

  // Connect and send the email
  bool ok = false;
  if (smtp.connect(&config)) {
    if (MailClient.sendMail(&smtp, &message)) {
      ok = true;
      Serial.println("[SMTP] Email sent successfully!");
    } else {
      Serial.println("[SMTP] Send error: " + smtp.errorReason());
    }
  } else {
    Serial.println("[SMTP] SMTP server connection failed.");
  }

  // Return the frame buffer
  esp_camera_fb_return(fb);

  return ok;
}

// Handle a fire alarm
void handleFireAlarm() {
  Serial.println("[CAM] === HANDLING FIRE ALARM ===");
  bool ok = captureAndSendImage();             // Capture and send the email
  lastCaptureTime = millis();           // Update the cooldown timestamp
  client.publish(TOPIC_CAM_ACK, ok ? "EMAIL_SENT_OK" : "EMAIL_FAILED");
  Serial.println("[CAM] === DONE ===\n");
}

//  MQTT CALLBACK
void callback(char* topic, byte* message, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)message[i];

  // Handle fire alerts with a capture cooldown
  if (String(topic) == TOPIC_ALERT && msg == "ALARM_TRIGGERED") {
    if (millis() - lastCaptureTime > CAPTURE_COOLDOWN || lastCaptureTime == 0) {
      if (cameraReady) emailPending = true;   // Process the request in loop()
    } else {
      Serial.println("[MQTT] Skipped: the capture cooldown is active.");
    }
  }

  // Store sensor data for the email
  if (String(topic) == "hust/fire/temp")  recvTemp  = msg.toFloat();
  if (String(topic) == "hust/fire/gas")   recvGas   = msg.toInt();
  if (String(topic) == "hust/fire/flame") recvFlame = msg.toInt();
  if (String(topic) == "hust/fire/score") recvScore = msg.toInt();
}

//  MQTT RECONNECT (non-blocking)
bool reconnectMQTT() {
  Serial.print("[MQTT] Connecting to HiveMQ...");
  String clientId = "ESP32_CAM_";
  clientId += String(random(0xffff), HEX);
  if (client.connect(clientId.c_str(), mqtt_user, mqtt_pass,
                     "hust/fire/camera_status", 1, true, "OFFLINE")) {
    Serial.println(" OK!");
    client.subscribe(TOPIC_ALERT,        1);
    client.subscribe("hust/fire/temp",   0);
    client.subscribe("hust/fire/gas",    0);
    client.subscribe("hust/fire/flame",  0);
    client.subscribe("hust/fire/score",  0);
    client.publish("hust/fire/camera_status", "ONLINE", true);
    return true;
  }
  Serial.printf(" Connection failed, rc=%d\n", client.state());
  return false;
}

// Initialize the OV2640 camera
bool initializeCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM; config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM; config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM; config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM; config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM; config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM; config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM; config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM; config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;
  config.fb_count     = 1;

  if (psramFound()) {
    config.jpeg_quality = 8;    // Lower values produce higher JPEG quality
    config.fb_count     = 2;
    config.grab_mode    = CAMERA_GRAB_LATEST;
    config.frame_size   = FRAMESIZE_SVGA;  // 800x600 resolution
  } else {
    config.frame_size   = FRAMESIZE_VGA;
    config.fb_location  = CAMERA_FB_IN_DRAM;
  }

  if (esp_camera_init(&config) != ESP_OK) {
    Serial.println("[CAM] Camera initialization failed!");
    return false;
  }

  // Tune OV2640 image settings
  sensor_t* s = esp_camera_sensor_get();
  s->set_brightness(s, 1);
  s->set_awb_gain(s, 1);
  s->set_aec2(s, 1);
  s->set_vflip(s, 1);
  
  Serial.println("[CAM] OV2640 camera ready!");
  return true;
}

// Setup
void setup() {
  Serial.begin(115200);
  Serial.setDebugOutput(true);

  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);

  cameraReady = initializeCamera();

  WiFi.begin(ssid, password);
  WiFi.setSleep(false);
  Serial.print("[Wi-Fi] Connecting");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.printf("\n[Wi-Fi] Connected. IP: %s\n", WiFi.localIP().toString().c_str());

  espClient.setInsecure();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
  client.setBufferSize(1024);

  Serial.println("[SYSTEM] Camera system ready!\n");
}

// Main loop
void loop() {
  // MQTT non-blocking reconnect
  if (!client.connected()) {
    unsigned long now = millis();
    if (now - lastReconnectAttempt > RECONNECT_INTERVAL) {
      lastReconnectAttempt = now;
      reconnectMQTT();
    }
  } else {
    client.loop();
  }

  // Capture an image and send the email
  if (emailPending) {
    emailPending = false;
    handleFireAlarm();
  }
}
