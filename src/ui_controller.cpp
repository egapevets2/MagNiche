#include "ui_controller.h"
#include "config.h"
#include "magnetostriction.h"
#include "fluxgate.h"
#include <Adafruit_NeoPixel.h>
#include <avr/wdt.h>

static Adafruit_NeoPixel s_pixel(1, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);

static OperatingMode s_current_mode       = MODE_MAG_PULSEWIDTH;
static bool          s_last_btn_state     = HIGH;
static uint32_t      s_last_btn_time      = 0;
static uint32_t      s_btn_press_start_ms = 0;
static bool          s_btn_is_held        = false;

static int           s_pot_entry_adc      = 0;
static bool          s_pot_pickup_active  = false;
static int           s_last_processed_adc = -1;
static uint32_t      s_last_pot_read_ms   = 0;

// Non-blocking ADC state machine (prevents ~448 us blocking analogRead bursts from jittering 1 kHz pulses)
static bool          s_adc_busy           = false;
static uint8_t       s_adc_sample_idx     = 0;
static uint16_t      s_adc_accum          = 0;

static int readPotAveraged() {
    uint32_t sum = 0;
    const uint8_t SAMPLES = 4;
    for (uint8_t i = 0; i < SAMPLES; i++) {
        sum += analogRead(PIN_POT);
    }
    return (int)(sum / SAMPLES);
}

// Returns true and writes averaged 0..1023 result to *out_adc when a 4-sample batch finishes
static bool pollPotNonBlocking(uint32_t now_ms, int* out_adc) {
    if (!s_adc_busy) {
        if ((uint32_t)(now_ms - s_last_pot_read_ms) < 20) {
            return false;
        }
        s_adc_sample_idx = 0;
        s_adc_accum      = 0;
        s_adc_busy       = true;
        ADCSRA |= _BV(ADSC); // Start first conversion (ADMUX already configured for PIN_POT)
        return false;
    }

    // Conversion still in progress in hardware? Return immediately (<1 us)
    if (ADCSRA & _BV(ADSC)) {
        return false;
    }

    s_adc_accum += ADC;
    s_adc_sample_idx++;

    if (s_adc_sample_idx < 4) {
        ADCSRA |= _BV(ADSC); // Start next sample
        return false;
    }

    // All 4 samples complete
    s_adc_busy = false;
    s_last_pot_read_ms = now_ms;
    *out_adc = (int)(s_adc_accum >> 2);
    return true;
}

static void applyLedColor(OperatingMode mode) {
    switch (mode) {
        case MODE_MAG_PULSEWIDTH:
            // RED: Magnetostrictive Pulse Width
            s_pixel.setPixelColor(0, s_pixel.Color(255, 0, 0));
            break;
        case MODE_MAG_FREQUENCY:
            // GREEN: Magnetostrictive Repetition Frequency
            s_pixel.setPixelColor(0, s_pixel.Color(0, 255, 0));
            break;
        case MODE_FLUX_EXCITATION:
            // BLUE: FluxGate DRV8833 Excitation (5 - 20 kHz)
            s_pixel.setPixelColor(0, s_pixel.Color(0, 0, 255));
            break;
        case MODE_FLUX_FEEDBACK:
            // YELLOW: FluxGate Feedback DC PWM (0 - 100%)
            s_pixel.setPixelColor(0, s_pixel.Color(255, 180, 0));
            break;
        case MODE_STANDBY:
        default:
            // PURPLE: Safe Standby / Idle (All Outputs Off)
            s_pixel.setPixelColor(0, s_pixel.Color(180, 0, 255));
            break;
    }
    s_pixel.show();
}

void printSystemStatus() {
    // Guard against ATmega32U4 USB CDC TX stall (use Serial.dtr(), NOT (bool)Serial which calls delay(10)!)
    if (!Serial.dtr() || Serial.availableForWrite() < 32) {
        return;
    }
    Serial.println(F("\n------------------------------------------------------------"));
    switch (s_current_mode) {
        case MODE_MAG_PULSEWIDTH:
            Serial.println(F("[MODE: RED] Magnetostrictive - Adjusting PULSE WIDTH"));
            break;
        case MODE_MAG_FREQUENCY:
            Serial.println(F("[MODE: GREEN] Magnetostrictive - Adjusting REPETITION FREQ"));
            break;
        case MODE_FLUX_EXCITATION:
            Serial.println(F("[MODE: BLUE] FluxGate - Adjusting EXCITATION FREQ (10 Hz - 20 kHz)"));
            break;
        case MODE_FLUX_FEEDBACK:
            Serial.println(F("[MODE: YELLOW] FluxGate - Adjusting FEEDBACK PWM (0-100%, 10 kHz)"));
            break;
        case MODE_STANDBY:
            Serial.println(F("[MODE: PURPLE] STANDBY / SAFE IDLE - All Outputs Disabled"));
            break;
        default:
            break;
    }

    if (s_current_mode == MODE_MAG_PULSEWIDTH || s_current_mode == MODE_MAG_FREQUENCY) {
        float pw = getMagPulseWidth();
        float fq = getMagFrequency();
        float period_us = 1000000.0f / fq;
        float duty_pct = (pw / period_us) * 100.0f;
        Serial.print(F("  >> Magnetostriction (MOSFET Gate Pin D5): ACTIVE\n"));
        Serial.print(F("     Pulse Width : ")); Serial.print(pw, 2); Serial.println(F(" us"));
        Serial.print(F("     Frequency   : ")); Serial.print(fq, 2); Serial.println(F(" Hz"));
        Serial.print(F("     Period      : ")); Serial.print(period_us, 1); Serial.println(F(" us"));
        Serial.print(F("     Duty Cycle  : ")); Serial.print(duty_pct, 3); Serial.println(F(" %"));
        Serial.println(F("  >> FluxGate (DRV8833 D9/D10, Feedback D6): OFF"));
    } else if (s_current_mode == MODE_FLUX_EXCITATION || s_current_mode == MODE_FLUX_FEEDBACK) {
        float f_exc = getFluxExcitationFreq();
        float duty  = getFluxFeedbackPWM();
        if (isMagnetostrictionActive()) {
            float pw = getMagPulseWidth();
            float fq = getMagFrequency();
            Serial.print(F("  >> Magnetostriction (MOSFET Gate Pin D5): ACTIVE @ "));
            Serial.print(pw, 2); Serial.print(F(" us, "));
            Serial.print(fq, 2); Serial.println(F(" Hz (Active-LOW)"));
        } else {
            Serial.println(F("  >> Magnetostriction (MOSFET Gate Pin D5): OFF"));
        }
        Serial.print(F("  >> FluxGate Excitation (DRV8833 Pins D9/D10): ACTIVE @ "));
        if (f_exc >= 1000.0f) {
            Serial.print(f_exc / 1000.0f, 3);
            Serial.println(F(" kHz"));
        } else {
            Serial.print(f_exc, 1);
            Serial.println(F(" Hz"));
        }
        float f_2x = f_exc * 2.0f;
        Serial.print(F("  >> Sense Demod Sync 2F (Pin D2)             : ACTIVE @ "));
        if (f_2x >= 1000.0f) {
            Serial.print(f_2x / 1000.0f, 3);
            Serial.println(F(" kHz"));
        } else {
            Serial.print(f_2x, 1);
            Serial.println(F(" Hz"));
        }
        Serial.print(F("     Feedback DC PWM (Pin D6, 10.0 kHz)    : "));
        Serial.print(duty, 2); Serial.println(F(" %"));
    } else {
        Serial.println(F("  >> ALL GENERATOR OUTPUTS: OFF"));
    }
    Serial.println(F("------------------------------------------------------------"));
}

void resetPotPickup() {
    s_adc_busy = false;
    s_pot_entry_adc = readPotAveraged();
    s_pot_pickup_active = false;
    s_last_processed_adc = s_pot_entry_adc;
}

void setMode(OperatingMode new_mode) {
    if (new_mode >= MODE_COUNT) new_mode = MODE_MAG_PULSEWIDTH;
    s_current_mode = new_mode;

    applyLedColor(s_current_mode);

    // Coordinate hardware state machines
    if (s_current_mode == MODE_MAG_PULSEWIDTH || s_current_mode == MODE_MAG_FREQUENCY) {
        stopFluxGate();
        startMagnetostriction();
    } else if (s_current_mode == MODE_FLUX_EXCITATION) {
        // FluxGate excitation mode: Keep DRV8833 active AND Pin 5 pulse active for bench testing
        startFluxGate();
        startMagnetostriction();
    } else if (s_current_mode == MODE_FLUX_FEEDBACK) {
        stopMagnetostriction();
        startFluxGate();
    } else { // MODE_STANDBY
        stopMagnetostriction();
        stopFluxGate();
    }

    // Initialize pot pickup so changing modes doesn't jerk the active parameter
    resetPotPickup();

    // Only emit serial telemetry if a host terminal is actively connected and draining TX
    if (Serial.dtr() && Serial.availableForWrite() >= 32) {
        printSystemStatus();
    }
}

OperatingMode getCurrentMode() {
    return s_current_mode;
}

void initUI() {
    pinMode(PIN_BUTTON, INPUT_PULLUP);
    pinMode(PIN_POT, INPUT);

    s_pixel.begin();
    s_pixel.setBrightness(NEOPIXEL_BRIGHTNESS);
    s_pixel.show();

    // Hardware debug startup:
    // DRV8833 outputs initial push-pull square wave @ 160 Hz with Pin 2 @ 320 Hz
    // In addition, Pin 5 active-LOW pulses at 3 us width @ 100 Hz rate
    setFluxExcitationFreq(FLUX_FREQ_DEFAULT_HZ);
    setMagPulseWidth(MAG_PW_DEFAULT_US);
    setMagFrequency(MAG_FREQ_DEFAULT_HZ);
    setMode(MODE_FLUX_EXCITATION);
    startMagnetostriction();
}

static float mapPotToFeedbackPWM(int raw_adc) {
    // 0%..10% of full scale (ADC 0..102) -> 0% PWM
    // 10%..100% of full scale (ADC 103..1023) -> 0%..100% PWM
    if (raw_adc <= FLUX_FB_POT_ZERO_ADC) {
        return 0.0f;
    }
    return ((float)(raw_adc - FLUX_FB_POT_ZERO_ADC) / (float)(1023 - FLUX_FB_POT_ZERO_ADC)) * 100.0f;
}

static void triggerFactoryReset() {
    // 1. Immediately de-energize all outputs safely
    stopMagnetostriction();
    stopFluxGate();

    if (Serial.dtr() && Serial.availableForWrite() >= 32) {
        Serial.println(F("\n[RESET] 1s button hold detected - resetting to defaults..."));
    }

    // 2. Blink NeoPixel RED 10 times quickly (50 ms ON / 50 ms OFF)
    for (uint8_t i = 0; i < 10; i++) {
        s_pixel.setPixelColor(0, s_pixel.Color(255, 0, 0));
        s_pixel.show();
        delay(50);
        s_pixel.setPixelColor(0, 0);
        s_pixel.show();
        delay(50);
    }

    // 3. Hardware Watchdog reset (restores all default parameters cleanly)
    cli();
    wdt_enable(WDTO_15MS);
    while (1) {}
}

void updateUI() {
    uint32_t now = millis();

    // --- 1. Pushbutton Debounce, Short-Press Mode Cycling, & 1-Second Long-Press Reset ---
    bool btn_state = digitalRead(PIN_BUTTON);
    if (btn_state != s_last_btn_state) {
        if ((uint32_t)(now - s_last_btn_time) >= BUTTON_DEBOUNCE_MS) {
            s_last_btn_time = now;
            s_last_btn_state = btn_state;
            if (btn_state == LOW) { // Button pressed down (active-low)
                s_btn_press_start_ms = now;
                s_btn_is_held = true;
            } else if (s_btn_is_held) { // Short-press release -> advance mode
                s_btn_is_held = false;
                OperatingMode next_mode = (OperatingMode)((s_current_mode + 1) % MODE_COUNT);
                setMode(next_mode);
            }
        }
    }

    if (s_btn_is_held && s_last_btn_state == LOW) {
        if ((uint32_t)(now - s_btn_press_start_ms) >= BUTTON_RESET_HOLD_MS) {
            s_btn_is_held = false;
            triggerFactoryReset(); // Does not return
        }
    }

    // --- 2. Non-Blocking Potentiometer Reading & Soft Pickup (<2 us/loop, zero pulse jitter) ---
    int raw_adc = 0;
    if (!pollPotNonBlocking(now, &raw_adc)) {
        return;
    }

    if (!s_pot_pickup_active) {
        // Require deliberate pot turn before taking over new mode's parameter
        if (abs(raw_adc - s_pot_entry_adc) >= POT_PICKUP_THRESHOLD) {
            s_pot_pickup_active = true;
            s_last_processed_adc = raw_adc;
        }
    }

    if (s_pot_pickup_active) {
        bool at_endpoint = ((raw_adc == 0 || raw_adc == 1023) && raw_adc != s_last_processed_adc);
        if (at_endpoint || abs(raw_adc - s_last_processed_adc) >= POT_DEADBAND) {
            s_last_processed_adc = raw_adc;
            float norm = (float)raw_adc / 1023.0f; // 0.0 to 1.0

            bool param_changed = false;

            switch (s_current_mode) {
                case MODE_MAG_PULSEWIDTH: {
                    // Logarithmic taper from 1 us to 100 us: pw = pw_min * (pw_max / pw_min)^norm
                    // Midpoint (norm = 0.5) -> 10 us; full CCW -> 1 us; full CW -> 100 us
                    float pw = MAG_PW_MIN_US * powf(MAG_PW_MAX_US / MAG_PW_MIN_US, norm);
                    setMagPulseWidth(pw);
                    param_changed = true;
                    break;
                }
                case MODE_MAG_FREQUENCY: {
                    // Logarithmic taper from 25 Hz (40 ms) to 250 Hz (4 ms): fq = 25 * 10^norm
                    // 0% -> 25 Hz (40 ms), 50% -> 79.1 Hz (12.6 ms), 100% -> 250 Hz (4 ms)
                    float fq = MAG_FREQ_MIN_HZ * powf(MAG_FREQ_MAX_HZ / MAG_FREQ_MIN_HZ, norm);
                    setMagFrequency(fq);
                    param_changed = true;
                    break;
                }
                case MODE_FLUX_EXCITATION: {
                    // Logarithmic taper from 10 Hz to 1 kHz: f = f_min * (f_max / f_min)^norm
                    // Midpoint (norm = 0.5) -> 100 Hz; full CCW -> 10 Hz; full CW -> 1000 Hz
                    float f_exc = FLUX_POT_FREQ_MIN_HZ * powf(FLUX_POT_FREQ_MAX_HZ / FLUX_POT_FREQ_MIN_HZ, norm);
                    setFluxExcitationFreq(f_exc);
                    param_changed = true;
                    break;
                }
                case MODE_FLUX_FEEDBACK: {
                    // Unipolar 10 kHz PWM on Pin 6: pot 0..10% -> 0% PWM, pot 10..100% -> 0..100% PWM
                    float duty = mapPotToFeedbackPWM(raw_adc);
                    setFluxFeedbackPWM(duty);
                    param_changed = true;
                    break;
                }
                case MODE_STANDBY:
                default:
                    // In standby, all outputs remain safely disabled
                    break;
            }
            (void)param_changed; // Pot adjusted smoothly without flooding serial terminal
        }
    }
}

