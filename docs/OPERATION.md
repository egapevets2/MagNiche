# MagNiche: Dual Niche Magnetic Signal Generator
## Comprehensive Operations Manual & Bench Guide
**Target Platform:** SparkFun Pro Micro 5V / 16MHz (Microchip ATmega32U4)  
**Firmware Version:** 1.0  
**Project:** MagNiche Signal Generator for Oscilloscope Analysis

---

## 1. Executive Summary & Architecture

The **MagNiche** instrument is a dual-purpose laboratory signal generator built on the ATmega32U4 microcontroller. It provides low-noise, crystal-accurate excitation signals for exploring two niche electromagnetic phenomena:
1. **Magnetostrictive Stress Waves in Nickel Wire**: High-current pulsed excitation via a logic-level Power MOSFET to launch longitudinal or torsional acoustic wave packets along ferromagnetic wire.
2. **Billingsley-Type Second-Harmonic Fluxgate Magnetometry**: Symmetrical push-pull AC saturation excitation via a DRV8833 dual H-bridge, combined with high-frequency PWM filtered to DC for closed-loop ambient magnetic field nulling.

The ATmega32U4 functions exclusively as an **active signal source** optimized for bench oscilloscopes. All detection, wave packet interpretation, time-of-flight calculation, and harmonic balance are performed visually by the researcher using an oscilloscope.

```mermaid
flowchart TD
    subgraph UI ["User Interface"]
        POT["Analog Potentiometer\n(Pin A0)"]
        BTN["SPST Button\n(Pin 7)"]
        NEO["WS2812B NeoPixel\n(Pin 8)"]
    end

    subgraph MCU ["ATmega32U4 Signal Engine"]
        FSM["Mode State Machine\n{R, G, B, Y, P}"]
        T1["Timer1 CTC State Machine\n(Pins 9, 10 @ F & Pin 2 @ 2F)"]
        T3["Timer3 10 kHz PWM\n(Pin 6)"]
        PE["Precision Pulse Engine\n(Pin 5, Active-LOW)"]
    end

    subgraph Power ["Power & Drivers"]
        DRV["DRV8833 H-Bridge Ch A\n(IN1, IN2, nSLEEP)"]
        DEMOD["Sense Coil Demodulator\n(2F Sync Clock)"]
        RC["RC Low-Pass Filter"]
        MOS["Inverting Gate Driver\n+ Power N-MOSFET"]
    end

    subgraph Apparatus ["Physics Hardware"]
        EXC["Fluxgate Excitation Winding\n(Deep Core Saturation)"]
        FBC["Fluxgate Feedback Coil\n(Field Nulling Bias)"]
        NI["Nickel Wire\n(Acoustic Pulse Launch)"]
    end

    BTN -->|Cycle Mode| FSM
    POT -->|Parameter Set| FSM
    FSM -->|Color Status| NEO
    FSM -->|Blue: 10Hz-1kHz Pot / 20kHz CLI| T1
    FSM -->|Yellow: 0-100% @ 10kHz| T3
    FSM -->|Red/Green: 1-100us / 4-40ms| PE

    T1 -->|F: Pins 9 & 10| DRV --> EXC
    T1 -->|2F: Pin 2| DEMOD
    T3 --> RC --> FBC
    PE --> MOS --> NI
```

---

## 2. Hardware Pinout & Circuit Interconnects

### 2.1 Complete Pinout Table

| Pro Micro Pin | ATmega32U4 Port | Hardware Connection | Electrical Characteristics | Function |
|---|---|---|---|---|
| **A0** (Pin 18) | `PF7` | **Potentiometer Wiper** | 0.0V – 5.0V Analog In | Real-time parameter tuning |
| **Pin 7** | `PE6` | **SPST Button** | Active-LOW, Internal Pull-Up | Debounced mode stepper |
| **Pin 8** | `PB4` | **NeoPixel DIN** | 5V NRZ Data stream | WS2812B Single RGB LED |
| **Pin 9** | `PB5` (OC1A) | **DRV8833 IN1** | Phase A Push-Pull (0–5V) | Symmetrical AC Excitation ($F$) |
| **Pin 10** | `PB6` (OC1B) | **DRV8833 IN2** | Phase B Push-Pull (0–5V) | Symmetrical AC Excitation ($F$, 180°) |
| **Pin 2** | `PD1` | **Demod Sync 2F** | 5V Square Wave ($2F$) | Synchronous 2X reference clock for sense demodulator |
| **Pin 4** | `PD4` | **DRV8833 nSLEEP** | Active-HIGH Logic Output | Driver Enable / Sleep control |
| **Pin 6** | `PD7` | **Fluxgate Feedback** | 10.0 kHz Timer3 PWM (0–100%) | Unipolar DC nulling PWM (0–10% pot = 0%) |
| **Pin 5** | `PC6` | **Inverting Gate Driver** | Active-LOW, Pull-up enabled (Idle HIGH) | Precision active-LOW pulse to inverting driver |
| **VCC** | VCC | **Logic Rail** | 5.0V DC Regulated | Logic and NeoPixel power |
| **GND** | GND | **System Ground** | 0V Reference | Common Star Ground |

---

### 2.2 Driver Schematics & Circuit Interfacing

#### A. Magnetostrictive Nickel Wire Driver
Connect an inverting gate driver (e.g., TC4428, TC4427, MCP1402, or discrete inverting stage) between Pin 5 and the power N-MOSFET gate. Pin 5 operates **active-LOW** with the microcontroller's internal pull-up enabled:
```
                +12V to +24V (High Current Pulse Supply)
                      |
                      +------- [Current Limiting Resistor / Inductor]
                      |
                 [Nickel Wire] (Magnetostrictive Delay Line)
                      |
                      +------- Oscilloscope Channel 1 (Drain Pulse)
                      |
                   D |---| 
                     |   |  Power N-MOSFET (Logic Level)
                     |---|
                   S   |
                      === GND (Star Ground)
                       |
               +-------+
               |
  Pro Micro   |      +---------------------+
  Pin 5 ------+----->| IN             OUT  |-----> Gate of Power N-MOSFET
  (Active-LOW        | Inverting Driver    |
   Internal Pull-up) | GND             VCC |<---- +12V / +5V Driver Rail
                     +---------------------+
                                |
                               === GND
```
* **Quiescent / Idle State:** Pin 5 is held **HIGH** (+5V), causing the inverting driver to hold the MOSFET gate **LOW (0V / OFF)**.
* **Active Pulse:** Pin 5 drops **LOW** (0V) for the programmed duration $\tau$ ($1 - 100\text{ }\mu\text{s}$), causing the inverting driver to pull the MOSFET gate **HIGH (VCC / ON)** to pulse the nickel wire.
* **Boot Safety:** Microcontroller initializes internal pull-up *before* asserting output mode to prevent any transient LOW glitch at boot.

#### B. DRV8833 Fluxgate Excitation & 2F Demodulator Connection
```
  Pro Micro Pin 9  ----------------> DRV8833 IN1 (Phase A @ F)
  Pro Micro Pin 10 ----------------> DRV8833 IN2 (Phase B @ F, 180 deg)
  Pro Micro Pin 4  ----------------> DRV8833 nSLEEP
  Pro Micro Pin 2  ----------------> Sense Coil Synchronous Demodulator (2F)
  5V Logic         ----------------> DRV8833 VINT / VCC
  Excitation Supply (VM: 5V - 10V) -> DRV8833 VM
  GND              ----------------> DRV8833 GND

  DRV8833 OUT1 ---------------------\
                                     [Excitation Toroid / Bobbin]
  DRV8833 OUT2 ---------------------/
```

#### C. Billingsley Feedback DC Bias Filter (10.0 kHz Timer3 PWM)
```
  Pro Micro Pin 6 (Timer3 10.0 kHz PWM, 0-100%)
        |
      [ R ]
        |
        +------------+-----------------> To Feedback Nulling Coil
        |            |
     [ C ]           |
        |          Scope Ch 2 (DC Level Monitor)
       === GND
```
* **Pot 0%–10% full scale (ADC 0–102):** `0.0%` PWM (Pin 6 solid `LOW`).
* **Pot 10%–100% full scale (ADC 103–1023):** Linear `0.0%` to `100.0%` PWM at **10.00 kHz** (1600 ticks/period on independent Timer3).

---

## 3. Operating Modes & UI State Machine

Pressing and releasing the momentary pushbutton (short press, $< 1\text{ s}$) advances through the **5-state cyclical ring**. Holding the pushbutton down continuously for **$\ge 1.0\text{ s}$** safely disables all outputs, blinks the NeoPixel **RED 10 times quickly**, and executes a hardware Watchdog reset to restore all parameters to their standard power-up defaults.

```
[RED]  ──>  [GREEN]  ──>  [BLUE]  ──>  [YELLOW]  ──>  [PURPLE]  ──>  [RED]
```

```mermaid
stateDiagram-v2
    direction LR
    RED: RED\nMag: Pulse Width
    GREEN: GREEN\nMag: Frequency
    BLUE: BLUE\nFlux: Excitation Freq
    YELLOW: YELLOW\nFlux: Feedback PWM
    PURPLE: PURPLE\nStandby / Safe Bench

    [*] --> BLUE
    BLUE --> YELLOW: Button Press
    YELLOW --> PURPLE: Button Press
    PURPLE --> RED: Button Press
    RED --> GREEN: Button Press
    GREEN --> BLUE: Button Press
```

---

### 3.1 Mode Detailed Specifications

#### State 1: RED — Magnetostrictive Pulse Width
* **NeoPixel:** Solid Red (`#FF0000`)
* **Hardware State:** Magnetostriction MOSFET active; DRV8833 sleeping (`nSLEEP=0`); Feedback PWM 0V.
* **Potentiometer Function:** Varies gate pulse duration $\tau$ from **$1.0\text{ }\mu\text{s}$ to $100.0\text{ }\mu\text{s}$**.
* **Mapping Curve:** Logarithmic taper:
  $$\tau = 1.0 \cdot \left(\frac{100.0}{1.0}\right)^{\frac{\text{ADC}}{1023}} = 10^{2 \cdot \frac{\text{ADC}}{1023}}\text{ }\mu\text{s}$$
  Midpoint ($\text{ADC} \approx 512$) corresponds to **$10.0\text{ }\mu\text{s}$**, giving two equal logarithmic decades ($1 - 10\text{ }\mu\text{s}$ and $10 - 100\text{ }\mu\text{s}$) for fine microsecond tuning in the acoustic transit range.
* **Safety Duty Clamp:** Hardware automatically enforces:
  $$\tau_{actual} \le \min\left(\tau_{set},\, 0.50 \cdot T_{period}\right)$$
  Preventing continuous DC short-circuit conditions (at the $100\text{ }\mu\text{s}$ max pulse width and $250\text{ Hz}$ / $4.0\text{ ms}$ fastest period, duty cycle is at most $2.5\%$).

#### State 2: GREEN — Magnetostrictive Repetition Period / Frequency
* **NeoPixel:** Solid Green (`#00FF00`)
* **Hardware State:** Magnetostriction MOSFET active with currently stored pulse width; DRV8833 sleeping.
* **Potentiometer Function:** Varies repetition period from **$40.0\text{ ms}$ ($25.0\text{ Hz}$) to $4.0\text{ ms}$ ($250.0\text{ Hz}$)**.
* **Mapping Curve:** Single-decade logarithmic taper:
  $$f_{rep} = 25.0 \cdot \left(\frac{250.0}{25.0}\right)^{\frac{\text{ADC}}{1023}} = 25.0 \cdot 10^{\frac{\text{ADC}}{1023}}\text{ Hz} \qquad \left(T_{period} = \frac{40.0}{10^{\frac{\text{ADC}}{1023}}}\text{ ms}\right)$$
  Full CCW ($0\%$) = **$40.0\text{ ms}$** ($25.0\text{ Hz}$), midpoint ($50\%$) = **$12.6\text{ ms}$** ($79.1\text{ Hz}$), full CW ($100\%$) = **$4.0\text{ ms}$** ($250.0\text{ Hz}$).

#### State 3: BLUE — Fluxgate DRV8833 Excitation Frequency *(Active Boot Default)*
* **NeoPixel:** Solid Blue (`#0000FF`)
* **Hardware State:** DRV8833 awake (`nSLEEP=1`); Timer1 CTC 4-step ISR state machine active on Pins 9, 10 ($F$) and Pin 2 ($2F$); Feedback PWM active at stored duty cycle. **Bench Hardware Debugging:** In addition, Pin 5 simultaneously outputs active-LOW $3.0\text{ }\mu\text{s}$ pulses at $100.0\text{ Hz}$ rate directly upon boot/reset.
* **Potentiometer Function:** Adjusts excitation frequency $f_{exc}$ from **$10.0\text{ Hz}$ to $1.0\text{ kHz}$** using a **logarithmic taper** (boots at **$160.0\text{ Hz}$** / **$320.0\text{ Hz}$** 2F sync and holds via soft-takeover until the knob is turned by $\sim 5\%$):
  $$f_{exc} = 10 \cdot \left(\frac{1000}{10}\right)^{\frac{\text{ADC}}{1023}} = 10 \cdot 10^{2 \cdot \frac{\text{ADC}}{1023}}$$
  Midpoint ($\text{ADC} \approx 512$) corresponds to **$100.0\text{ Hz}$**, giving two equal logarithmic decades ($10 - 100\text{ Hz}$ and $100 - 1000\text{ Hz}$) for fine tuning near core saturation.
* **Serial CLI Override:** `flux_f <val>` supports the full Timer1 range of **$10.0\text{ Hz}$ to $20.0\text{ kHz}$**.
* **Waveform Quality:** Symmetric 50% push-pull square wave at $F$ across Pins 9 & 10 with break-before-make switching order, phase-locked to a 50% duty square wave at $2F$ on Pin 2.

#### State 4: YELLOW — Fluxgate Feedback DC PWM
* **NeoPixel:** Solid Yellow (`#FFB400`)
* **Hardware State:** DRV8833 Channel A continuous excitation at stored frequency; Pin 6 active with unipolar **10.00 kHz Timer3 PWM**; Pin 5 clamped HIGH (MOSFET OFF).
* **Potentiometer Function:** Adjusts Pin 6 duty cycle from **0.0% to 100.0%** (pot from **0% to 10% full scale** outputs **0% PWM**, then **10% to 100% full scale** scales linearly from **0% to 100% PWM**).
* **Resolution:** ~1550 discrete levels at **10.00 kHz** carrier frequency (independent 16-bit Timer3, completely decoupled from Timer1 toroid excitation and Timer0 `millis()`).
* **Purpose:** Drives opposing DC magnetic flux through the Billingsley feedback winding to null the secondary 2nd-harmonic signal to zero.

#### State 5: PURPLE — Safe Standby / Bench Rest
* **NeoPixel:** Solid Purple (`#B400FF`)
* **Hardware State:** **ALL DRIVERS IN SAFE DE-ENERGIZED STATE.**
  * Pin 5 (Inverting Gate Driver): **5.0V (Idle HIGH)** -> Inverting driver holds MOSFET Gate at **0.0V (OFF)**
  * Pins 9 & 10 (DRV8833 IN1/IN2): 0.0V
  * Pin 2 (2F Demod Sync): 0.0V
  * Pin 4 (DRV8833 nSLEEP): 0.0V (driver power stage disabled in low-power sleep)
  * Pin 6 (Feedback PWM): 0.0V
* **Purpose:** Allows hands-on probe re-positioning, wiring modifications, temperature cooling, and measuring oscilloscope quiescent noise floors without disconnecting power supplies.

---

### 3.2 Potentiometer Soft Takeover ("Pickup") Algorithm
To prevent abrasive parameter jumping when rotating between modes with a single potentiometer:
1. Upon entering a new mode, the potentiometer's entry position is captured: $\text{ADC}_{entry}$.
2. The active parameter remains locked at its saved memory setting.
3. The software requires a deliberate physical movement threshold ($\Delta \ge 50\text{ ADC counts}$, $\approx 5\%$ rotation, with a $3$-count noise deadband and non-blocking 4-sample hardware ADC polling every $20\text{ ms}$) before taking control of the active parameter.
4. Once unlocked, parameter tracking is smooth and real-time.

---

## 4. Oscilloscope Probing & Measurement Protocols

### 4.1 Magnetostriction & Delay-Line Pulse Echoes

```
[Pro Micro Pin 5] ---> [Inverting Gate Driver] ---> Gate of N-MOSFET (Ch 1 Trigger)
                                                         |
                                                    [Nickel Wire] <=== Current Pulse Launches Strain Wave
                                                         |
[Acoustic Sensor Coil/Piezo] ---------------------- Scope Channel 2 (Echo Detection)
```

1. **Oscilloscope Configuration:**
   * **Channel 1:** Connect $10\times$ probe to MOSFET Gate (after driver) or Pin 5 (microcontroller output). Set vertical scale to $2\text{ V/div}$.
   * **Trigger:**
     * If probing **MOSFET Gate (after driver)**: Set trigger source to **Channel 1, Rising Edge**, Normal Trigger Mode.
     * If probing **Pin 5 directly**: Set trigger source to **Channel 1, Falling Edge** (active-LOW pulse).
   * **Channel 2:** Connect to pickup coil or piezo sensor wrapped around the nickel wire. Set vertical scale to $10\text{ mV/div} - 50\text{ mV/div}$ AC coupled.
   * **Timebase:** Set to $20\text{ }\mu\text{s/div} - 50\text{ }\mu\text{s/div}$.
2. **Measurement Procedure:**
   * Enter **RED Mode**: Set pulse width to approximately $15\text{ }\mu\text{s} - 30\text{ }\mu\text{s}$.
   * Enter **GREEN Mode**: Set repetition rate to $25\text{ Hz} - 50\text{ Hz}$ ($40\text{ ms} - 20\text{ ms}$ period).
   * Observe the acoustic propagation delay $\Delta t$ on Channel 2 relative to Channel 1.
   * Calculate velocity of sound in nickel:
     $$v_{acoustic} = \frac{\text{Distance between launch and pickup (m)}}{\Delta t\text{ (s)}} \approx 4800\text{ m/s (longitudinal)}$$
   * Vary the pulse width in **RED Mode** to find the acoustic resonance peak where pulse width matches half the transducer acoustic transit time.

---

### 4.2 Fluxgate Magnetometer & Billingsley Nulling

```
[Pro Micro Pin 9 (IN1)]  ---> DRV8833 IN1 ---> [OUT1] ----\  Symmetrical Drive (F)
[Pro Micro Pin 10 (IN2)] ---> DRV8833 IN2 ---> [OUT2] ----/  [Excitation Coil]

[Pro Micro Pin 2 (2F)]   ---> [Sense Demodulator Switch]     (Lockstep 2F Reference)
[Pro Micro Pin 6]        ---> [RC Low-Pass Filter] --------> [Feedback Coil]

[Secondary Sense Winding] --------------------------------> Scope Channel 2 (or Demod Input)
[Pro Micro Pin 9 Reference] ------------------------------> Scope Channel 1 (Trigger)
```

1. **Oscilloscope Configuration:**
   * **Channel 1:** Connect to Pin 9 (DRV8833 Phase A @ $F$). Set to $2\text{ V/div}$, DC coupled.
   * **Trigger:** Set trigger source to **Channel 1, Rising Edge**.
   * **Channel 2:** Connect to secondary sense winding (or demodulated output). Set vertical scale to $20\text{ mV/div} - 100\text{ mV/div}$, AC coupled.
   * **Channel 3 (optional):** Connect to **Pin 2** ($2F$ Sync clock) to verify phase-locked synchronous demodulator timing relative to Pin 9.
   * **Timebase:** Set to $1\text{ ms/div}$ (for default $160\text{ Hz}$ excitation / $320\text{ Hz}$ demod) or $20\text{ }\mu\text{s/div}$ (for $10\text{ kHz}$ excitation).
2. **Harmonic Analysis & Field Nulling:**
   * In **BLUE Mode**, boot defaults to **$160\text{ Hz}$** ($2F = 320\text{ Hz}$), or tune via `flux_f <val>` anywhere in **$10\text{ Hz} - 20\text{ kHz}$**.
   * In zero ambient field, the secondary waveform contains only odd harmonics ($1f, 3f, 5f\dots$).
   * Bring a small permanent magnet near the sensor: the symmetry collapses and a prominent **$2f$ (second harmonic, e.g. $320\text{ Hz}$ at $160\text{ Hz}$ drive)** signal appears on Channel 2.
   * Switch to **YELLOW Mode**: Turn the potentiometer (or send `flux_fb <pct>`) to adjust the DC feedback current.
   * Observe the $2f$ envelope shrinking on Channel 2 until it reaches **total null**.
   * The potentiometer position / PWM duty cycle at null is directly proportional to the external magnetic field vector component along the sensor axis!

---

## 5. Firmware Architecture & Timer Design

### 5.1 Timer Allocation Matrix

| Timer | Peripheral Mode | Target Pins | Characteristics |
|---|---|---|---|
| **Timer0** (8-bit) | Fast PWM | Internal | Preserved for Arduino `millis()` and `micros()` timekeeping |
| **Timer1** (16-bit) | CTC (Mode 4, `WGM12`) | **Pins 9, 10 & 2** | 4-step ISR state machine at $4F$ driving `IN1`/`IN2` ($F$) and `2F Sync` ($2F$) in phase lock |
| **Timer3** (16-bit) | CTC (Mode 4, `WGM32`) | **Pin 6** (`PD7`) | Independent 10.00 kHz unipolar PWM (`OCR3A=1599`, 1600 ticks/period) for DC nulling feedback |
| **Timer4** (10-bit HS) | Unmodified | Available | Spares reserved |

### 5.2 Timer1 State-Machine Mathematics ($10\text{ Hz} - 20\text{ kHz}$)
Timer1 runs in CTC Mode 4 (`TOP = OCR1A`) with automatic prescaler selection ($N = 8$ for $f_{exc} < 65\text{ Hz}$, $N = 1$ for $f_{exc} \ge 65\text{ Hz}$) and `TIMER1_COMPA_vect` firing at **$4 \times F$**:
$$f_{int} = 4 \cdot f_{exc} = \frac{F_{CPU}}{N \cdot (OCR1A + 1)}$$
$$OCR1A = \text{round}\left(\frac{16,000,000}{N \cdot 4 \cdot f_{exc}}\right) - 1$$
* At $10\text{ Hz}$ ($2F = 20\text{ Hz}$, $N=8$): $f_{int} = 40\text{ Hz} \implies OCR1A = 49999$
* At $160\text{ Hz}$ ($2F = 320\text{ Hz}$, $N=1$): $f_{int} = 640\text{ Hz} \implies OCR1A = 24999$
* At $20.0\text{ kHz}$ ($2F = 40.0\text{ kHz}$, $N=1$): $f_{int} = 80\text{ kHz} \implies OCR1A = 199$

Each cycle advances through 4 quadrant states:
* **Step 0 ($0^\circ$):** `IN2 = LOW` then `IN1 = HIGH`, `2F = HIGH`
* **Step 1 ($90^\circ$):** `2F = LOW`
* **Step 2 ($180^\circ$):** `IN1 = LOW` then `IN2 = HIGH`, `2F = HIGH`
* **Step 3 ($270^\circ$):** `2F = LOW`

Because `IN2` / `IN1` are cleared before the complementary leg is raised (break-before-make) and direct port registers (`PORTB`, `PORTD`) toggle in single instructions, both $F$ and $2F$ remain in tight phase lock.

---

## 6. Serial Telemetry & Interactive Development CLI

The ATmega32U4 provides a non-blocking interactive serial command line interface (CLI) and real-time telemetry over native USB CDC at **115200 baud**.

### 6.1 Available Serial Commands

| Command | Arguments | Example | Description |
|---|---|---|---|
| `flux` | *none* | `flux` | Sets up and activates FluxGate driving mode (`nSLEEP=HIGH`, Timer1 active, LED: BLUE). |
| `flux_f` | `<frequency>` | `flux_f 160`<br>`flux_f 12.5k` | Sets DRV8833 excitation frequency (**10 Hz to 20000 Hz**; 2F pin tracks at $2\times$). Omitting argument prints current frequency. |
| `flux_fb` | `<duty_pct>` | `flux_fb 35.5` | Sets feedback DC PWM duty cycle (0.0% to 100.0%). |
| `mag` | *none* | `mag` | Sets up and activates Magnetostrictive mode (MOSFET Gate active, LED: RED). |
| `mag_pw` | `<microseconds>` | `mag_pw 45.0` | Sets pulse width in $\mu\text{s}$ (1.0 to 100.0 $\mu\text{s}$). |
| `mag_f` | `<frequency>` | `mag_f 100` | Sets pulse repetition frequency (25.0 to 250.0 Hz, i.e., 40.0 to 4.0 ms period). |
| `standby` / `stop` | *none* | `standby` | Forces all generator outputs LOW and sleeps DRV8833 (LED: PURPLE). |
| `status` | *none* | `status` | Displays full system parameters and hardware state. |
| `help` / `?` | *none* | `help` | Prints the serial CLI command reference. |

* **Flexible Syntax:** Arguments can be separated by spaces, `=`, or `:` (e.g. `flux_f 10000`, `flux_f=10k`, or `flux_f: 12500`).
* **Unit Recognition:** Frequencies accept numeric values or `k` / `K` suffixes (e.g. `8k` = 8000 Hz, `12.5k` = 12500 Hz).

### 6.2 Example Terminal Session

```text
MagNiche> flux
[OK] FluxGate driving mode ACTIVE (DRV8833 Pins D9/D10, nSLEEP Pin D4=HIGH)
     Excitation Freq: 160.0 Hz | Feedback PWM: 0.0 %
MagNiche> flux_f 12.5k
[OK] FluxGate excitation frequency set to: 12500.00 Hz (Period: 80.00 us)
     Synchronous 2F Demod (Pin D2): 25000.00 Hz (Period: 40.00 us)
MagNiche> status

------------------------------------------------------------
[MODE: BLUE] FluxGate - Adjusting EXCITATION FREQ (10 Hz - 20 kHz)
  >> Magnetostriction (MOSFET Gate Pin D5): ACTIVE @ 3.00 us, 100.00 Hz (Active-LOW)
  >> FluxGate Excitation (DRV8833 Pins D9/D10): ACTIVE @ 12.500 kHz
  >> Sense Demod Sync 2F (Pin D2)             : ACTIVE @ 25.000 kHz
     Feedback DC PWM (Pin D6, 10.0 kHz)    : 0.00 %
------------------------------------------------------------
MagNiche> 
```

---

## 7. Bench Oscilloscope Verification Test Plan

This test plan verifies every Pro Micro output pin, NeoPixel state, pushbutton transition, and potentiometer response across all five operating modes in their boot sequence: **`BLUE` → `YELLOW` → `PURPLE` → `RED` → `GREEN`**.

### 7.1 Prerequisites & Common Oscilloscope Setup
* **Power & Ground:** Connect Pro Micro via USB (5 V logic rail). Clip all oscilloscope probe ground leads to a single **Pro Micro `GND`** pin.
* **UI Elements Connected:**
  * NeoPixel `DIN` → **Pin 8** (+5 V / GND)
  * Potentiometer wiper → **Pin A0** (+5 V / GND)
  * SPST momentary pushbutton → **Pin 7** to `GND`
* **Vertical Scale:** Set all active logic channels to **2 V/div**, DC coupled, $10\times$ probe attenuation. Logic `LOW` should read $\approx 0.0\text{ V}$ and logic `HIGH` should read $\approx 5.0\text{ V}$.
* **Soft Takeover Reminder:** Whenever entering a mode that uses the potentiometer (**BLUE**, **YELLOW**, **RED**, **GREEN**), rotate the knob by at least **~5%** (`50` ADC counts) to trigger soft-pickup before expecting live parameter tracking.

---

### 7.2 Mode 1: `BLUE` — FluxGate Excitation *(Power-Up Default)*

1. **Enter Mode:** Power on or reset the Pro Micro (boots directly into `BLUE`).
2. **Visual Check:** Confirm NeoPixel LED is solid **BLUE**.
3. **Probe FluxGate Excitation & 2F Sync:**
   * **Ch 1 → Pin 9 (`IN1`)**, **Ch 2 → Pin 10 (`IN2`)**, **Ch 3 → Pin 2 (`2F Sync`)**, **Ch 4 → Pin 4 (`nSLEEP`)** (or probe sequentially with a 2-channel scope).
   * **Timebase:** `2 ms/div` | **Trigger:** Ch 1, Rising Edge, `2.5 V`.
   * **Expected Waveforms:**
     * **Pin 9 (`IN1`):** $160.0\text{ Hz}$ ($6.25\text{ ms}$ period), $50\%$ duty cycle, $0 - 5\text{ V}$ square wave.
     * **Pin 10 (`IN2`):** $160.0\text{ Hz}$, $50\%$ duty cycle, exact $180^\circ$ complement of Pin 9 (never both `HIGH` simultaneously).
     * **Pin 2 (`2F Sync`):** $320.0\text{ Hz}$ ($3.125\text{ ms}$ period), $50\%$ duty cycle, rising edges phase-locked to both the rising and falling edges of Pin 9.
     * **Pin 4 (`nSLEEP`):** Solid **HIGH** ($\approx 5.0\text{ V}$).
4. **Probe Feedback & Boot-Default Magnetostriction:**
   * **Pin 6 (`Feedback PWM`):** Solid **LOW** ($0\text{ V}$) at boot default (`0%`).
   * **Pin 5 (`Inverting Gate Driver`):** Change timebase to `2 us/div` (and `5 ms/div` to check period); trigger **Falling Edge** at `2.5 V`.
     * **Expected:** Idle **HIGH** ($5.0\text{ V}$), pulsing **LOW** ($0\text{ V}$) for **$\approx 3.0\text{ }\mu\text{s}$** every **$10.0\text{ ms}$** ($100.0\text{ Hz}$).
5. **Potentiometer Log-Taper Frequency Sweep Check ($10\text{ Hz} - 1\text{ kHz}$):**
   * Turn the potentiometer by $>5\%$ to trigger soft pickup, then sweep from full CCW to full CW (adjust timebase from `25 ms/div` down to `500 us/div`):
     * **Full CCW:** **Pins 9 & 10** drop to **$10.0\text{ Hz}$** ($100\text{ ms}$ period); **Pin 2 (`2F`)** tracks at **$20.0\text{ Hz}$**.
     * **Midpoint (~50%):** **Pins 9 & 10** read **$\approx 100\text{ Hz}$** ($10\text{ ms}$ period); **Pin 2** tracks at **$\approx 200\text{ Hz}$** (verifying logarithmic taper).
     * **Full CW:** **Pins 9 & 10** rise to **$1.00\text{ kHz}$** ($1.0\text{ ms}$ period); **Pin 2** tracks at **$2.00\text{ kHz}$**.
   * Confirm **Pin 6** remains unchanged ($0\text{ V}$) throughout the sweep.

---

### 7.3 Mode 2: `YELLOW` — FluxGate Feedback DC PWM

1. **Enter Mode:** Press the pushbutton once (`BLUE` → `YELLOW`).
2. **Visual Check:** Confirm NeoPixel LED changes to solid **YELLOW**.
3. **Probe FluxGate Carrier & Inactive Magnetostriction:**
   * Confirm **Pins 9 & 10** continue running at the stored `BLUE` excitation frequency ($160.0\text{ Hz}$ boot default), **Pin 2** at $2\times$ that frequency ($320.0\text{ Hz}$ default), and **Pin 4 (`nSLEEP`)** remains **HIGH** ($5.0\text{ V}$).
   * Confirm **Pin 5** stops pulsing and stays clamped solid **HIGH** ($5.0\text{ V}$, holding the external MOSFET gate OFF).
4. **Probe Feedback PWM on Pin 6:**
   * **Ch 1 → Pin 6 (`PD7`)** | **Timebase:** `20 us/div` | **Trigger:** Ch 1, Rising Edge, `2.5 V`.
   * **Pot 0%–10% Deadzone Check:** Turn the pot fully CCW (0%) and slowly up toward ~10% rotation (after triggering soft pickup).
     * **Expected:** **Pin 6** remains solid **LOW** ($0.0\text{ V}$, `0%` PWM) throughout the bottom 10% of pot travel.
   * **Pot 10%–100% Sweep Check:** Continue turning the pot CW from ~10% to 100%.
     * **Expected:** Clean **$10.00\text{ kHz}$** ($100.0\text{ }\mu\text{s}$ period) square wave whose high-time sweeps smoothly from **$\sim 1.5\text{ }\mu\text{s}$** up to **$\sim 98.5\text{ }\mu\text{s}$**, then locks solid **HIGH** ($5.0\text{ V}$, `100%`) at full CW.
   * **Independence Check:** Confirm **Pins 9 & 10** remain fixed at their stored `BLUE` frequency throughout the entire Pin 6 duty sweep.

---

### 7.4 Mode 3: `PURPLE` — Safe Standby / Bench Rest

1. **Enter Mode:** Press the pushbutton once (`YELLOW` → `PURPLE`).
2. **Visual Check:** Confirm NeoPixel LED changes to solid **PURPLE**.
3. **Probe All Output Pins (DC / `10 ms/div`, Auto Trigger):**
   * **Pin 9 (`IN1`):** Solid **LOW** ($0.0\text{ V}$) — no toggling.
   * **Pin 10 (`IN2`):** Solid **LOW** ($0.0\text{ V}$) — no toggling.
   * **Pin 2 (`2F Sync`):** Solid **LOW** ($0.0\text{ V}$).
   * **Pin 4 (`nSLEEP`):** Solid **LOW** ($0.0\text{ V}$, DRV8833 in sleep).
   * **Pin 6 (`Feedback PWM`):** Solid **LOW** ($0.0\text{ V}$).
   * **Pin 5 (`Inverting Gate Driver`):** Solid **HIGH** ($5.0\text{ V}$) — idle HIGH so inverting driver holds MOSFET gate at $0\text{ V}$.
4. **Potentiometer Check:** Rotate the pot across full travel; confirm all outputs remain completely static.

---

### 7.5 Mode 4: `RED` — Magnetostrictive Pulse Width

1. **Enter Mode:** Press the pushbutton once (`PURPLE` → `RED`).
2. **Visual Check:** Confirm NeoPixel LED changes to solid **RED**.
3. **Verify FluxGate Outputs Stay Off:**
   * Confirm **Pins 9, 10, 2, 4, and 6** all remain solid **LOW** ($0.0\text{ V}$).
4. **Probe Active-LOW Pulse Width on Pin 5:**
   * **Ch 1 → Pin 5 (`PC6`)** | **Trigger:** Ch 1, **Falling Edge**, `2.5 V`, Normal Mode.
   * *(If probing after the inverting gate driver at the MOSFET gate, trigger on **Rising Edge** instead.)*
   * **Initial Boot Value Check (before moving pot):** At `2 us/div`, verify a **$3.0\text{ }\mu\text{s}$** low-going pulse repeating every $10.0\text{ ms}$ ($100.0\text{ Hz}$).
   * **Pot Sweep Check (Log Taper, $1.0 - 100.0\text{ }\mu\text{s}$):** Turn pot $>5\%$ to trigger soft pickup, then sweep from full CCW to full CW (adjust timebase from `1 us/div` to `20 us/div` as width grows):
     * **Full CCW:** Pulse width narrows to **$\approx 1.0\text{ }\mu\text{s}$**.
     * **Mid-travel (~50%):** Pulse width reads **$\approx 10.0\text{ }\mu\text{s}$** (verifying logarithmic taper across two decades: $1 - 10\text{ }\mu\text{s}$ and $10 - 100\text{ }\mu\text{s}$).
     * **Full CW:** Pulse width widens up to **$100.0\text{ }\mu\text{s}$**.
     * **Period Stability:** Confirm repetition frequency stays constant while sweeping pulse width.

---

### 7.6 Mode 5: `GREEN` — Magnetostrictive Repetition Frequency

1. **Enter Mode:** Press the pushbutton once (`RED` → `GREEN`).
2. **Visual Check:** Confirm NeoPixel LED changes to solid **GREEN**.
3. **Verify FluxGate Outputs Stay Off:**
   * Confirm **Pins 9, 10, 2, 4, and 6** remain solid **LOW** ($0.0\text{ V}$).
4. **Probe Repetition Frequency on Pin 5:**
   * **Ch 1 → Pin 5 (`PC6`)** | **Trigger:** Ch 1, **Falling Edge**, `2.5 V`.
   * **Pot Sweep Check (Log Taper, $4.0 - 40.0\text{ ms}$ / $25.0 - 250.0\text{ Hz}$):** Turn pot $>5\%$ to trigger soft pickup, then sweep from full CCW to full CW (set scope to **Normal Trigger**, timebase `10 ms/div` down to `1 ms/div`):
     * **Full CCW (0%):** Period lengthens to **$40.0\text{ ms}$** ($25.0\text{ Hz}$).
     * **Midpoint (~50%):** Period reads **$\approx 12.6\text{ ms}$** ($79.1\text{ Hz}$, verifying single-decade log taper).
     * **Full CW (100%):** Period shortens to **$4.0\text{ ms}$** ($250.0\text{ Hz}$).
     * **Duty-Cycle Verification:** Even at the maximum $100.0\text{ }\mu\text{s}$ pulse width and fastest $4.0\text{ ms}$ ($250.0\text{ Hz}$) period, duty cycle stays at $\le 2.5\%$ (well within the $50\%$ safety clamp).
     * **Optional Bench Toggle Mode (`#define TOGGLE_MOSFET` in `include/config.h`):** Uncommenting `TOGGLE_MOSFET` converts Pin 5 into a $50\%$ duty-cycle square wave with period $2 \times T_{period}$ ($8.0 - 80.0\text{ ms}$, $20.0\text{ ms}$ at boot default) for easy scope period verification without narrow microsecond spikes.
5. **Wrap-Around Check:** Press and release the pushbutton once more (`GREEN` → `BLUE`) and confirm NeoPixel returns to **BLUE** with Pins 9/10 at the stored `BLUE` frequency ($160.0\text{ Hz}$ boot default), Pin 2 at $2F$, Pin 4 (`HIGH`), and Pin 5 active again.
6. **1-Second Factory Reset Check:** From any mode (with modified parameters), **press and hold** the pushbutton for **$\ge 1.0\text{ s}$**. Confirm all outputs immediately de-energize, the NeoPixel blinks **RED 10 times rapidly**, and the micro reboots back into **`BLUE`** with all parameters restored to their standard defaults ($160.0\text{ Hz}$ / $320.0\text{ Hz}$, `0%` feedback PWM, $3.0\text{ }\mu\text{s}$ @ $10.0\text{ ms}$ on Pin 5).

---

### 7.7 Quick Pass/Fail Summary Table

| Mode | LED | Pin 9 / 10 (`IN1`/`IN2`) | Pin 2 (`2F`) | Pin 4 (`nSLEEP`) | Pin 6 (`FB PWM`) | Pin 5 (`Gate`, Active-LOW) | Pot Action |
|---|---|---|---|---|---|---|---|
| **BLUE** | Blue | $10\text{ Hz} - 1\text{ kHz}$ push-pull (boot $160\text{ Hz}$) | $2F$ sync ($20\text{ Hz} - 2\text{ kHz}$) | `HIGH` | Stored (`0%` boot) | Stored pulse (boot $3\,\mu\text{s}$ @ $10\text{ ms}$) | Log taper $10\text{ Hz} - 1\text{ kHz}$ |
| **YELLOW** | Yellow | Stored `BLUE` freq | Stored $2F$ sync | `HIGH` | $10\text{ kHz}$, `0–100%` | Idle `HIGH` (OFF) | `0–10%` → `0%`; `10–100%` → `0–100%` |
| **PURPLE** | Purple | `LOW` | `LOW` | `LOW` | `LOW` | Idle `HIGH` (OFF) | None |
| **RED** | Red | `LOW` | `LOW` | `LOW` | `LOW` | Active-LOW pulse | Width `1–100 µs` (log taper) |
| **GREEN** | Green | `LOW` | `LOW` | `LOW` | `LOW` | Active-LOW pulse | Period `4–40 ms` / `25–250 Hz` (log taper) |



