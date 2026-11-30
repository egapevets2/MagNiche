#include "magnetostriction.h"
#include "config.h"

static float        s_pulse_width_us = MAG_PW_DEFAULT_US;
static float        s_frequency_hz   = MAG_FREQ_DEFAULT_HZ;
static bool         s_mag_active     = false;
static uint32_t     s_last_pulse_us  = 0;
static uint32_t     s_period_us      = 10000;
static unsigned int s_pw_int         = 3;

static void recomputeMagTiming() {
    uint32_t period_us = (uint32_t)round(1000000.0f / s_frequency_hz);
    if (period_us < 1000) period_us = 1000; // clamp to 1 kHz (1000 us)
    s_period_us = period_us;

    // Safety clamp: Never exceed configured duty cycle limit to protect wire & MOSFET
    float max_safe_pw = (float)period_us * MAG_MAX_DUTY_CYCLE;
    float actual_pw = s_pulse_width_us;
    if (actual_pw > max_safe_pw) actual_pw = max_safe_pw;
    unsigned int pw = (unsigned int)round(actual_pw);
    if (pw < 1) pw = 1;
    s_pw_int = pw;
}

void initMagnetostriction() {
    // For an inverting gate-driver:
    // Quiescent/idle state is HIGH (inverting driver outputs LOW to MOSFET gate).
    // Enable pullup before configuring output to avoid any low glitch during boot:
    pinMode(PIN_MOSFET_GATE, INPUT_PULLUP);
    digitalWrite(PIN_MOSFET_GATE, HIGH);
    pinMode(PIN_MOSFET_GATE, OUTPUT);
    PORTC |= _BV(PC6);
    recomputeMagTiming();
}

void startMagnetostriction() {
    s_mag_active = true;
    PORTC |= _BV(PC6); // Ensure idle HIGH
    s_last_pulse_us = micros();
}

void stopMagnetostriction() {
    s_mag_active = false;
    // For an inverting gate-driver, idle state is HIGH (so driver holds MOSFET gate LOW/OFF)
    PORTC |= _BV(PC6);
    digitalWrite(PIN_MOSFET_GATE, HIGH);
}

bool isMagnetostrictionActive() {
    return s_mag_active;
}

void setMagPulseWidth(float us) {
    if (us < MAG_PW_MIN_US) us = MAG_PW_MIN_US;
    if (us > MAG_PW_MAX_US) us = MAG_PW_MAX_US;
    s_pulse_width_us = us;
    recomputeMagTiming();
}

float getMagPulseWidth() {
    return s_pulse_width_us;
}

void setMagFrequency(float hz) {
    if (hz < MAG_FREQ_MIN_HZ) hz = MAG_FREQ_MIN_HZ;
    if (hz > MAG_FREQ_MAX_HZ) hz = MAG_FREQ_MAX_HZ;
    s_frequency_hz = hz;
    recomputeMagTiming();
}

float getMagFrequency() {
    return s_frequency_hz;
}

void updateMagnetostriction() {
    if (!s_mag_active) return;

    uint32_t now = micros();
    uint32_t elapsed = (uint32_t)(now - s_last_pulse_us);
    if (elapsed >= s_period_us) {
        // Phase-locked advance eliminates cumulative drift; resync only if far behind
        if (elapsed >= (s_period_us * 2UL)) {
            s_last_pulse_us = now;
        } else {
            s_last_pulse_us += s_period_us;
        }

#ifdef TOGGLE_MOSFET
        // Bench debug: toggle Pin 5 (PC6) every s_period_us -> 50% duty, full period = 2 * s_period_us
        PORTC ^= _BV(PC6);
#else
        unsigned int pw_int = s_pw_int;

        // Direct port bit manipulation on PC6 (Pin 5) for clean nanosecond edges.
        // Inverting gate driver: Active pulse is LOW, Quiescent/Idle state is HIGH.
        // Temporarily disable interrupts during pulse for jitter-free oscilloscope triggering.
        uint8_t oldSREG = SREG;
        cli();
        PORTC &= ~_BV(PC6);            // Active-LOW pulse to inverting driver (MOSFET ON)
        delayMicroseconds(pw_int);
        PORTC |= _BV(PC6);             // Return to Idle-HIGH (MOSFET OFF)
        SREG = oldSREG;
#endif
    }
}

