# CLAUDE.md — HummingBird Quadcopter Flight Controller

## What this project is

HummingBird is an Arduino-based flight controller for an **X-frame quadcopter** (F450-class), forked/derived from `lobodol/drone-flight-controller`. The core is a single Arduino sketch (`drone-flight-controller.ino`) that runs a digital PID stabilization loop at **250 Hz** on an Arduino Uno, reading attitude from an MPU6050 IMU over I²C and driving four ESCs with 1000–2000 µs servo-style pulses.

A second sub-project, `esp32-bridge/`, replaces the RC receiver with an ESP32 that hosts a WiFi access point and a browser-based virtual joystick. It emits the same PWM signal shape the Arduino's existing ISR expects, so the flight-controller code requires **no changes** to switch input sources.

## Repository layout

```
project-HummingBird/
├── drone-flight-controller.ino   # Main Arduino sketch (Uno target)
├── src/
│   └── utils.h                   # Header-only pure utility funcs (unit-tested)
├── test/                         # PlatformIO native (host-side) unit tests
│   ├── test_min_max/
│   ├── test_calculate_set_point/
│   └── test_calculate_yaw_set_point/
├── esp32-bridge/                 # ESP32 WiFi → PWM bridge (separate PIO project)
│   ├── platformio.ini
│   ├── src/{main.cpp, pwm_output.*, websocket_handler.*, web_ui.h}
│   ├── test_ui.html
│   └── README.md
├── platformio.ini                # Top-level: [env:uno] and [env:native]
├── ESP32_BRIDGE_PLAN.md          # Design doc for the ESP32 bridge
├── README.md                     # Project README (pin diagram, channel map, PID tuning)
└── .github/workflows/            # CI: pio test -e native + pio run -e uno
```

`.pio/` holds PlatformIO build artifacts and library deps — never edit anything there.

## Architecture in one paragraph

The Arduino sketch reads the four RC channels via pin-change ISRs on pins 8–11 (storing pulse widths into `pulse_length[]`), reads the MPU6050 over I²C, fuses gyro and accelerometer into `measures[YAW|PITCH|ROLL]`, computes a setpoint per axis from the stick inputs and current angle (`calculateSetPoint` / `calculateYawSetPoint` in `src/utils.h`), runs one PID per axis, mixes the three PID outputs with throttle into four ESC pulse widths, and writes them to pins 4–7. The whole loop is padded to a fixed period via `loop_timer` so PID `dt` stays constant. When the ESP32 bridge is wired in place of the receiver, GPIO 16/17/18/19 drive pins 8/9/10/11 with the same 50 Hz servo-style PWM, and everything downstream is identical.

## Conventions to respect

- **Channel/axis index order:** the codebase consistently uses `{YAW=0, PITCH=1, ROLL=2, THROTTLE=3}` for control axes and `{CHANNEL1..4} = {0..3}` for receiver channels. PID coefficient arrays (`Kp`, `Ki`, `Kd`, `measures`, `pid_set_points`, `errors`) are indexed Yaw/Pitch/Roll **in that order**. Don't reshuffle.
- **Pulse widths are always integers in µs in the range 1000–2000.** Anywhere you see those numbers, that's the RC PWM convention — not microseconds-as-time, not a generic scale.
- **Dead band around stick center is 1492–1508 µs** (16 µs total). `calculateSetPoint` zeroes the set point inside this band — don't second-guess that without reading the function's docstring.
- **Motor pin mapping** (X-frame, see README diagram): pin 4 → M1 front-left CW, pin 5 → M2 front-right CCW, pin 6 → M3 rear-left CW, pin 7 → M4 rear-right CCW. Receiver inputs are pins 8–11 (CH1=Roll, CH2=Pitch, CH3=Throttle, CH4=Yaw).
- **Debug Serial baud is 57600**, not the more common 115200. The ESP32 bridge uses 115200 for its own monitor — different chip, different convention.
- **Arming sequence:** yaw stick bottom-left → centre while throttle is idle. The state machine is `STOPPED → STARTING → STARTED`. The ESP32 bridge doesn't change this — the same stick gesture works through the virtual joystick.

## Build and test

PlatformIO is the build system. If `pio` isn't on PATH, add it once:

```bash
export PATH="$HOME/.platformio/penv/bin:$PATH"
```

### Run unit tests on the host (no Arduino needed)

```bash
pio test -e native              # all suites
pio test -e native -f test_min_max   # single suite
```

Tests live in `test/test_*/` and use the **Unity** framework. Only the pure functions in `src/utils.h` are covered. Tests include the header directly via `#include "../src/utils.h"` — keep that path stable.

### Verify the Uno build

```bash
pio run -e uno
```

The top-level `platformio.ini` sets `src_dir = .` and excludes `test/` and `esp32-bridge/` from the Uno build via `build_src_filter`.

### Build/flash the ESP32 bridge

```bash
cd esp32-bridge
pio run -e esp32 --target upload
pio device monitor   # 115200 baud
```

The ESP32 bridge has its own `platformio.ini` with its own `src_dir = src` — it is an independent PIO project, not a sub-environment of the root.

### CI

`.github/workflows/` runs `pio test -e native` and `pio run -e uno` on every push/PR. Don't merge anything that breaks either.

## Working on the code

- **Pure helpers go in `src/utils.h`** (header-only, no Arduino dependencies) so they remain testable from the native environment. The existing functions there — `minMax`, `calculateSetPoint`, `calculateYawSetPoint` — are the template. Anything that touches `Wire`, `Serial`, hardware timers, or pin I/O belongs in the `.ino`.
- **When adding a new pure helper, add a matching `test/test_<name>/test_<name>.cpp` Unity suite** that includes `../src/utils.h` and follows the existing `setUp/tearDown` + `UNITY_BEGIN/RUN_TEST/UNITY_END` shape. Update the "Covered functions" table in the README.
- **Don't change the channel mapping, axis ordering, or pin assignments casually.** They are coupled to the ISRs, the PID indexing, the ESP32 bridge GPIO map, and the wiring diagram. If a change is needed, update the README pin diagram and the `ESP32_BRIDGE_PLAN.md` channel table together.
- **PID tuning constants** (`Kp/Ki/Kd`) are in the `.ino`'s global declarations. The README documents the current values as a working starting point for F450-class frames. Tune on a tethered rig — never first-attempt untethered.
- **Loop timing is sacred.** The PID's derivative and integral terms assume a constant 250 Hz. Don't add blocking calls inside the main loop, and don't move work from the ISR into polled code without checking what that does to `dt`.

## ESP32 bridge specifics

- WiFi AP — SSID `HummingBird`, password `hummingbird`, IP `192.168.4.1`. Browser opens `/`, WebSocket on `/ws`.
- Command JSON shape: `{ "throttle": 1350, "yaw": 1500, "pitch": 1480, "roll": 1520 }` — integers, clamped to [1000, 2000] before reaching PWM.
- **Safety defaults on boot or WebSocket disconnect:** throttle → 1000, yaw/pitch/roll → 1500. PWM is initialised *before* WiFi starts so the Arduino sees valid signals during the ESP32 boot window.
- The RC receiver must be **disconnected from Arduino pins 8–11** when the ESP32 is wired in. Running both is a signal conflict, not a redundancy.
- Libraries are pinned in `esp32-bridge/platformio.ini`: `esphome/ESPAsyncWebServer-esphome`, `esphome/AsyncTCP-esphome`, `bblanchon/ArduinoJson`.

## Background reading

There is a companion research/notes folder at `/Users/noahcilliers/Documents/Claude/Projects/drone/` containing `drone_programming_research.md` (IMU fusion, PID, motor mixing, command input theory) and `hummingbird_testing_guide.docx`. If a question is about *why* the code does what it does, that folder is the place to look before guessing. If a question is about *what the code does or should do*, this repo is the source of truth.

## Things to avoid

- Don't introduce hardware-coupled code (Wire, Serial, pinMode, hardware timers) into `src/utils.h` — it will break the native test build.
- Don't add new top-level `[env:*]` entries to the root `platformio.ini` that conflict with `src_dir = .` and the `build_src_filter`. Keep the ESP32 build self-contained under `esp32-bridge/`.
- Don't reformat the `.ino` wholesale. It mirrors the upstream `lobodol/drone-flight-controller` layout and gratuitous reformatting makes upstream syncs painful.
- Don't change Serial baud from 57600 in the sketch without a deliberate reason; debug tooling and any docs/screenshots assume it.
