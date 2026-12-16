# Automotive Air-Conditioning Control Panel: Design Document

| | |
|---|---|
| **Module** | KH5048CEM Embedded System Design & Development (coursework code KH5023FTE) |
| **Institution** | Coventry University, The Knowledge Hub Universities, School of Engineering |
| **Coursework** | Automotive Air Conditioning Control Panel: Final Presentation (group) |
| **Lecturer** | Eng. Mohamed Saeed |
| **Team** | Andrew Khalil · Mohamed Hussein · Fares Abozalem |
| **Target** | ATmega328P @ 16 MHz, native C (avr-gcc / avr-libc), no Arduino core and no third-party libraries |
| **Repository** | `<private GitHub URL>` (archived copy submitted on Moodle) |
| **Document version** | 1.0, December 2026 |

> All diagrams in this document are written in **PlantUML**. The source files are in [`docs/diagrams/`](diagrams/) (`*.puml`), and each one is also rendered to PNG so the document reads correctly on GitHub.

---

## Table of contents

1. [Introduction](#1-introduction)
2. [Requirements and use cases](#2-requirements-and-use-cases)
3. [System (hardware) architecture](#3-system-hardware-architecture)
4. [Software architecture](#4-software-architecture)
5. [Software implementation](#5-software-implementation)
6. [Verification: test cases vs use cases](#6-verification-test-cases-vs-use-cases)
7. [Corner-case analysis and known limitations](#7-corner-case-analysis-and-known-limitations)
8. [Bill of materials and cost optimisation](#8-bill-of-materials-and-cost-optimisation)
9. [Repository structure, build and flash](#9-repository-structure-build-and-flash)
10. [Live-demo plan](#10-live-demo-plan)
11. [Conclusion](#11-conclusion)
12. [References](#12-references)
- [Appendix A: Requirement traceability matrix](#appendix-a-requirement-traceability-matrix)
- [Appendix B: Discussion (viva) preparation](#appendix-b-discussion-viva-preparation)

---

## 1. Introduction

### 1.1 Purpose
This document describes the design, implementation, verification and cost engineering of an **automotive climate-control panel** built on the AVR ATmega328P. It is the design deliverable required by the coursework brief: markdown, with PlantUML models. It is meant to be read alongside the source code, the Robot Framework test suite and the BOM CSV files in the same repository.

### 1.2 Industrial context
In a vehicle HVAC system, the climate-control head unit reads the cabin temperature, compares it with the occupant's set-point, and drives the blower and the heat/cool path. This project reproduces that loop at bench scale:

* **Sensing:** an LM35 analogue sensor measures the cabin air temperature.
* **HMI:** a 16×2 character LCD and a five-key analogue keypad.
* **Actuation:** a 12 V DC fan driven **bi-directionally** through an L298N H-bridge. Forward means *COOL* airflow and reverse means *HEAT* airflow, with speed set by hardware PWM.

### 1.3 Scope of version 1.0
| In scope | Out of scope (future work, §11) |
|---|---|
| Set-point entry (16–32 °C), display, automatic COOL/HEAT/IDLE with proportional fan speed | UART logging (shown as optional in Figure 1 of the brief), interrupt-driven scheduling, watchdog supervision |

### 1.4 Constraints from the brief
* Native C only: no Arduino API (`digitalWrite`, `analogRead`, `Wire`, `LiquidCrystal` …) and no pre-built libraries. Every peripheral is driven at register level using only `<avr/io.h>`, `<util/delay.h>` and `<stdlib.h>` (`itoa`) from avr-libc.
* Code goes in a private Git repository. Tests are written in Robot Framework format. BOMs are delivered as CSV. The design document is markdown with PlantUML.

---

## 2. Requirements and use cases

### 2.1 Requirements from the brief

| ID | Requirement (brief) | Implemented by |
|---|---|---|
| **BR-01** | Show the AC parameters on the LCD | `lcd.c`, Step 4 of `main()`: cabin temperature, set-point, mode, fan duty % |
| **BR-02** | Control the fan motor in two directions | `motor.c`: L298N IN1/IN2 direction plus Timer2 PWM on ENA |
| **BR-03** | Use the keypad (or two buttons) to configure the temperature | `io.c` keypad decode, with UP/DOWN in `main()` |
| **BR-06** | Fan speed varies (different speeds) | Proportional map: 76 / 84 / 92 / 100 % duty |
| **BR-07** | Native C, no Arduino code, no libraries | Register-level drivers (§5) |

### 2.2 Derived functional requirements

| ID | Requirement |
|---|---|
| FR-01 | The set-point range is limited to **16–32 °C** in 1 °C steps, and the default is **24 °C**. |
| FR-02 | If the cabin is warmer than the set-point, the fan runs **forward (COOL)**. If it is colder, the fan runs **reverse (HEAT)**. If they are equal, the fan **stops (IDLE)**. |
| FR-03 | The fan duty rises with the temperature error, with a minimum of 76 % so the fan always overcomes static friction. |
| FR-05 | SELECT stops the fan (operator override). |
| FR-06 | The display refreshes at least 5 times per second. |

### 2.3 Non-functional requirements

| ID | Requirement | Evidence |
|---|---|---|
| NFR-01 | Fits the ATmega328P comfortably | 1,872 B Flash (5.7 %) and 42 B static RAM (2.1 %) with avr-gcc 7.3.0 `-Os` |
| NFR-02 | Builds without warnings | `-Wall -Wextra -std=gnu99`: 0 warnings |
| NFR-03 | Modular, layered drivers with a C-linkage header per module | §4 |
| NFR-04 | Fan PWM outside the motor's stall region and inside the L298N switching range | 976.6 Hz, minimum OCR2B 195 |

### 2.4 Use cases

![Use case diagram](diagrams/01_use_cases.png)

<details><summary>PlantUML source: <code>diagrams/01_use_cases.puml</code></summary>

```plantuml
@startuml 01_use_cases
title Automotive AC Control Panel - Use Case Diagram
left to right direction
skinparam packageStyle rectangle
actor "Driver /\nPassenger" as Driver
actor "Cabin\nEnvironment" as Env
rectangle "Automotive AC Control Panel (ATmega328P)" {
  usecase "UC-01\nView AC parameters\non 16x2 LCD" as UC1
  usecase "UC-02\nIncrease set-point (UP)" as UC2
  usecase "UC-03\nDecrease set-point (DOWN)" as UC3
  usecase "UC-04\nStop fan (SELECT)" as UC4
  usecase "UC-05\nMeasure cabin\ntemperature (LM35)" as UC5
  usecase "UC-06\nAutomatic COOL\n(fan forward, PWM)" as UC6
  usecase "UC-07\nAutomatic HEAT\n(fan reverse, PWM)" as UC7
  usecase "UC-08\nIdle at set-point" as UC8
}
Driver --> UC1
Driver --> UC2
Driver --> UC3
Driver --> UC4
Env --> UC5
UC6 ..> UC5 : <<include>>
UC7 ..> UC5 : <<include>>
UC8 ..> UC5 : <<include>>
@enduml
```
</details>

| UC | Name | Actor | Main success scenario | Post-condition |
|---|---|---|---|---|
| UC-01 | View AC parameters | Driver | LCD row 0 shows `In:26C  Set:24C`, row 1 shows `COOL  Fan:84%` | Display updated about every 108 ms |
| UC-02 | Increase set-point | Driver | Press UP, set-point +1 (max 32) | New set-point shown |
| UC-03 | Decrease set-point | Driver | Press DOWN, set-point −1 (min 16) | New set-point shown |
| UC-04 | Stop fan | Driver | Press SELECT, fan stopped | Fan off, LCD `IDLE` *(see §7, D-01)* |
| UC-05 | Measure cabin temperature | Cabin | 4 ADC samples on A1 are averaged and scaled to °C | `current_temp` updated |
| UC-06 | Automatic COOL | Cabin | `diff > 0`: IN1=H, IN2=L, OCR2B = f(diff) | Fan forward |
| UC-07 | Automatic HEAT | Cabin | `diff < 0`: IN1=L, IN2=H, OCR2B = f(\|diff\|) | Fan reverse |
| UC-08 | Idle at set-point | Cabin | `diff == 0`: IN1=IN2=L, OCR2B = 0 | Fan stopped |

---

## 3. System (hardware) architecture

### 3.1 Block diagram

![Hardware block diagram](diagrams/02_hardware_block.png)

<details><summary>PlantUML source: <code>diagrams/02_hardware_block.puml</code></summary>

```plantuml
@startuml 02_hardware_block
title Hardware Block Diagram (prototype build)
skinparam componentStyle rectangle
left to right direction
node "Arduino UNO R3 - ATmega328P @ 16 MHz" as MCU {
  component "ADC\n10-bit, AVcc ref\nch0 / ch1" as ADC
  component "Timer2\nFast PWM 976.6 Hz\nOC2B" as T2
  component "GPIO\nPORTB / PORTD" as GPIO
}
package "16x2 LCD Keypad Shield" {
  component "HD44780 LCD\n4-bit bus" as LCD
  component "5-button\nresistor ladder" as KEYS
}
component "LM35DZ\n10 mV/°C" as LM35
component "L298N\nH-bridge driver" as DRV
component "12 V DC fan" as FAN
component "12 V supply" as PSU
KEYS --> ADC : A0 / ADC0
LM35 --> ADC : A1 / ADC1
GPIO --> LCD : D4-D7 (PD4-PD7)\nRS D8, EN D9, BL D10
T2 --> DRV : ENA <- D3 (OC2B)
GPIO --> DRV : IN1 <- D11 (PB3)\nIN2 <- D2 (PD2)
DRV --> FAN : OUT1 / OUT2
PSU --> DRV : +12 V
@enduml
```
</details>

### 3.2 Component selection rationale

| Function | Selected part | Why it was selected | Alternatives considered |
|---|---|---|---|
| MCU | ATmega328P (UNO R3 for prototyping) | The brief's reference MCU. It has a 10-bit ADC and three timers, and the same silicon is used in the optimised standalone design (§8) | — |
| HMI | 16×2 LCD Keypad Shield | One shield gives the LCD **and** five keys. The keys share **one ADC pin** through a resistor ladder, which saves four GPIOs | 4×4 matrix keypad (8 GPIOs), discrete buttons |
| Cabin temperature | LM35DZ | Linear 10 mV/°C output that needs no calibration, so it can be read directly on the ADC | DS18B20 (1-Wire driver needed) |
| Motor driver | L298N module | Full H-bridge (both directions), a logic-level ENA input for PWM, and an on-board 5 V regulator; easy to source locally | MOSFET H-bridge IC with lower losses (recommended for production, §8.4) |
| Actuator | 12 V DC fan | Represents the HVAC blower; a brushed motor reverses when the polarity is reversed | — |

### 3.3 Pin allocation

| UNO pin | AVR pin | Direction | Function | Connected to |
|---|---|---|---|---|
| D2 | PD2 | Out | L298N **IN2** (direction B) | L298N |
| D3 | PD3 / **OC2B** | Out (PWM) | L298N **ENA**, Timer2 Fast PWM | L298N (ENA jumper removed) |
| D4–D7 | PD4–PD7 | Out | LCD data D4–D7 | Shield |
| D8 | PB0 | Out | LCD RS | Shield |
| D9 | PB1 | Out | LCD EN | Shield |
| D10 | PB2 | Out | LCD backlight | Shield |
| D11 | PB3 | Out | L298N **IN1** (direction A) | L298N |
| A0 | PC0 / ADC0 | Analogue in | Keypad resistor ladder | Shield |
| A1 | PC1 / ADC1 | Analogue in | LM35 V<sub>out</sub> | LM35 |
| D0/D1 | PD0/PD1 | — | Reserved for the USART (bootloader, future logging) | USB-UART |

The pin plan does not conflict with the shield, which uses D4–D10 and A0. Free pins (D12, D13, A2, A3, A4, A5) remain for expansion. The LCD driver writes PORTD as `(PORTD & 0x0F) | nibble`, so it never disturbs the motor pins PD2/PD3. The motor driver uses `|=`/`&=` on PORTB, so it never disturbs the LCD pins PB0–PB2.

### 3.4 MCU resource usage

| Peripheral | Use | Configuration |
|---|---|---|
| ADC | Keypad (ch0) and LM35 (ch1) | AV<sub>cc</sub> reference (REFS0), prescaler 128, so f<sub>ADC</sub> = 125 kHz and one conversion takes 13 × 8 µs = 104 µs |
| Timer2 | Fan PWM | Fast PWM (WGM21:20), non-inverting OC2B (COM2B1), clk/64 (CS22), so f = 16 MHz / (64·256) = **976.6 Hz** |
| Timer0 / Timer1 | Unused | Free for a future system tick |
| USART0 | Unused | Reserved for logging |
| Interrupts | None | Polled super-loop (§4.3) |

---

## 4. Software architecture

### 4.1 Layered view

![Layered software architecture](diagrams/03_software_layers.png)

<details><summary>PlantUML source: <code>diagrams/03_software_layers.puml</code></summary>

```plantuml
@startuml 03_software_layers
title Layered Software Architecture (native C, no Arduino core)
skinparam componentStyle rectangle
package "Application layer" {
  component "main.c\nsuper-loop climate controller\n(set-point, control law, HMI)" as APP
}
package "Device-driver layer (ECU abstraction)" {
  component "lcd.c\nHD44780 4-bit driver" as LCD
  component "io.c\nkeypad decode + LM35 scaling" as IO
  component "motor.c\nL298N direction + speed" as MOT
}
package "MCAL layer (register level)" {
  component "adc.c\nADMUX / ADCSRA" as ADC
  component "Timer2 + GPIO\nTCCR2A/B, OCR2B, DDRx, PORTx" as TMR
}
package "ATmega328P hardware" {
  component "ADC" as HADC
  component "Timer2 / Ports" as HTMR
}
APP --> LCD
APP --> IO
APP --> MOT
IO --> ADC
MOT --> TMR
LCD --> TMR : PORTB / PORTD
ADC --> HADC
TMR --> HTMR
@enduml
```
</details>

The layering follows the AUTOSAR idea of MCAL, ECU abstraction and application, scaled down. **Only the application layer knows about temperatures and modes.** Drivers expose hardware-neutral services such as "read button" and "set fan". The MCAL touches registers. Each module has one header with include guards and `extern "C"` wrappers, so it can also be linked into C++ test harnesses.

### 4.2 Module interfaces

| Module | Public API | Responsibility |
|---|---|---|
| `adc.h` | `Adc_Init()`, `Adc_ReadChannel(ch)` | 10-bit single conversion, polled on ADSC |
| `io.h` | `Io_Init()`, `Io_ReadButton() → Button_t`, `Io_ReadTempCelsius()` | Decodes the resistor ladder into `BTN_NONE/RIGHT/UP/DOWN/LEFT/SELECT`; averages and scales LM35 readings |
| `lcd.h` | `Lcd_Init()`, `Lcd_SendCommand()`, `Lcd_SendChar()`, `Lcd_SendString()`, `Lcd_SetCursor(row,col)`, `Lcd_PrintNumber()`, `Lcd_Clear()` | HD44780 4-bit protocol |
| `motor.h` | `Motor_Init()`, `Motor_SetFan(FanDirection_t, speed)` | Direction pins plus Timer2 duty |

### 4.3 Execution model
The firmware is a **cooperative polled super-loop**. There are no interrupts, so there are no shared-data races and no ISR latency to analyse. The trade-off is that the loop period is fixed by blocking delays (§5.7). Each pass runs four steps in a fixed order: **Sense → HMI input → Control → Display**.

### 4.4 Memory footprint
Built with `avr-gcc 7.3.0 -mmcu=atmega328p -Os -DF_CPU=16000000UL`:

| Region | Used | Capacity | % |
|---|---|---|---|
| Flash (.text + .data) | 1,872 B | 32,768 B | 5.7 % |
| SRAM static (.data + .bss) | 42 B | 2,048 B | 2.1 % |

This leaves plenty of headroom for the extensions in §7 and §11.

---

## 5. Software implementation

### 5.1 ADC driver (`adc.c`)
* `ADMUX = (1<<REFS0)` selects the AV<sub>cc</sub> (5 V) reference with right-adjusted results.
* `ADCSRA = ADEN | ADPS2:0` enables the ADC with prescaler 128, giving 16 MHz/128 = **125 kHz**. The datasheet asks for 50–200 kHz for full 10-bit resolution, so this is in range.
* `Adc_ReadChannel()` keeps the reference bits (`ADMUX & 0xF0`), selects the channel (`& 0x07`), sets **ADSC**, busy-waits until ADSC clears, and returns the 16-bit `ADC` register.
* One conversion takes 13 ADC clocks = **104 µs**. The first conversion after enabling takes 25 clocks.

### 5.2 Input driver (`io.c`)

**Keypad decode.** The shield's buttons form a resistor ladder on A0, so each key produces a different voltage. The thresholds sit midway between the nominal readings of both shield revisions:

| Key | Nominal ADC v1.0 / v1.1 [6] | Accepted window in `Io_ReadButton()` |
|---|---|---|
| RIGHT | 0 / 0 | < 60 |
| UP | 99 / 144 | 60 – 199 |
| DOWN | 255 / 329 | 200 – 399 |
| LEFT | 409 / 504 | 400 – 599 |
| SELECT | 639 / 741 | 600 – 849 |
| none | 1023 | > 900 (850–900 is a guard band that returns `BTN_NONE`) |

**LM35 scaling.** The output is 10 mV/°C. With a 5 V reference, 1 LSB = 5000 mV / 1024 = 4.883 mV = **0.488 °C**.

T(°C) = ADC × 500 / 1024

Four samples are summed in a `uint32_t` and averaged to reduce noise. The scaling is computed in 32-bit arithmetic (`avg_adc * 500UL`) because the product can reach 511,500, which would overflow 16 bits.

### 5.3 LCD driver (`lcd.c`): HD44780 in 4-bit mode
* **Bus:** RS = PB0, EN = PB1, backlight = PB2, D4–D7 = PD4–PD7. Each byte is sent as two nibbles (high nibble first) on PD7..PD4. `Lcd_PulseEnable()` holds EN high for 1 µs (the minimum is 450 ns) and then waits 100 µs (the execution time is 37 µs).
* **Initialisation** follows the datasheet's "initialisation by instruction" sequence. After a 50 ms power-up delay it sends `0x3` and waits 5 ms, sends `0x3` and waits 150 µs, sends `0x3`, then sends `0x2` to switch to 4-bit mode. It then sends `0x28` (4-bit, 2 lines, 5×8 font), `0x0C` (display on, cursor off), `0x06` (auto-increment) and `0x01` (clear).
* `Lcd_SendCommand()` adds a 2 ms delay for commands below 4 (clear and home, which take 1.52 ms).
* `Lcd_SetCursor()` uses DDRAM base address 0x80 for row 0 and 0xC0 for row 1.
* `Lcd_PrintNumber()` uses avr-libc `itoa()`, which handles negative numbers.

**Screen layout:**

```
col: 0123456789012345
r0:  In:26C  Set:24C
r1:  COOL  Fan:84%
```

Trailing spaces (`"C  "`, `"%   "`) overwrite old digits when a value gets shorter, for example 100 % → 76 %. The whole screen is not cleared each loop, so there is no flicker.

### 5.4 Motor driver (`motor.c`): L298N with Timer2 PWM

**Direction truth table:**

| Mode | IN1 (D11/PB3) | IN2 (D2/PD2) | ENA (D3/OC2B) | Motor |
|---|---|---|---|---|
| `FAN_STOP` | L | L | OCR2B = 0 | Brake / off |
| `FAN_COOL` | H | L | PWM | Forward |
| `FAN_HEAT` | L | H | PWM | Reverse |

**Timer2 set-up:**
`TCCR2A = (1<<COM2B1)|(1<<WGM21)|(1<<WGM20)` selects Fast PWM with TOP = 0xFF and non-inverting OC2B.
`TCCR2B = (1<<CS22)` selects clk/64.

f<sub>PWM</sub> = f<sub>CPU</sub> / (N · 256) = 16,000,000 / (64 · 256) = **976.6 Hz**

In non-inverting Fast PWM the duty cycle is (OCR2B + 1)/256, so OCR2B = 255 gives a continuous high (100 %). Timer2 was chosen because OC2B sits on D3, which the LCD shield leaves free. Timer0 stays available for a future time base.

### 5.5 Application (`main.c`)

#### 5.5.1 Boot initialisation
At power-up, the peripheral drivers (`Adc_Init()`, `Io_Init()`, `Lcd_Init()`, `Motor_Init()`) are initialised with default `target_temp = 24 °C`, Timer2 PWM starting at `OCR2B = 0`, and the fan stopped (`IN1 = IN2 = 0`), before entering the main super-loop.

#### 5.5.2 Main loop

![Main loop activity](diagrams/05_main_loop_activity.png)

<details><summary>PlantUML source: <code>diagrams/05_main_loop_activity.puml</code></summary>

```plantuml
@startuml 05_main_loop_activity
title main() super-loop - activity diagram
start
:Initialise ADC, IO, LCD, Motor;
while (power on?) is (yes)
  :current_temp = Io_ReadTempCelsius()\n(4 x ADC1 samples, averaged, x500/1024);
  :btn = Io_ReadButton()  (ADC0 ladder);
  if (btn != BTN_NONE?) then (yes)
    if (btn == UP and target < 32?) then (yes)
      :target_temp++ ;
    elseif (btn == DOWN and target > 16?) then (yes)
      :target_temp-- ;
    elseif (btn == SELECT?) then (yes)
      :fan_dir = FAN_STOP ; fan_speed = 0;
    else (LEFT / RIGHT / at limit)
    endif
    :_delay_ms(180)  debounce / auto-repeat;
  endif
  :diff = current_temp - target_temp;
  if (diff > 0?) then (warmer)
    :fan_dir = FAN_COOL\nspeed = (diff >= 5) ? 255 : 175 + 20*diff;
  elseif (diff < 0?) then (colder)
    :fan_dir = FAN_HEAT\nspeed = (|diff| >= 5) ? 255 : 175 + 20*|diff|;
  else (equal)
    :fan_dir = FAN_STOP ; speed = 0;
  endif
  :Motor_SetFan(fan_dir, fan_speed);
  :LCD row 0: "In:xxC  Set:yyC"\nLCD row 1: "COOL/HEAT/IDLE Fan:zz%";
  :_delay_ms(100);
endwhile (power off)
stop
@enduml
```
</details>

#### 5.5.3 Fan control law and state machine

The controller is a **proportional controller with a minimum-duty offset and saturation**:

OCR2B = min(255, 175 + 20·|e|) for |e| ≥ 1, where e = T<sub>cabin</sub> − T<sub>set</sub>

| \|e\| (°C) | OCR2B | Actual duty (OCR+1)/256 | LCD shows |
|---|---|---|---|
| 0 | 0 (fan disabled) | 0 % | `IDLE Fan:0%` |
| 1 | 195 | 76.6 % | 76 % |
| 2 | 215 | 84.4 % | 84 % |
| 3 | 235 | 92.2 % | 92 % |
| 4 | 255 | 100 % | 100 % |
| ≥ 5 | 255 (saturated) | 100 % | 100 % |

The minimum duty of about 76 % is deliberate. A small DC fan on an L298N loses roughly 2 V or more across the bridge transistors, so at low duty it stalls (static friction) and only draws current. The offset ensures the fan actually turns whenever the controller asks for airflow.

![Fan state machine](diagrams/06_fan_state_machine.png)

<details><summary>PlantUML source: <code>diagrams/06_fan_state_machine.puml</code></summary>

```plantuml
@startuml 06_fan_state_machine
title Fan direction state machine (diff = current_temp - target_temp)
[*] --> IDLE : Motor_Init()
state IDLE : IN1 (D11) = 0, IN2 (D2) = 0
state IDLE : OCR2B = 0  -> LCD "IDLE  Fan:0%"
state COOL : IN1 = 1, IN2 = 0  (forward)
state COOL : OCR2B = 195/215/235/255  -> LCD "COOL"
state HEAT : IN1 = 0, IN2 = 1  (reverse)
state HEAT : OCR2B = 195/215/235/255  -> LCD "HEAT"
IDLE --> COOL : diff > 0
IDLE --> HEAT : diff < 0
COOL --> IDLE : diff == 0
HEAT --> IDLE : diff == 0
COOL --> HEAT : diff < 0\n(direct reversal, see section 7)
HEAT --> COOL : diff > 0\n(direct reversal, see section 7)
@enduml
```
</details>

### 5.6 Timing budget (one loop pass)

| Activity | Time |
|---|---|
| 5 ADC conversions (1 keypad + 4 LM35) | ≈ 0.5 ms |
| LCD: 4 cursor commands + about 33 characters, each ≈ 202 µs | ≈ 7.5 ms |
| End-of-loop delay | 100 ms |
| **Loop period, no key pressed** | **≈ 108 ms (≈ 9 Hz refresh)**, which meets FR-06 |
| Extra when a key is held: debounce | + 180 ms, giving ≈ 288 ms per auto-repeat step (≈ 3.5 °C/s) |
| Boot (LCD init) | ≈ 60 ms |

---

## 6. Verification: test cases vs use cases

### 6.1 Strategy
| Level | Method | Artefact |
|---|---|---|
| Static | Compile with `-Wall -Wextra` (0 warnings); review register settings against the datasheets (§5) | Build log |
| Hardware-in-the-loop acceptance | **Robot Framework** suite using the standard `Dialogs` library. The operator performs each stimulus (key press, heating or cooling the LM35, power cycle) and enters the observation. Robot checks it against the expected value and produces `report.html` / `log.html` | `tests/robot/ac_control_panel.robot` |
| Instrumented | Oscilloscope / logic analyser on D3 (PWM) and D11/D2 (direction) | TC-20 |

The firmware has no debug UART yet, so operator-in-the-loop dialogs are the most faithful automation possible. When UART logging is added (§11), the same test names can be switched to `SerialLibrary` keywords without changing the test-case layer. The suite passes `robot --dryrun` (Robot Framework 7.x).

### 6.2 Test catalogue

| TC | Title | Type | Expected result | v1.0 status |
|---|---|---|---|---|
| TC-01 | Power-on LCD layout | Smoke | Row/column layout as in §5.3 | Pass expected |
| TC-05 | UP increments | Smoke | +1 °C | Pass expected |
| TC-06 | UP clamped at 32 | Boundary | Stays at 32 | Pass expected |
| TC-07 | DOWN decrements | Smoke | −1 °C | Pass expected |
| TC-08 | DOWN clamped at 16 | Boundary | Stays at 16 | Pass expected |
| TC-09 | Held-key auto-repeat | Timing | 8–12 steps in 3 s, none skipped | Pass expected |
| TC-10 | LEFT/RIGHT and ladder gap ignored | Robustness | Set-point unchanged | Pass expected |
| TC-11 | COOL direction and speed map (diff 1–5) | Data-driven | IN1=H, IN2=L; 76/84/92/100/100 % | Pass expected |
| TC-12 | HEAT direction and speed map | Data-driven | IN1=L, IN2=H; same map | Pass expected |
| TC-13 | Idle at set-point | Smoke | IDLE, 0 % | Pass expected |
| TC-14 | SELECT stops fan | Functional | Fan stays off | **Known fail, D-01** |
| TC-15 | Reversal passes through IDLE | Corner | IDLE interval between COOL and HEAT | **At risk, D-04** |
| TC-16 | LCD clears stale digits | Corner | `Fan:100%` → `Fan:76%` cleanly | Pass expected |
| TC-17 | Temperature accuracy | Sensor | Within ±1 °C of the reference | At risk, D-05 (bias) |
| TC-18 | LM35 disconnected | Fault | Safe state | **Known fail, D-06** |
| TC-20 | PWM frequency | Instrumented | 976.6 Hz ± 20 Hz | Pass expected |

> Record the **actual** PASS/FAIL from your bench run in this column before submission. The "known fail" rows are tagged `known-issue` in Robot, so you can run `robot --exclude known-issue` after fixing them or show them on purpose in the presentation as found defects.

### 6.3 Use case to test case coverage matrix

| | TC-01 | 05 | 06 | 07 | 08 | 09 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 20 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| UC-01 View | ✔ | | | | | | | ✔ | ✔ | | | | ✔ | | | |
| UC-02 UP | | ✔ | ✔ | | | ✔ | ✔ | | | | | | | | | |
| UC-03 DOWN | | | | ✔ | ✔ | | ✔ | | | | | | | | | |
| UC-04 SELECT | | | | | | | | | | | ✔ | | | | | |
| UC-05 Sense | | | | | | | | | | | | | | ✔ | ✔ | |
| UC-06 COOL | | | | | | | | ✔ | | | | ✔ | | | | ✔ |
| UC-07 HEAT | | | | | | | | | ✔ | | | ✔ | | | | |
| UC-08 IDLE | | | | | | | | | | ✔ | | | | | | |

**Every use case is covered by at least one test case.** The controller paths (COOL/HEAT/IDLE) are each covered by multiple test cases.

### 6.4 Running the tests
```bash
pip install robotframework                       # Python with Tk (standard on Windows/macOS)
robot --dryrun tests/robot/ac_control_panel.robot           # syntax check
robot --outputdir results tests/robot/ac_control_panel.robot  # full HIL run
robot --include smoke --outputdir results tests/robot/ac_control_panel.robot  # smoke tests
```

---

## 7. Corner-case analysis and known limitations

This review was done against the rubric's top band ("all functionality working with all handling of corner cases"). Items marked **Fix before demo** are small, local changes for the team to make in its own code.

| ID | Severity | Observation (v1.0) | Effect | Recommended change |
|---|---|---|---|---|
| **D-01** | High, **fix before demo** | SELECT sets `fan_dir = FAN_STOP`, but Step 3 recomputes `fan_dir` from `diff` in the same pass. | SELECT has no visible effect (fails TC-14 / UC-04). | Add a *run/stop* mode flag that SELECT toggles and Step 3 respects. Show `OFF ` on row 1 when stopped. |
| **D-03** | Medium | No hysteresis: the mode changes exactly at `diff == 0`. | When the LM35 reading dithers by ±1 LSB around the set-point, the fan toggles between 0 % and 76 % roughly every 100 ms. | Add a ±1 °C dead-band: enter COOL at ≥ +1, leave at ≤ 0, and do the same for HEAT. |
| **D-04** | Medium | COOL→HEAT can happen with only one 100 ms IDLE pass, or none if `diff` jumps by 2 or more. | Reversing the fan while it is still spinning causes a back-EMF current spike through the L298N. | Enforce a minimum IDLE time (for example 1–2 s, counted in loop passes) before changing direction. |
| **D-05** | Low | `T = ADC·500/1024` truncates. For example, 25.0 °C gives 250 mV, which reads as ADC 51 and then **24 °C**. | Readings are biased low by up to about 1 °C. | Round (`+512` before dividing), or use the 1.1 V internal reference for 0.107 °C/LSB (with a ≈110 °C full scale and a settling delay after switching from AV<sub>cc</sub>). |
| **D-06** | Medium | No sensor-fault detection: an open A1 drifts towards 0 V. | The controller sees about 0 °C and runs HEAT at 100 %. | Treat readings outside the plausible range (for example below 2 °C or above 60 °C for a cabin) as a fault: stop the fan and show `SENSOR ERR`. |
| **D-10** | **Submission risk** | The application file is named `Main.ino`, and the headers are included as `"adc.h"`, `"lcd.h"`, `"io.h"` while the files are named `ADC.h`, `LCD.h`, `IO.h`. | A `.ino` file suggests "Arduino code" to a marker. On a case-sensitive file system (Linux CI, GitHub Actions) the build fails with `adc.h: No such file or directory` (verified). | Rename to `main.c`, make the file names match the `#include` spelling, and build with the Makefile in §9 (avr-gcc + avrdude, not the Arduino IDE). |
| D-11 | Info | `F_CPU` is defined in three source files. | Risk that the values disagree. | Define it once in the Makefile with `-DF_CPU=16000000UL`. |
| D-12 | Info | The 976.6 Hz PWM is audible as fan whine. | Comfort only. | Timer2 clk/8 gives 7.8 kHz, which is still well within the L298N switching capability. |

Fixing **D-01, D-03, D-04 and D-06** moves every functional row of the test plan to PASS. These are the corner cases the rubric's top band asks for.

---

## 8. Bill of materials and cost optimisation

Both BOMs are delivered as CSV in `bom/`, as the brief requires. Prices are in Egyptian pounds (EGP), at local component-retail prices for single units.

### 8.1 Prototype (lab bench) BOM: `bom/BOM.csv`

| Part | Ref | Qty | Unit (EGP) | Total (EGP) |
|---|---|---|---|---|
| Arduino UNO R3 (ATmega328P dev board) | UNO-R3 | 1 | 350.00 | 350.00 |
| 16x2 LCD Keypad Shield | LCD-KP-1602 | 1 | 120.00 | 120.00 |
| LM35 Temperature Sensor | LM35DZ | 1 | 70.00 | 70.00 |
| L298N Motor Driver | L298N | 1 | 75.00 | 75.00 |
| 12V DC Fan Motor | FAN-12V | 1 | 65.00 | 65.00 |
| Male-to-Male Jumper Wires (20 cm) | JW-MM-20CM | 10 | 0.75 | 7.50 |
| **Total** | | **15** | | **687.50** |

### 8.2 Optimised standalone BOM: `bom/Optimized_BOM.csv`

| Part | Ref | Qty | Unit (EGP) | Total (EGP) |
|---|---|---|---|---|
| ATmega328P MCU (TQFP-32) | ATMEGA328P-AU | 1 | 169.00 | 169.00 |
| 16x2 Character LCD (4-bit parallel) | LCD1602 | 1 | 65.00 | 65.00 |
| Tactile Push Buttons (Up, Down, Select) | Tact-6x6 | 3 | 2.00 | 6.00 |
| Resistor Network / Pull-ups | 0603 / 1/4W | 6 | 0.50 | 3.00 |
| LM35 Temperature Sensor | LM35DZ | 1 | 70.00 | 70.00 |
| Motor Driver Stage | L298N / Driver | 1 | 75.00 | 75.00 |
| 12V DC Fan Motor | FAN-12V | 1 | 65.00 | 65.00 |
| Custom 2-Layer PCB & Assembly | PCB-2L-AC | 1 | 25.00 | 25.00 |
| **Total** | | **15** | | **478.00** |

### 8.3 Cost comparison: `bom/BOM_Cost_Comparison.csv`

| Configuration | Unit cost (EGP) | Saving (EGP) | Reduction |
|---|---|---|---|
| Lab prototype | 687.50 | — | — |
| Optimised standalone | **478.00** | **209.50** | **30.47 %** |

**Where the saving comes from (line-by-line delta):**

| Change | Prototype → Optimised (EGP) | Δ (EGP) |
|---|---|---|
| Arduino UNO → bare ATmega328P-AU (no USB-UART bridge, no headers, no regulator board) | 350 → 169 | **−181.0** |
| LCD Keypad Shield → bare LCD1602 + 3 tact switches + 6 resistors (only the 3 keys the firmware uses) | 120 → 74 | **−46.0** |
| Jumper wires → custom 2-layer PCB (adds reliability: no loose connections in a vibrating vehicle) | 7.5 → 25 | **+17.5** |
| LM35, driver and fan unchanged | 210 → 210 | 0 |
| **Net** | 687.5 → 478 | **−209.5** |

The firmware port is almost zero-effort: the same MCU, the same pins and the same drivers. Only the `Io_ReadButton()` thresholds must be re-measured for the new 3-key resistor ladder (TC-10).

### 8.4 Design-for-cost notes and next iteration
1. **Supporting parts to add before production.** The optimised BOM covers the functional blocks. A bare ATmega328P board also needs a 16 MHz crystal with two 22 pF capacitors, 100 nF decoupling capacitors, a 5 V regulator from the 12 V rail (previously supplied by the UNO / L298N module), a 6-pin ISP header for programming without a bootloader, a contrast potentiometer for the LCD and, if a bare L298 IC is used, four fast flyback diodes (the bare IC has no internal diodes). **These low-cost passives should be priced and added** so the 478 EGP figure becomes a complete unit cost.
2. **Motor driver.** The L298N is a bipolar bridge with a voltage drop of a few volts and needs a heatsink. A MOSFET H-bridge IC is smaller, runs cooler, needs no flyback diodes and gives the fan more voltage. This is the next candidate for cost and efficiency savings.
3. **Volume pricing.** Every unit price above is a single-unit retail price. At automotive volumes (MOQ reels, TQFP on pick-and-place), the MCU, LCD and passives fall significantly. This is the main argument for the standalone design beyond the reduction shown here.

---

## 9. Repository structure, build and flash

Recommended layout. Align the folder names with the sample repository provided by the lecturer.

```
automotive-ac-control-panel/
├── README.md                     # overview, wiring, build/flash quick-start
├── Makefile                      # avr-gcc build, avr-size, avrdude flash
├── src/
│   ├── main.c                    # application (renamed from Main.ino, D-10)
│   ├── adc.c   io.c   lcd.c   motor.c
├── inc/
│   ├── adc.h   io.h   lcd.h   motor.h
├── docs/
│   ├── Design_Document.md        # this document
│   └── diagrams/*.puml (+ *.png)
├── tests/
│   └── robot/ac_control_panel.robot
└── bom/
    ├── BOM.csv
    ├── Optimized_BOM.csv
    └── BOM_Cost_Comparison.csv
```

**Build and flash (toolchain only, no Arduino core):**
```bash
avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os -Wall -Wextra -std=gnu99 \
        -Iinc -o build/ac.elf src/*.c
avr-objcopy -O ihex -R .eeprom build/ac.elf build/ac.hex
avr-size -C --mcu=atmega328p build/ac.elf
avrdude -c arduino -p m328p -P <COMx|/dev/ttyACM0> -b 115200 -U flash:w:build/ac.hex:i
```
For the standalone PCB, replace `-c arduino` with the ISP programmer (for example `-c usbasp`).

---

## 10. Live-demo plan

The live demo is worth 40 marks. Each step shows one use case, and the matching test case is in brackets.

| # | Action | What the examiner sees | UC (TC) |
|---|---|---|---|
| 1 | Power on | LCD layout | UC-01 (TC-01) |
| 2 | Press UP 3× and DOWN 1× | Set-point changes by ±1 | UC-02/03 (TC-05, TC-07) |
| 3 | Hold UP until 32, then hold DOWN until 16 | Clamping at both limits | (TC-06, TC-08) |
| 4 | Set the set-point 3 °C below room temperature | `COOL Fan:92%`, fan blows forward | UC-06 (TC-11) |
| 5 | Warm the LM35 with fingers or a hair-dryer | Duty rises to 100 % | UC-06 (TC-11) |
| 6 | Raise the set-point above room temperature | IDLE, then `HEAT`, fan reverses | UC-07/08 (TC-12, TC-15) |
| 7 | Press SELECT | Fan stops (after the D-01 fix) | UC-04 (TC-14) |
| 8 | Optional: scope on D3 | 976 Hz PWM, duty changing | (TC-20) |

---

## 11. Conclusion
The panel meets the requirements in the brief: LCD display of AC parameters, bi-directional variable-speed fan control, and keypad set-point entry. It does so with register-level native C that uses about 6 % of Flash and 2 % of RAM. A Robot Framework HIL suite covers the use cases, including boundary, fault and timing cases. The cost study moves the design from a 687.50 EGP lab prototype to a 478.00 EGP standalone unit (−30.47 %) without changing the firmware architecture.

**Future work:** fix D-01, D-03, D-04, D-05 and D-06; add UART logging on USART0 (as shown in Figure 1 of the brief); move timing to a Timer0 tick interrupt with non-blocking debounce; enable the watchdog; switch to a MOSFET H-bridge.

---

## 12. References
1. Microchip Technology, *ATmega48A/PA/88A/PA/168A/PA/328/P megaAVR Data Sheet* (DS40002061): ADC, Timer/Counter2 and I/O-port chapters.
2. Texas Instruments, *LM35 Precision Centigrade Temperature Sensors* (SNIS159).
3. STMicroelectronics, *L298 Dual Full-Bridge Driver*, data sheet.
4. DFRobot, *LCD Keypad Shield for Arduino (DFR0009)*, product wiki: pin-out and button ADC values.
5. Hitachi, *HD44780U (LCD-II) Dot Matrix Liquid Crystal Display Controller/Driver*, data sheet: 4-bit initialisation.
6. Robot Framework Foundation, *Robot Framework User Guide* and *Dialogs library documentation*.
7. PlantUML, *PlantUML Language Reference Guide*.
8. avr-libc project, *avr-libc Reference Manual* (`<avr/io.h>`, `<util/delay.h>`, `itoa`).

---

## Appendix A: Requirement traceability matrix

| Brief requirement | Design section | Code | Use case | Test cases |
|---|---|---|---|---|
| BR-01 LCD shows AC parameters | §5.3 | `lcd.c`, `main.c` Step 4 | UC-01 | TC-01, TC-11, TC-12, TC-16 |
| BR-02 Fan in two directions | §5.4, §5.5.3 | `motor.c` | UC-06, UC-07 | TC-11, TC-12, TC-15 |
| BR-03 Keypad sets temperature | §5.2 | `io.c`, `main.c` Step 2 | UC-02, UC-03 | TC-05 to TC-10 |
| BR-06 Different fan speeds | §5.5.3 | `main.c` Step 3 | UC-06, UC-07 | TC-11, TC-12, TC-20 |
| BR-07 Native C, no libraries | §1.4, §4 | All modules | — | Build log (§4.4) |
| BOM + optimised BOM (CSV) | §8 | — | — | `bom/*.csv` |
| Tests in Robot Framework | §6 | — | — | `tests/robot/` |
| Design doc in markdown + PlantUML | This document | — | — | `docs/diagrams/*.puml` |

---

## Appendix B: Discussion (viva) preparation

The discussion is worth 20 marks and consists of individual questions. These are the questions most likely to come from this design.

| Question | Key points for the answer |
|---|---|
| What is the PWM frequency and why Timer2? | 16 MHz/(64·256) = 976.6 Hz. OC2B is on D3, which the LCD shield leaves free, and Timer0 is kept for a time base. |
| Why a minimum duty of about 76 %? | The fan has to overcome static friction and the L298N voltage drop, otherwise it stalls. |
| How are 5 buttons read with one pin? | A resistor ladder makes a different voltage for each key. The ADC value is compared against threshold windows. |
| LM35 resolution? | 5 V/1024 = 4.88 mV per LSB, which is 0.488 °C. Truncation biases readings low (D-05). |
| Why `uint32_t` in the temperature maths? | 1023 × 500 = 511,500, which overflows 16 bits. |
| How would you remove the blocking delays? | Use a Timer0 compare interrupt as a 1 ms tick, with a non-blocking debounce state machine and scheduled tasks. |
| Where does the BOM saving come from? | The dev board becomes a bare MCU (−181), the shield becomes a bare LCD with 3 keys (−46), and the PCB adds +17.5. |
| What is still missing from the optimised BOM? | Crystal and load capacitors, decoupling, the regulator, the ISP header, the contrast potentiometer and flyback diodes (§8.4). |