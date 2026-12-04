# IoT-Based Smart Fire Detection and Monitoring System with Camera

A two-node IoT prototype for fire-risk monitoring, local alarms, remote dashboards, and scene-image email alerts.

> **Prototype notice:** This project is for educational and experimental use. It is not a certified fire alarm and must not be used as the only life-safety system.

## System overview

Node 1 reads temperature/humidity, gas, and flame sensors. It calculates a risk score, manages the NORMAL/WARNING/FIRE state machine, drives the OLED/LED/buzzer indicators, publishes sensor data and alarms through HiveMQ Cloud, and updates the Blynk dashboard.

Node 2 uses an ESP32-CAM with an OV2640 camera. It subscribes to alarm and sensor topics, captures a scene image after an alarm, emails the image through Gmail SMTP, and publishes camera status.

![Two-node system architecture](docs/images/system_architecture.jpg)

## Features

- Multi-sensor risk score with a preliminary warning and a time-based fire confirmation.
- Local alarm indicators and an SSD1306 OLED display.
- MQTT telemetry and alarm delivery through HiveMQ Cloud.
- Blynk dashboard with live measurements, manual buzzer control, and reset control.
- ESP32-CAM image capture and email delivery after a fire alarm.

## Repository layout

```text
firmware/esp32_sensor_node/   Main ESP32 sensor and alarm firmware
firmware/esp32_cam_node/      ESP32-CAM firmware
firmware/*/secrets.example.h  Safe configuration templates
hardware/altium/              Sanitized Altium project, schematic, and PCB files
docs/images/                  Schematic and PCB reference images
```

## Hardware

### Node 1 — Sensor and alarm PCB

- ESP32 development board
- DHT22 temperature/humidity sensor
- MQ-2 gas/smoke sensor
- Analog flame sensor
- SSD1306 I2C OLED, 128×64, address `0x3C`
- Alarm LED, Wi-Fi status LED, buzzer and transistor driver
- DC input and LM2596 step-down supply as shown in the schematic

### Node 2 — Camera

- ESP32-CAM board
- OV2640 camera module
- Stable 5 V supply suitable for the camera board

The exact ESP32 and ESP32-CAM board variants, supply current, and board-package version still need to be recorded. Confirm the board markings before selecting targets in Arduino IDE.

## Wiring

See [the wiring guide](docs/wiring.md) and [the main-board schematic image](docs/images/main_board_schematic.jpg). The pin table reflects the current firmware and supplied schematic. Check it against the physical board before powering the circuit.

### Main board — firmware pin assignments

| Signal | ESP32 connection |
|---|---:|
| DHT22 data | GPIO 4 |
| MQ-2 analog output | GPIO 34, through the divider shown in the schematic |
| Flame sensor analog output | GPIO 35 |
| Alarm LED | GPIO 25 |
| Buzzer driver | GPIO 26 |
| Wi-Fi status LED | GPIO 27 |
| OLED SDA / SCL | GPIO 21 / GPIO 22; verify the board wiring |

### PCB images

**2D, top layer**

![PCB 2D top layer](docs/images/pcb_2d_top.jpg)

**2D, bottom layer**

![PCB 2D bottom layer](docs/images/pcb_2d_bottom.jpg)

**3D, top view**

![PCB 3D top view](docs/images/pcb_3d_top.jpg)

**3D, bottom view**

![PCB 3D bottom view](docs/images/pcb_3d_bottom.jpg)

The PCB preview images have been prepared to hide visible personal identifiers. Component and signal labels remain part of the original board design.

## Software requirements

- Arduino IDE
- Espressif ESP32 board package
- Sensor-node libraries: Blynk, PubSubClient, Adafruit GFX Library, Adafruit SSD1306, and DHT sensor library
- Camera-node libraries: PubSubClient and ESP Mail Client; `esp_camera` comes with the ESP32 board package

Record the exact versions used to build each sketch. They have not been supplied with the source files yet.

## Configure and run

1. Create a HiveMQ Cloud cluster and an MQTT username/password for this project.
2. Create a Blynk template/device and note its template ID, name, and device token.
3. Create a Gmail App Password for SMTP and choose the alert recipient.
4. In each firmware directory, copy `secrets.example.h` to `secrets.h`.
5. Enter the new credentials in the local `secrets.h` files. Never commit or share these files.
6. Install the listed libraries and select the matching board in Arduino IDE.
7. Compile and upload `esp32_sensor_node.ino` to the sensor board.
8. Compile and upload `esp32_cam_node.ino` to the camera board.
9. Open Serial Monitor at 115200 baud and check Wi-Fi, MQTT, and Blynk status.
10. Confirm the Blynk virtual pins and MQTT topics below match your cloud configuration.

The `.gitignore` excludes `secrets.h`. Do not place real credentials in the example headers, screenshots, PDF, firmware binaries, or commit history. Credentials previously present in source material should be revoked or replaced before use.

## MQTT topics and Blynk pins

See [the complete topic and datastream table](docs/mqtt-topics.md).

- MQTT topics use the `hust/fire/` prefix. Node 1 publishes temperature, humidity, gas, flame, risk score, and alarm status.
- Node 2 subscribes to the alarm and sensor topics, then publishes `hust/fire/camera_status`.
- Blynk virtual pins V0–V7 carry temperature, humidity, gas, flame level, buzzer control, reset, risk score, and system state.

## Reported test results

| Test | Reported result |
|---|---|
| Fire alarm trials | 10/10 trials detected the fire condition; local buzzer/LED alerts, image capture, and email succeeded in all 10 trials |
| Email arrival time | 50–55 seconds across the 10 trials |
| Interference scenarios entering the FIRE state | 0 of 4 |

The four interference cases were hot steam near the sensors, bright light directed at the flame sensor, light smoke, and a lighter flame applied for 1–2 seconds. The lighter case caused a preliminary WARNING only; none of the four cases reached FIRE or sent a fire email.

These are reported prototype bench-test results, not a certification or a guarantee of performance in a real building.

## Limitations

- Both sketches currently call `setInsecure()`. TLS connections do not verify the broker/server certificate.
- MQ-2 ADC values are mapped linearly to an estimated ppm range and have not been shown to be calibrated measurements.
- Email delivery takes about 50–55 seconds in the reported trials.
- Sensor thresholds and response times depend on calibration, placement, environment, and board variant.

## Altium source files

`PCB2.PcbDoc` is the intended main board. `PCB1.PcbDoc` was an erroneous older board that the project owner had already removed, so its stale project entry was removed as well. External Altium integrated-library references are not required for this project handoff and were removed from the project file. Personal identifiers and local computer paths were redacted from the staged PCB copy. The native PCB document was not opened in Altium after redaction, so review it in Altium before manufacturing. The original ZIP was left unchanged.

## License

No license has been assigned. Add one only after confirming the rights and terms for sharing the firmware, Altium design, and report materials.
