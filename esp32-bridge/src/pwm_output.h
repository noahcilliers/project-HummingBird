#pragma once

// Servo-style PWM on 4 GPIO pins using the ESP32 LEDC peripheral.
// 50 Hz, 16-bit resolution, pulse width 1000–2000 µs.
//
// Channel → GPIO → Arduino pin → control:
//   0  GPIO 16  Pin 8   Roll
//   1  GPIO 17  Pin 9   Pitch
//   2  GPIO 18  Pin 10  Throttle  (safe default 1000 µs)
//   3  GPIO 19  Pin 11  Yaw

void pwm_init();
void pwm_set(int channel, int pulse_us);
