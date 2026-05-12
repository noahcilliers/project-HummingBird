#include "pwm_output.h"
#include <Arduino.h>

static const int PWM_FREQ_HZ    = 50;
static const int PWM_RESOLUTION = 16;
static const int PWM_PINS[4]    = { 16, 17, 18, 19 };

// Throttle (ch2) starts at 1000 µs (motors off); others at 1500 µs (neutral).
static const int PWM_DEFAULTS[4] = { 1500, 1500, 1000, 1500 };

// Duty = (pulse_us / 20000) × 65535. Input is clamped to [1000, 2000].
static uint32_t us_to_duty(int pulse_us) {
    if (pulse_us < 1000) pulse_us = 1000;
    if (pulse_us > 2000) pulse_us = 2000;
    return (uint32_t)((pulse_us / 20000.0f) * 65535.0f);
}

void pwm_init() {
    for (int ch = 0; ch < 4; ch++) {
        ledcSetup(ch, PWM_FREQ_HZ, PWM_RESOLUTION);
        ledcAttachPin(PWM_PINS[ch], ch);
        ledcWrite(ch, us_to_duty(PWM_DEFAULTS[ch]));
    }
}

void pwm_set(int channel, int pulse_us) {
    if (channel < 0 || channel > 3) return;
    ledcWrite(channel, us_to_duty(pulse_us));
}
