# ESP32 Smart IoT Notification & Display Hub

An ESP32-based desktop notification, status display, and hardware automation hub. It combines an I2C OLED screen, PWM servo actuator, passive buzzer, and an 8-channel LED array with multi-Wi-Fi failover, NTP time synchronization, and HTTPS webhook triggers.

## Features

- **Multi-Wi-Fi Failover (`WiFiMulti`):** Automatically scans and connects to the strongest available access point among configured networks, with graceful fallback to offline mode.
- **HTTPS Webhook Alerts:** Triggers instant cloud API/webhook notifications over TLS (`WiFiClientSecure`) with HTTP response validation and audio-visual feedback.
- **NTP Time & Milestone Tracker:** Synchronizes real-time clock data via `pool.ntp.org` to calculate elapsed time (years, months, days, and total days) from a configured reference date.
- **Audio-Visual Synthesizer & Servo Feedback:** Plays polyphonic note sequences synchronized dynamically with an 8-LED equalizer array and PWM servo movements.
- **Interactive 4-Button Interface:** Hardware-debounced tactile switches for seamless switching between idle animations, status boards, time tracking, and webhook triggers.

## Hardware Components

- **Microcontroller:** ESP32 DevKit V1 (30/38-pin)
- **Display:** 0.96" SSD1306 OLED (128x64, I2C)
- **Actuator:** SG90 Micro Servo Motor
- **Audio:** Passive Piezo Buzzer
- **Indicators:** 8x LEDs (with 220Ω current-limiting resistors)
- **Inputs:** 4x Tactile Push Buttons (`INPUT_PULLUP`)

## Pinout Configuration

| Component | ESP32 GPIO Pin | Notes |
| :--- | :--- | :--- |
| **OLED SDA** | `GPIO 21` | Default Hardware I2C SDA |
| **OLED SCL** | `GPIO 22` | Default Hardware I2C SCL |
| **Servo Signal** | `GPIO 18` | PWM Control |
| **Buzzer (+)** | `GPIO 19` | Tone Output |
| **Button 1 (Mode 1)** | `GPIO 16` | Audio-Visual & Servo Demo |
| **Button 2 (Mode 2)** | `GPIO 17` | HTTPS Webhook Trigger |
| **Button 3 (Mode 3)** | `GPIO 15` | NTP Elapsed Time Tracker |
| **Button 4 (Mode 4)** | `GPIO 25` | Status Message Cycler |
| **LED Array (0–7)** | `GPIO 23, 4, 5, 13, 12, 14, 27, 26` | 8-Channel Visual Indicator |

## Dependencies

Built using the Arduino framework (compatible with **PlatformIO** and **Arduino IDE**). Required libraries:
- `U8g2` (by olikraus)
- `ESP32Servo` (by Kevin Harrington)
- Built-in ESP32 Core libraries: `WiFi`, `WiFiMulti`, `WiFiClientSecure`, `HTTPClient`, `Wire`, `time.h`

## Setup & Configuration

1. Clone the repository:
   ```bash
   git clone [https://github.com/Halil-Dev/esp32-iot-notification-hub.git](https://github.com/Halil-Dev/esp32-iot-notification-hub.git)
