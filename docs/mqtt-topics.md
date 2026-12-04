# MQTT topics and Blynk datastreams

## MQTT topics

| Topic | Publisher | Subscriber | Payload / purpose |
|---|---|---|---|
| `hust/fire/temp` | ESP32 sensor node | ESP32-CAM | Temperature |
| `hust/fire/humi` | ESP32 sensor node | — | Humidity |
| `hust/fire/gas` | ESP32 sensor node | ESP32-CAM | Estimated gas concentration |
| `hust/fire/flame` | ESP32 sensor node | ESP32-CAM | Flame level (0–100) |
| `hust/fire/score` | ESP32 sensor node | ESP32-CAM | Risk score (0–9) |
| `hust/fire/alarm` | ESP32 sensor node | ESP32-CAM | `ALARM_TRIGGERED` or `SAFE` |
| `hust/fire/camera_status` | ESP32-CAM | Dashboard / monitoring client | Online state and email result |

Sensor payloads are published as numeric strings. The camera node subscribes to temperature, gas, flame, and score for the alert email. It does not currently subscribe to the humidity topic.

## Blynk virtual pins

| Pin | Data | Direction |
|---|---|---|
| V0 | Temperature | Device → dashboard |
| V1 | Humidity | Device → dashboard |
| V2 | Gas | Device → dashboard |
| V3 | Flame level | Device → dashboard |
| V4 | Manual buzzer switch | Dashboard → device |
| V5 | System reset | Dashboard → device |
| V6 | Risk score | Device → dashboard |
| V7 | System state (0/1/2) | Device → dashboard |