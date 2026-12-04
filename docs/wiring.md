# Hardware wiring

The GPIO assignments below are taken from the firmware and the supplied schematic image. Verify every connection against the physical PCB and the exact ESP32 board revision before applying power.

## Sensor and alarm node

| Module or signal | Connection |
|---|---|
| DHT22 data | GPIO 4 |
| DHT22 supply | 3.3 V and GND |
| MQ-2 analog output | GPIO 34 through the resistor divider shown in the schematic |
| MQ-2 supply | 5 V and common GND |
| Flame sensor analog output | GPIO 35 |
| Flame sensor supply | 3.3 V and GND |
| OLED SDA / SCL | GPIO 21 / GPIO 22; confirm the board header mapping |
| OLED supply | 3.3 V and GND |
| Alarm LED | GPIO 25 through its current-limiting resistor |
| Buzzer driver | GPIO 26 to the C1815 transistor driver; buzzer supply is shown as 5 V |
| Wi-Fi status LED | GPIO 27 through its current-limiting resistor |

The supplied schematic shows a 12 V DC input feeding an LM2596 step-down stage for the board's 5 V rail. Confirm the regulator setting, polarity, load current, and sensor voltage requirements before powering the assembled board.

## Camera node

Connect the camera module to the ESP32-CAM as supported by the selected board. The firmware uses an OV2640 camera pin mapping and turns on the onboard flash LED on GPIO 4. Confirm the exact ESP32-CAM variant and supply requirements before selecting the Arduino board target.

## Reference images

- [Main-board schematic](images/main_board_schematic.jpg)
- [PCB 2D top layer](images/pcb_2d_top.jpg)
- [PCB 2D bottom layer](images/pcb_2d_bottom.jpg)
- [PCB 3D top view](images/pcb_3d_top.jpg)
- [PCB 3D bottom view](images/pcb_3d_bottom.jpg)