# HummingBird — ESP32 WiFi Bridge

Replaces the RC receiver with an ESP32 that hosts a browser-based joystick
controller over WiFi. The Arduino flight controller code requires no changes.

## Hardware wiring

| ESP32 GPIO | Arduino pin | Control  |
|:---:|:---:|:---|
| GPIO 16 | Pin 8  | Roll     |
| GPIO 17 | Pin 9  | Pitch    |
| GPIO 18 | Pin 10 | Throttle |
| GPIO 19 | Pin 11 | Yaw      |
| GND     | GND    | Common ground (required) |

> Disconnect the RC receiver from Arduino pins 8–11 before connecting the
> ESP32. Running both simultaneously causes signal conflicts.

## Build & flash

```bash
cd esp32-bridge
pio run -e esp32 --target upload
pio device monitor   # 115200 baud, optional debug output
```

## Usage

1. Power the ESP32.
2. On your phone or laptop, connect to WiFi SSID **HummingBird**, password **hummingbird**.
3. Open `http://192.168.4.1` in a browser.
4. Use the virtual joysticks:
   - **Left stick** — Throttle (vertical, holds position on release) + Yaw (horizontal)
   - **Right stick** — Pitch (vertical) + Roll (horizontal)
5. Arm using the standard sequence: yaw stick bottom-left → centre while throttle is at idle (1000 µs).

## PWM signal details

- Frequency: 50 Hz (20 ms period)
- Pulse range: 1000–2000 µs
- Safe defaults on boot and on browser disconnect: throttle = 1000 µs, yaw/pitch/roll = 1500 µs

## Dependencies

Managed by PlatformIO (`platformio.ini`):

- `esphome/ESPAsyncWebServer-esphome`
- `esphome/AsyncTCP-esphome`
- `bblanchon/ArduinoJson`
