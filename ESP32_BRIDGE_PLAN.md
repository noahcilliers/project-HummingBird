# ESP32 Web Controller Bridge — Implementation Plan

## Overview

Add an ESP32 as a co-processor that sits alongside the existing Arduino flight controller. The ESP32 hosts a WiFi access point and a browser-based joystick interface, then outputs standard RC-style PWM signals on 4 GPIO pins that wire directly into the Arduino's existing receiver inputs (pins 8–11). The Arduino code requires **zero changes**.

```
Browser (virtual joystick)
        │  WebSocket (JSON commands)
        ▼
   ESP32 (WiFi AP + Web Server)
        │  PWM pulses (1000–2000µs, 50Hz) on GPIO 16/17/18/19
        ▼
   Arduino pins 8/9/10/11  →  existing ISR reads pulse_length[]
        │
        ▼
   PID controller → ESC signals → Motors
```

---

## Channel Mapping

Matches the existing `configureChannelMapping()` in the Arduino:

| Channel | Arduino Pin | ESP32 GPIO | Control  |
|---------|-------------|------------|----------|
| CH1     | Pin 8       | GPIO 16    | Roll     |
| CH2     | Pin 9       | GPIO 17    | Pitch    |
| CH3     | Pin 10      | GPIO 18    | Throttle |
| CH4     | Pin 11      | GPIO 19    | Yaw      |

---

## File Structure

```
esp32-bridge/
├── platformio.ini          # ESP32 PlatformIO config
├── src/
│   ├── main.cpp            # Entry point: WiFi, web server, WebSocket, PWM init
│   ├── pwm_output.h/.cpp   # PWM generation on 4 GPIO pins
│   ├── websocket_handler.h/.cpp  # Parse incoming commands, update channel values
│   └── web_ui.h            # Inline HTML/JS for the control page (stored in PROGMEM)
└── README.md
```

---

## Key Components

### 1. WiFi Access Point (`main.cpp`)
- ESP32 creates its own WiFi AP (SSID: `HummingBird`, password configurable)
- IP: `192.168.4.1` (ESP32 AP default)
- User connects phone/laptop to the AP, opens `192.168.4.1` in browser

### 2. Web Server + WebSocket (`main.cpp`, `websocket_handler`)
- Library: **ESPAsyncWebServer** + **AsyncTCP**
- HTTP GET `/` → serves the control page
- WebSocket endpoint `/ws` → receives joystick commands
- Command format (JSON over WebSocket):
  ```json
  { "throttle": 1350, "yaw": 1500, "pitch": 1480, "roll": 1520 }
  ```
- All values are integers in the range **1000–2000** (matching RC PWM convention)
- On disconnect: all channels reset to safe defaults (throttle → 1000, others → 1500)

### 3. PWM Output (`pwm_output.h/.cpp`)
- Uses **ESP32 LEDC** peripheral or a timer ISR to generate precise servo-style PWM
- 4 channels, each: 20ms period (50Hz), pulse width 1000–2000µs
- `void pwm_init()` — configure GPIO pins and timers
- `void pwm_set(int channel, int pulse_us)` — update a channel's pulse width (thread-safe)
- Pulse widths are written atomically to prevent glitches

### 4. Web UI (`web_ui.h`)
- Single-page HTML/JS served from PROGMEM (no SD card needed)
- Two virtual joysticks (nippleJS or plain canvas):
  - **Left stick**: Throttle (vertical) + Yaw (horizontal)
  - **Right stick**: Pitch (vertical) + Roll (horizontal)
- Joystick values mapped to 1000–2000µs range before sending
- WebSocket sends updates at ~20Hz (50ms interval) while sticks are active
- Sends neutral/idle values on stick release
- Basic connection status indicator (connected / disconnected)

---

## Safety Behaviours

- **WebSocket disconnect**: immediately set throttle to 1000, yaw/pitch/roll to 1500
- **Throttle default**: 1000 (motors off) on startup and on any error
- **Value clamping**: all incoming values clamped to [1000, 2000] before writing to PWM
- **Arm/disarm**: the existing Arduino arm sequence still applies — pilot must move the yaw stick bottom-left then centre to arm (no change needed)

---

## Dependencies (`platformio.ini`)

```ini
[env:esp32]
platform = espressif32
board = esp32dev
framework = arduino
lib_deps =
    esphome/ESPAsyncWebServer-esphome
    esphome/AsyncTCP-esphome
```

---

## Wiring

```
ESP32 GPIO 16  ──►  Arduino Pin 8   (CH1 Roll)
ESP32 GPIO 17  ──►  Arduino Pin 9   (CH2 Pitch)
ESP32 GPIO 18  ──►  Arduino Pin 10  (CH3 Throttle)
ESP32 GPIO 19  ──►  Arduino Pin 11  (CH4 Yaw)
ESP32 GND      ──►  Arduino GND     (common ground — required)
```

> The existing RC receiver should be **disconnected** from Arduino pins 8–11 before connecting the ESP32. Running both simultaneously will cause signal conflicts.

---

## Out of Scope (for this PR)

- Telemetry back from Arduino to browser (separate feature)
- PID tuning via web UI (separate feature)
- WPA2 enterprise / mDNS hostname
- OTA firmware updates
