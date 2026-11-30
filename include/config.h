#pragma once
#include <Arduino.h>

// ============================================================================
// MagNiche - Hardware Configuration & Parameter Definitions
// Target: SparkFun Pro Micro 5V / 16MHz (ATmega32U4)
// ============================================================================

// ----------------------------------------------------------------------------
// PIN ASSIGNMENTS
// ----------------------------------------------------------------------------
// User Controls
#define PIN_POT               A0   // PF7 (Pin 18): Analog Potentiometer wiper (0-5V)
#define PIN_BUTTON            7    // PE6 (Pin 7):  SPST Momentary Pushbutton to GND
#define PIN_NEOPIXEL          8    // PB4 (Pin 8):  Single WS2812B NeoPixel Data In

// FluxGate Magnetometer DRV8833 Excitation & Demodulator Sync
#define PIN_DRV8833_IN1       9    // PB5 (Pin 9):  Phase A excitation square wave (F)
#define PIN_DRV8833_IN2       10   // PB6 (Pin 10): Phase B excitation square wave (F, 180 deg)
#define PIN_DRV8833_NSLEEP    4    // PD4 (Pin 4):  nSLEEP (HIGH=enabled, LOW=sleep)
#define PIN_FLUX_2F_SYNC      2    // PD1 (Pin 2):  In-sync 2F reference clock for sense coil demodulator

// FluxGate Magnetometer Feedback DC Current (Unipolar 10 kHz Timer3 PWM)
#define PIN_FEEDBACK_PWM      6    // PD7 (Pin 6):  Timer3 10.0 kHz PWM (0-100%)

// Magnetostrictive Nickel Wire Pulse Driver (Inverting Gate-Driver: Active-LOW, Pull-up enabled)
#define PIN_MOSFET_GATE       5    // PC6 (Pin 5):  Active-LOW pulsed drive to inverting gate driver

// ----------------------------------------------------------------------------
// OPERATING MODES & NEOPIXEL COLORS
// ----------------------------------------------------------------------------
enum OperatingMode {
    MODE_MAG_PULSEWIDTH = 0, // RED:    Magnetostrictive - Adjust Pulse Width (1 - 100 us, log taper)
    MODE_MAG_FREQUENCY  = 1, // GREEN:  Magnetostrictive - Adjust Repetition Period (4 - 40 ms / 25 - 250 Hz, log taper)
    MODE_FLUX_EXCITATION = 2,// BLUE:   FluxGate - Adjust DRV8833 Frequency (10 Hz - 20 kHz)
    MODE_FLUX_FEEDBACK   = 3,// YELLOW: FluxGate - Adjust Feedback PWM Duty (0 - 100%)
    MODE_STANDBY         = 4,// PURPLE: Standby / Safe Idle - All outputs disabled
    MODE_COUNT           = 5
};

// ----------------------------------------------------------------------------
// PARAMETER LIMITS & DEFAULTS
// ----------------------------------------------------------------------------
// Magnetostriction Limits
#define MAG_PW_MIN_US         1.0f     // Minimum pulse width in microseconds
#define MAG_PW_MAX_US         100.0f   // Maximum pulse width in microseconds
#define MAG_PW_DEFAULT_US     3.0f     // Default pulse width (power-up bench debug: 3.0 us)

#define MAG_FREQ_MIN_HZ       25.0f    // Minimum repetition frequency in Hz (40.0 ms period)
#define MAG_FREQ_MAX_HZ       250.0f   // Maximum repetition frequency in Hz (4.0 ms period)
#define MAG_FREQ_DEFAULT_HZ   100.0f   // Default repetition frequency (10.0 ms period)

#define MAG_MAX_DUTY_CYCLE    0.50f    // Safety clamp: maximum pulse width <= 50% period

// Bench debug option for RED/GREEN modes (Pin 5):
//   Commented out : Normal active-LOW pulses (1-100 us width) at set period (4-40 ms)
//   Uncommented   : Toggles Pin 5 every period -> 50% duty square wave with period = 2 * set_period
//                   (e.g. 10 ms setting -> 10 ms LOW / 10 ms HIGH -> 20 ms total period)
// #define TOGGLE_MOSFET

// FluxGate DRV8833 Limits
#define FLUX_FREQ_MIN_HZ       10.0f    // 10 Hz lower bound
#define FLUX_FREQ_MAX_HZ       20000.0f // 20 kHz upper bound (CLI)
#define FLUX_POT_FREQ_MIN_HZ   10.0f    // Potentiometer log-taper minimum (10 Hz)
#define FLUX_POT_FREQ_MAX_HZ   1000.0f  // Potentiometer log-taper maximum (1 kHz)
#define FLUX_FREQ_DEFAULT_HZ   160.0f   // Hardware debug default (160 Hz)
#define DRV8833_DEADTIME_TICKS 8       // ~500ns non-overlapping dead-time at 16MHz

// FluxGate Feedback Limits (Unipolar 10 kHz Timer3 PWM on Pin 6: 0% to 100%)
#define FLUX_FB_PWM_FREQ_HZ      10000UL // 10.00 kHz independent Timer3 PWM carrier for nulling coil
#define FLUX_PWM_MIN_DUTY        0.0f    // 0% DC duty cycle (solid LOW)
#define FLUX_PWM_MAX_DUTY        100.0f  // 100% DC duty cycle (solid HIGH)
#define FLUX_PWM_DEFAULT_DUTY    0.0f    // Default 0% (quiescent null)
#define FLUX_FB_POT_ZERO_ADC     102     // 0%..10% of 10-bit ADC full scale (0..102) -> 0% PWM

// ----------------------------------------------------------------------------
// UI & CONTROL TUNING
// ----------------------------------------------------------------------------
#define BUTTON_DEBOUNCE_MS    40       // Milliseconds for debounce lockout
#define BUTTON_RESET_HOLD_MS  1000     // Hold button >= 1.0 s -> 10x fast red blink & MCU reset
#define NEOPIXEL_BRIGHTNESS   45       // Comfortable lab bench LED brightness (0-255)
#define POT_DEADBAND          3        // ADC counts to ignore wiper noise while keeping smooth sweeps
#define POT_PICKUP_THRESHOLD  50       // ADC counts (~5% rotation) of deliberate movement before pot takeover
#define SERIAL_BAUD_RATE      115200   // USB CDC baud rate

