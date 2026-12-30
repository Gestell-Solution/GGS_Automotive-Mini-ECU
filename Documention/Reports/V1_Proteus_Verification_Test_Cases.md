# Gestell Automotive Mini-ECU — V1.0 Hardware & Proteus Verification Test Plan

> **Document ID:** `QA-V1-PRO-001`  
> **Scope:** Firmware **V1.0 (Local Autonomous ECU)** on **ATmega128 @ 16 MHz**  
> **Target Binary:** [`Embedded/Firmware/Src/build/bin/Gestell_Automotive_Mini_ECU.hex`](../../Embedded/Firmware/Src/build/bin/Gestell_Automotive_Mini_ECU.hex)  
> **Hardware Schematic:** [`Embedded/HardwareDesign/AutoMotive_MiniECU.pdsprj`](../../Embedded/HardwareDesign/AutoMotive_MiniECU.pdsprj) ([PDF](../../Embedded/HardwareDesign/AutoMotive_MiniECU.PDF))  
> **Target Branch:** `Master`  
> **Date:** 2026-12-31

---

## 1. Test Environment, Schematic Mapping & Critical Tester Rules

Before running any test case, read **Sections 1.1 – 1.3** carefully. Every previous Proteus failure (`RV2` voltage shift, premature `PE7` presses, or `RESET/CLEAR` vs `PE7` confusion) is addressed directly below.

### 1.1 Critical Tester Rules (Read Before Testing)

> [!IMPORTANT]
> 1. **Reload the `.hex` Binary:** After any firmware rebuild, reload [`Gestell_Automotive_Mini_ECU.hex`](../../Embedded/Firmware/Src/build/bin/Gestell_Automotive_Mini_ECU.hex) into `U1 (ATMEGA128)` before starting Proteus.
> 2. **Do NOT Confuse the Two Reset Buttons:**
>    * **`FAULT RESET BUTTON` (`PE7 / INT7`):** Clears a latched fault and exits `SAFE MODE` to `STATE_OFF` **only when recovery conditions are met**.
>    * **`RESET/CLEAR` (`Pin 20 / RESET`):** Performs a **full MCU hardware reset**. It does **NOT** clear a stored DTC in EEPROM — if an un-cleared DTC exists in EEPROM, pressing `PE6` after reboot will send the ECU back to `SAFE MODE` (this is intentional safety persistence, tested in `TC-11`).
> 3. **Always Watch LCD Line 4 in `SAFE MODE` (`WAIT` vs `READY`):**
>    * `SAFE MODE` LCD now displays live readings on **Line 3** (`T:XX.XC V:XX.XV 100%`) and readiness on **Line 4**:
>      * **`WAIT: FIX SENS & RST`** → Conditions are not ready yet (sensor out of band, 4-sample moving average `200 ms` still settling, or `Fault_Batt` `200 ms` stability timer still running). **Presses on `PE7` during `WAIT` are intentionally ignored** (not latched).
>      * **`READY: PRESS PE7 RST`** → All conditions (`Temp < 75.0°C`, `12.0 V <= Batt <= 14.5 V`, `25 <= ADC <= 950`, stability timers) are satisfied. **Press `FAULT RESET BUTTON (PE7)` only after `READY: PRESS PE7 RST` appears.**
> 4. **Use the Real Nominal Band for `RV2` (`54% – 65%`, Default `58%`):** Never set `RV2` to `67% – 72%` as "nominal" (see Section 1.3).

### 1.2 Hardware & Simulation Pinout Setup (Proteus 8 Professional)

| Component / Instrument | Designator | Schematic Pin / Net | Configuration / Expected Baseline |
|:---|:---:|:---|:---|
| **Microcontroller** | `U1` | `ATMEGA128` | Clock = **16.000 MHz** (`X1`), Program = `Gestell_Automotive_Mini_ECU.hex`, `CKSEL` = Ext Crystal |
| **LCD 20×4** | `LCD2` (`LM044L`) | `RS=PC0`, `E=PC1`, `RW=GND`, `D4..D7=PC2..PC5` | `RV3 = 55%` (Contrast `VEE`) |
| **Engine Temp Sensor** | `U2` (`LM35`) | `PF0 / ADC0` (`R7=10Ω`, `C10=470nF`) | Nominal start: **`30.0°C – 45.0°C`** (`10 mV/°C`) |
| **Battery Divider** | `20V` + `R3` + `RV2` | `PF1 / ADC1` (`R3=30kΩ`, `RV2=10kΩ` rheostat to GND) | Nominal start: **`RV2 = 58%`** (~**13.0 V** on LCD) |
| **Cooling Fan & Driver** | `U5` (`L298`) + Motor | `ENA=PB4 (OC0)`, `IN1=VCC`, `IN2=GND` | Fast PWM ~977 Hz (`÷64`), `12V` supply (`VS`) |
| **Ignition Pushbutton** | `IGNITION BUTTON` | `PE6 / INT6` (`R5=10kΩ`, `R18=100Ω`, `C12=100nF`) | Falling-edge trigger, `200 ms` SW lockout |
| **Fault Reset Pushbutton** | `FAULT RESET BUTTON` | `PE7 / INT7` (`R4=10kΩ`, `R17=100Ω`, `C11=100nF`) | Falling-edge trigger (`SAFE MODE` recovery) |
| **MCU Reset Pushbutton** | `RESET/CLEAR` | `RESET` (Pin 20, `R1=10kΩ`, `C1=100nF`) | Active-LOW MCU hardware reset |
| **Power / Heartbeat LED** | `D1` (Green) | `PD4` (`R9=330Ω`) | ON steady in `OFF`; 1 Hz blink in `RUN`; OFF in `SAFE MODE` |
| **Engine Status LED** | `D2` (Blue) | `PD5` (`R10=330Ω`) | ON steady in `RUN`; OFF in all other states |
| **Warning LED** | `D3` (Yellow) | `PD6` (`R2=330Ω`) | OFF in normal states; **2 Hz blink** in `SAFE MODE` |
| **Alarm Buzzer** | `BUZ1` (`Q1` BC547) | `PD7` (`R19=1kΩ`, `D8=1N4148`) | OFF in normal states; **2 Hz pulsed** alarm in `FAULT`/`SAFE MODE` |
| **RS485 Transceiver** | `U3` (`MAX485`) | `PC7` (`RS485/Mode-PIN`) | Driven **HIGH** in `System_Init_MCAL()` (`RO` Hi-Z) |
| **Logic Analyzer** | `LA` | Ch A=`IGNITION`, Ch B=`Motor_PWM_A` (`PB4`) | Verify PWM duty cycle & ~977 Hz frequency |

### 1.3 Real Schematic `RV2` Rheostat Calibration Table (`AutoMotive_MiniECU.PDF`)

In the Proteus schematic, `RV2 (10kΩ)` is wired as a **variable resistor to GND** below `R3 (30kΩ)` from `20V`, while firmware computes `V_batt = 4 * V_adc`. Therefore the actual voltage displayed on the LCD follows:

$$V_{\text{batt\_LCD}} \approx 80.0 \times \frac{\text{RV2}\%}{300 + \text{RV2}\%}$$

| `RV2` Setting | Calculated `V_batt` (LCD) | Expected Raw ADC (`ADC1`) | Firmware Behavior (`RUN` / `POST` / `SAFE MODE` Recovery) |
|:---:|:---:|:---:|:---|
| **`0%`** | `0.0 V` | `0` (`<= 10`) | **`F003` Sensor Short-to-GND** (and `POST` fail) |
| **`10% – 45%`** | `2.58 V – 10.43 V` | `132 – 534` | **`F002` Under-Voltage** (`< 10.5 V`); use **`30%`** (`~7.27 V`, `ADC≈372`) for clean `F002` & `POST` fail |
| **`46% – 52%`** | `10.63 V – 11.82 V` | `544 – 605` | Valid in `RUN`, **REJECTED for `SAFE MODE` recovery** (`< 12.0 V`); e.g. `48%` reads `~11.0 V` |
| **`54% – 65%`** | **`12.20 V – 14.25 V`** | **`625 – 730`** | **TRUE NOMINAL BAND** (valid for `POST`, `RUN`, and `SAFE MODE` recovery `[12.0 V, 14.5 V]`; default **`58%`** ≈ `13.0 V`) |
| **`67% – 73%`** | `14.60 V – 15.66 V` | `748 – 802` | **TRAP ZONE:** Valid in `RUN` (`<= 16.0 V`), **BLOCKS `SAFE MODE` recovery** (`> 14.5 V`)! Do NOT use as nominal! |
| **`76% – 95%`** | `16.17 V – 19.24 V` | `828 – 985` | **`F002` Over-Voltage** (`> 16.0 V`); use **`85%`** (`~17.66 V`, `ADC≈904`) |
| **`100%`** | `20.0 V` | `1023` (`>= 1014`) | **`F003` Sensor Open / Short-to-High** |

> [!TIP]
> **Analog Sensor Recovery Limits (`Fault_Sensor.h`):**
> * `LM35` valid recovery range: **`12.2°C – 74.9°C`** (`ADC >= 25` and `< 75.0°C`).
> * Battery valid recovery range: **`12.0 V – 14.5 V`** (`RV2 = 54% – 65%`).
> * Whenever recovering from `0%` or `100%` `RV2`, wait **>= 250 ms** (or until LCD Line 4 changes to **`READY: PRESS PE7 RST`**) so the 4-sample moving average (`4 × 50 ms`) clears the old extreme reading.

---

## 2. Master Hardware Test Case Matrix

| ID | Category | Test Title | Priority |
|:---:|:---|:---|:---:|
| `TC-01` | Boot & Standby | Cold Power-On Boot, Standby LCD, LEDs & Peripheral Idle Check | 🔴 P0 |
| `TC-02` | State Isolation | Fault Suppression While ECU Is in `STATE_OFF` | 🔴 P0 |
| `TC-03` | Startup / POST | Ignition Start, Non-Blocking 2s Boot Splash & Transition to `RUN` | 🔴 P0 |
| `TC-04` | Startup / POST | POST Failure on Boot When Sensor Is Faulty (`F002` / `F003`) | 🔴 P0 |
| `TC-05` | Closed-Loop Control | Cooling Fan Linear PWM Control (`0% → 50% → 90%`) & `>= 100°C` Formatting | 🔴 P0 |
| `TC-06` | Normal Ignition Off | Ignition Debounce Lockout (`200 ms`) & Clean Shutdown (`RUN → OFF`) | 🟠 P1 |
| `TC-07` | FDIR — `F001` | Engine Over-Temp (`> 90°C`), `SAFE MODE` Lock, Non-Latching `PE7`, `75°C` Hysteresis & 3x Repeat | 🔴 P0 |
| `TC-08` | FDIR — `F002` | Battery Under/Over-Voltage, `[12.0V, 14.5V]` Band Rejection, 200ms Stability & Repeat Re-Arm | 🔴 P0 |
| `TC-09` | FDIR — `F003` | Sensor Open-Circuit & Short-to-GND (`ADC0` & `ADC1`), Priority over `F001/F002` & Recovery | 🔴 P0 |
| `TC-10` | Hardware / Safety | Motor Encoder Feedback Isolation (`PE4/PE5`) & `RS485` Hi-Z Check (`PC7`) | 🟠 P1 |
| `TC-11` | Persistence / Reset | Hardware Reset Mid-Run & EEPROM DTC Persistence (`Case A–D`: `F001`, `F002`, `F003`) | 🔴 P0 |
| `TC-12` | Fault Isolation | Multi-Fault Recovery Lockout & Cross-Fault Debounce Reset (Human-Paced) | 🟠 P1 |
| `TC-13` | Cold EEPROM / WDT | Fresh `0xFF` EEPROM Format Without Watchdog Reset (`F005`) | 🟠 P1 |
| `TC-14` | Boundary Precision | Threshold Boundary Verification (`40°C`, `75°C`, `90°C`, `10.5V`, `12.0V`, `14.5V`, `16.0V`) | 🟠 P1 |
| `TC-15` | Diagnostic Safety | `STATE_DIAGNOSTIC` Over-Temp (`F001`) & Saturation (`F003`) Safety Abort | 🟡 P2 |
| `TC-16` | Host Unit Tests | Automated Unity Suite (`MCAL`, `HAL`, `APP` — 115 Tests) & Zero-Warning AVR Build | 🔴 P0 |

---

## 3. Detailed Hardware Test Cases

---

### `TC-01` — Cold Power-On Boot, Standby LCD, LEDs & Peripheral Idle Check

* **Priority:** 🔴 P0
* **Environment:**
  * Clean EEPROM (`0xFF` or no active DTC), `U2 (LM35) = 30.0°C`, `RV2 = 58%` (`~13.0 V`).
  * Both `IGNITION` (`PE6`) and `FAULT RESET` (`PE7`) unpressed (HIGH via `10kΩ` pull-ups).
* **Execution Steps:**
  1. Load `Gestell_Automotive_Mini_ECU.hex` into `U1 (ATMEGA128)`.
  2. Start Proteus simulation and observe the system for **5 seconds** without pressing any button.
  3. Inspect `LCD2`, LEDs (`D1`, `D2`, `D3`), `BUZ1`, Motor `U5`, and pin `PC7`.
* **Expected Results:**
  * `LCD2` displays the Standby layout within `200 ms`:
    * Line 1: `MODE: OFF   IGN: OFF`
    * Line 2: `STANDBY V1.0-OFFLINE`
    * Line 3: `ACTUATORS: SILENCED `
    * Line 4: `PRESS START TO CRANK`
  * **LEDs:** `D1` (Green `PD4`) is **ON** steady; `D2` (Blue `PD5`) is **OFF**; `D3` (Yellow `PD6`) is **OFF**.
  * **Actuators:** Motor is completely stopped (`0.00`), `PB4 (OC0)` is `LOW`, `BUZ1 (PD7)` is silent (`LOW`).
  * **Bus Safety:** `PC7` (`RS485/Mode-PIN`) is **HIGH**, keeping `MAX485 RO` Hi-Z.
  * **Watchdog Stability:** System remains steady in `STATE_OFF` for all 5 seconds without resetting.

---

### `TC-02` — Fault Suppression While ECU Is in `STATE_OFF`

* **Priority:** 🔴 P0
* **Objective:** Verify out-of-range sensors while ignition is OFF do **not** trigger `FAULT`, spin the fan, log DTCs, or lock out `STATE_OFF`.
* **Environment:** Start from `TC-01` steady `STATE_OFF`.
* **Execution Steps:**
  1. Raise `U2 (LM35)` to **`95.0°C`** and hold for **2 seconds**.
  2. Lower `RV2` to **`30%`** (`~7.3 V`) and hold for **2 seconds**.
  3. Set `RV2` to **`100%`** (`20.0 V`) and hold for **1 second**.
  4. Return `U2 (LM35)` to **`30.0°C`** and `RV2` to **`58%`** (`~13.0 V`), wait **500 ms**.
  5. Press **`IGNITION BUTTON` (`PE6`)** once.
* **Expected Results:**
  * During steps 1–3: `LCD2` stays on `MODE: OFF   IGN: OFF`, Motor stays `0.00`, `D3` stays **OFF**, `BUZ1` stays **OFF**.
  * During step 5: ECU accepts ignition normally and transitions to `STATE_START -> STATE_RUN`.

---

### `TC-03` — Ignition Start, Non-Blocking 2s Boot Splash & Transition to `RUN`

* **Priority:** 🔴 P0
* **Environment:** ECU in `STATE_OFF`, `U2 (LM35) = 35.0°C`, `RV2 = 58%` (`~13.0 V`).
* **Execution Steps:**
  1. Press and release **`IGNITION BUTTON` (`PE6`)**.
  2. Observe `LCD2` continuously over the next **2.5 seconds**.
  3. Once `MODE: RUN` appears, observe `D1`, `D2`, `D3`, `LCD2` icons, and readings for **5 seconds**.
* **Expected Results:**
  * Immediately on `PE6`, ECU enters `STATE_START` and cycles smoothly through the 3-phase animated POST screen:
    * `0.0 – 0.6 s`: `  GESTELL MINI-ECU  ` / `FIRMWARE V1.0.0-OFF ` / `ATMEGA128 @ 16.000M ` / `BOOTING SYSTEM..... `
    * `0.6 – 1.4 s`: `POST: SENSORS CHECK ` / `LM35 TEMP ADC0: [OK]` / `BATT VOLT ADC1: [OK]` / `HARNESS SIG: PASSED `
    * `1.4 – 2.0 s`: `POST: ACTUATOR CHECK` / `PWM FAN PB4: READY  ` / `SAFETY GUARD: ARMED ` / `SYSTEM READY TO RUN `
  * At `~2.0 s`, ECU transitions to `STATE_RUN`:
    * `LCD2` Line 1: `MODE: RUN   IGN: ON`
    * `LCD2` Line 2: `35.x°C` (with valid Degree icon) and Battery icon + `13.0V` (±0.2V).
    * `LCD2` Line 3: Fan icon + `FAN:  0% FLT: NONE`
    * `LCD2` Line 4: Bluetooth icon + `BT:DISC  ` + Wi-Fi icon + `WF:DISC   `
    * **LEDs:** `D1` (Green `PD4`) blinks at **1 Hz**; `D2` (Blue `PD5`) is **ON** steady; `D3` (Yellow `PD6`) is **OFF**.
    * **Motor:** Stopped (`0.00`) since `35.0°C <= 40.0°C`.

---

### `TC-04` — POST Failure on Boot When Sensor Is Faulty (`F002` / `F003`)

* **Priority:** 🔴 P0
* **Objective:** Verify `State_START_OnRun()` performs fresh ADC reads and aborts to `FAULT -> SAFE MODE` if battery or sensor harness fails during startup.
* **Environment:** ECU in `STATE_OFF`.
* **Execution Steps:**
  1. **Part A (`F002` on Boot):** Set `RV2 = 30%` (`~7.3 V`, `rawADC ≈ 372 < 500`), `U2 = 35.0°C`. Press **`IGNITION BUTTON` (`PE6`)**. Observe `LCD2`, `D3`, `BUZ1`, and Motor within **200 ms**.
  2. Restore `RV2 = 58%` (`~13.0 V`). Wait until `LCD2` Line 4 shows **`READY: PRESS PE7 RST`**, then press **`FAULT RESET BUTTON` (`PE7`)**.
  3. **Part B (`F003` on Boot):** Set `U2 = 0.0°C` (or `RV2 = 100%`). Press **`PE6`**. Verify `DTC:F003 (SENS-DISC)`, restore sensor to nominal (`35.0°C`, `58%`), wait for **`READY: PRESS PE7 RST`**, press **`PE7`**.
* **Expected Results:**
  * Part A: Within `~60–100 ms`, POST aborts before 2.0 s, logs `F002`, and enters `SAFE MODE` showing **`DTC:F002 (BATT-VOLT)`** with Motor `100%`, `D3` & `BUZ1` at `2 Hz`.
  * Part B: POST aborts and shows **`DTC:F003 (SENS-DISC)`**.
  * After each `PE7` recovery when `READY` is shown, ECU cleanly returns to `MODE: OFF   IGN: OFF` with `D1 = ON`, `D2 = OFF`, `D3 = OFF`, `BUZ1 = OFF`, Motor = `0%`.

---

### `TC-05` — Cooling Fan Linear PWM Control (`0% → 50% → 90%`) & `>= 100°C` Formatting

* **Priority:** 🔴 P0
* **Environment:** ECU in `STATE_RUN`, `RV2 = 58%` (`~13.0 V`), Logic Analyzer attached to `PB4`.
* **Execution Steps:**
  1. Set `U2 (LM35)` to **`40.0°C`** and wait 1 s.
  2. Set `U2 (LM35)` to **`65.0°C`** and wait 1 s.
  3. Set `U2 (LM35)` to **`85.0°C`** and wait 1 s.
  4. Temporarily set `U2 (LM35)` to **`100.0°C`** (just long enough to observe `LCD2` formatting, or check `>= 100°C` formatting in `SAFE MODE` Line 3 before `F001` trips at `40 ms`).
* **Expected Results:**
  * `40.0°C`: `FAN:  0%`, `PB4` static `LOW`, Motor `0.00`.
  * `65.0°C`: `65.x°C`, `FAN: 50%` (±1%), `PB4` outputs ~`977 Hz` at ~`50%` duty.
  * `85.0°C`: `85.x°C`, `FAN: 90%` (±1%), `PB4` outputs ~`90%` duty.
  * `>= 100°C`: Degree/C characters align cleanly without overflowing column 11 (`100.x°C`).

---

### `TC-06` — Ignition Debounce Lockout (`200 ms`) & Clean Shutdown (`RUN → OFF`)

* **Priority:** 🟠 P1
* **Environment:** ECU in `STATE_RUN`, `U2 (LM35) = 65.0°C` (Fan ~50%), `RV2 = 58%`.
* **Execution Steps:**
  1. Press **`IGNITION BUTTON` (`PE6`)** once to shut down.
  2. Immediately (`< 150 ms`) press `PE6` rapidly twice, then wait 1 s.
  3. Inspect `LCD2`, LEDs, and Motor.
* **Expected Results:**
  * First press transitions `RUN -> OFF`.
  * Rapid repeat inside `200 ms` lockout (`IGNITION_DEBOUNCE_LOCKOUT_MS`) is ignored.
  * In `STATE_OFF`: `LCD2` shows `MODE: OFF   IGN: OFF`, `D1` (Green) is **ON** steady, `D2` (Blue) is **OFF**, `D3` (Yellow) is **OFF**, Motor stops (`0%`).

---

### `TC-07` — Engine Over-Temperature (`F001`), `SAFE MODE` Lock, Non-Latching `PE7`, `75°C` Hysteresis & 3x Repeat

* **Priority:** 🔴 P0
* **Environment:** ECU in `STATE_RUN`, `U2 (LM35) = 70.0°C`, `RV2 = 58%` (`~13.0 V`).
* **Execution Steps:**
  1. Increase `U2 (LM35)` to **`92.0°C`** (`> 90.0°C`, `< 1014` ADC).
  2. Observe `LCD2`, `D1`, `D2`, `D3`, `BUZ1`, and Motor `U5` within **100 ms**.
  3. Press **`IGNITION BUTTON` (`PE6`)** while in `SAFE MODE`.
  4. Lower `U2 (LM35)` to **`80.0°C`** (`>= 75.0°C`). Confirm Line 4 shows **`WAIT: FIX SENS & RST`**. Press **`FAULT RESET` (`PE7`)** and wait 1 s.
  5. Lower `U2 (LM35)` to **`70.0°C`** (`< 75.0°C`) and wait **1 s WITHOUT pressing `PE7`**. Confirm Line 4 switches to **`READY: PRESS PE7 RST`** while remaining in `SAFE MODE`.
  6. Now press **`FAULT RESET` (`PE7`)** once.
  7. **Repeatability (2nd & 3rd Occurrences in same power cycle):** Press `PE6` -> wait for `RUN` -> raise `U2` to `92.0°C` -> verify `DTC:F001` -> cool to `70.0°C` -> wait for `READY` -> press `PE7`. Repeat one more time (3rd occurrence).
* **Expected Results:**
  * Step 2: Within `<= 50 ms`, ECU enters `SAFE MODE`:
    * Line 1: `!CRITICAL FAULT DET!`
    * Line 2: **`DTC:F001 (OVER-TEMP)`** (never `DTC: NONE`)
    * Line 3: `T:92.xC V:13.0V 100%`
    * Line 4: `WAIT: FIX SENS & RST`
    * Motor `100%`, `D3` & `BUZ1` at `2 Hz`, `D1` & `D2` **OFF**.
  * Step 3: `PE6` completely ignored.
  * Step 4–5: `PE7` while `Temp >= 75°C` is rejected and **not latched**; cooling to `70°C` updates Line 4 to **`READY: PRESS PE7 RST`** without auto-exiting.
  * Step 6: Fresh `PE7` clears `F001`, silences `BUZ1`, turns `D3` **OFF**, resets fan to `0%`, turns `D1` **ON**, transitions to `MODE: OFF`.
  * Step 7: 2nd and 3rd `F001` faults trigger cleanly and display **`DTC:F001 (OVER-TEMP)`** every time.

---

### `TC-08` — Battery Under/Over-Voltage (`F002`), `[12.0V, 14.5V]` Band Check, 200ms Stability & Repeat Re-Arm

* **Priority:** 🔴 P0
* **Environment:** ECU in `STATE_RUN`, `U2 (LM35) = 45.0°C`, `RV2 = 58%` (`~13.0 V` on LCD).
* **Execution Steps:**
  1. Lower `RV2` to **`30%`** (`~7.3 V < 10.5 V`, `ADC ≈ 372 > 10`). Wait `200 ms`.
  2. Observe `LCD2`, Motor, `D3`, and `BUZ1`.
  3. Set `RV2` to **`48%`** (`~11.0 V` — valid in `RUN`, **below** `12.0 V` recovery min). Confirm Line 3 shows `V:11.0V` and Line 4 shows **`WAIT: FIX SENS & RST`**. Press **`PE7`**.
  4. Set `RV2` to **`68%`** (`~14.8 V` — valid in `RUN`, **above** `14.5 V` recovery max). Confirm Line 4 remains **`WAIT: FIX SENS & RST`**. Press **`PE7`**.
  5. Set `RV2` to **`58%`** (`~13.0 V` — inside `[12.0V, 14.5V]`). Wait until Line 4 switches to **`READY: PRESS PE7 RST`** (`~400 ms`), then press **`PE7`**.
  6. Re-start ECU (`PE6`), wait for `MODE: RUN`, then raise `RV2` to **`85%`** (`~17.7 V > 16.0 V`, `ADC < 1014`).
  7. Restore `RV2` to **`58%`**, wait for **`READY: PRESS PE7 RST`**, press **`PE7`**.
* **Expected Results:**
  * Step 1–2: Enters `SAFE MODE` showing **`DTC:F002 (BATT-VOLT)`**, Motor `100%`, `D3` & `BUZ1` at `2 Hz`.
  * Step 3–4: Both `11.0 V` and `14.8 V` are rejected for recovery and early `PE7` presses are discarded.
  * Step 5: Once `READY: PRESS PE7 RST` appears, `PE7` transitions cleanly to `MODE: OFF`.
  * Step 6–7: Second `F002` (Over-Voltage) triggers cleanly, displays **`DTC:F002 (BATT-VOLT)`**, and recovers cleanly.

---

### `TC-09` — Sensor Disconnection / Saturation (`F003`) Detection & Recovery (`ADC0` & `ADC1`)

* **Priority:** 🔴 P0
* **Environment:** ECU in `STATE_RUN`, `U2 (LM35) = 45.0°C`, `RV2 = 58%` (`~13.0 V`).
* **Execution Steps:**
  1. **Battery Open-Circuit (`ADC >= 1014`):** Set `RV2` directly to **`100%`** (`20.0 V`, `rawADC = 1023`) — avoid pausing in `76%–95%`. Wait `200 ms`.
  2. Observe `LCD2`.
  3. Set `RV2` back to **`58%`** (`~13.0 V`). Observe Line 3 voltage settling (`20.0V -> 13.0V`) and wait until Line 4 displays **`READY: PRESS PE7 RST`**, then press **`PE7`**.
  4. **Battery Short-to-GND (`ADC <= 10`):** Restart (`PE6 -> RUN`), set `RV2` directly to **`0%`** (`0.0 V`). Wait `200 ms`. Verify `DTC:F003`, restore `RV2 = 58%`, wait for **`READY: PRESS PE7 RST`**, press **`PE7`**.
  5. **LM35 Short-to-GND (`ADC <= 10`):** Restart (`PE6 -> RUN`), set `U2 (LM35)` to **`0.0°C`** (`rawADC = 0`). Wait `200 ms`. Verify `DTC:F003`, then set `U2` to **`20.0°C`** (`rawADC ≈ 41 >= 25`) to verify room-temperature recovery works, wait for **`READY: PRESS PE7 RST`**, press **`PE7`**.
* **Expected Results:**
  * Steps 1, 4, 5: ECU latches **`DTC:F003 (SENS-DISC)`** (never `DTC: NONE`, never `F002`) and enters `SAFE MODE`.
  * Steps 3, 4, 5: Once filters settle (`~200 ms`), Line 4 shows **`READY: PRESS PE7 RST`** and pressing `PE7` recovers cleanly to `MODE: OFF`.

---

### `TC-10` — Motor Encoder Feedback Isolation (`PE4/PE5`) & `RS485` Hi-Z Check (`PC7`)

* **Priority:** 🟠 P1
* **Environment:** ECU in `STATE_RUN`, `U2 (LM35) = 85.0°C` (Motor spinning at ~90%, generating encoder pulses on `PE4/INT4` and `PE5/INT5`).
* **Execution Steps:**
  1. Observe `PE4` and `PE5` pins toggling in Proteus while motor runs for **5 seconds**.
  2. Probe `PC7` (`RS485/Mode-PIN`) and `PE0` (`UART_RX`).
* **Expected Results:**
  * Continuous motor encoder pulses on `PE4`/`PE5` **never** falsely trigger `IGNITION_OFF` or `FAULT_RESET`.
  * `PC7` remains **HIGH (`5V`)**, keeping `U3 (MAX485)` receiver output disabled (`RO` Hi-Z).

---

### `TC-11` — Hardware Reset Mid-Run & EEPROM DTC Persistence Across Power Cycle

* **Priority:** 🔴 P0
* **Environment:** ECU in `STATE_RUN`, `U2 (LM35) = 45.0°C`, `RV2 = 58%` (`~13.0 V`).
* **Execution Steps:**
  1. **Case A (Un-cleared `F001` before Hardware Reset):** Trigger `F001` (`U2 = 92.0°C`) -> confirm `LCD2` shows **`DTC:F001 (OVER-TEMP)`** -> cool `U2` to **`35.0°C`** (**do NOT press `PE7`**) -> press MCU **`RESET/CLEAR`** (Pin 20) or restart Proteus simulation -> press **`PE6` (`IGNITION`)**.
  2. **Case B (Cleared `F001` via `PE7` before Hardware Reset):** Starting from `Case A`'s `SAFE MODE` at `35.0°C` (`RV2 = 58%`), confirm Line 4 shows **`READY: PRESS PE7 RST`** -> press **`FAULT RESET BUTTON` (`PE7`)** (NOT `RESET/CLEAR`!) -> confirm `LCD2` returns to `MODE: OFF   IGN: OFF` -> NOW press **`RESET/CLEAR`** (Pin 20) or power-cycle Proteus -> press **`PE6` (`IGNITION`)**.
  3. **Case C (`F002` & `F003` EEPROM Persistence):**
     * Repeat `Case A` with **`F002`** (`RV2 = 30%` -> restore `RV2 = 58%` without pressing `PE7` -> press `RESET/CLEAR` -> press `PE6`). Clear via `PE7` afterward.
     * Repeat `Case A` with **`F003`** (`RV2 = 100%` -> restore `RV2 = 58%` without pressing `PE7` -> press `RESET/CLEAR` -> press `PE6`). Clear via `PE7` afterward.
  4. **Case D (Clear -> Re-trigger -> Hardware Reset):** Trigger `F001` -> cool to `35.0°C` -> wait for `READY` -> clear via `PE7` -> press `PE6` (`RUN`) -> trigger `F001` a **second** time -> cool to `35.0°C` -> press **`RESET/CLEAR`** without pressing `PE7` -> press **`PE6`**.
* **Expected Results:**
  * **Case A:** After reboot, pressing `PE6` enters `START` and immediately trips to `SAFE MODE` displaying **`DTC:F001 (OVER-TEMP)`** (never enters `RUN`).
  * **Case B:** Pressing `PE7` clears `F001` in EEPROM; after `RESET/CLEAR`, pressing `PE6` completes the 2s POST and enters **`STATE_RUN`** normally.
  * **Case C:** Reboot + `PE6` restores the exact persisted fault (**`DTC:F002`** or **`DTC:F003`**) in `SAFE MODE`.
  * **Case D:** Re-occurring `F001` clears `DTC_FLAG_CLEARED` in EEPROM and persists across `RESET/CLEAR`, tripping `SAFE MODE` (`DTC:F001`) on `PE6`.

---

### `TC-12` — Multi-Fault Recovery Lockout & Cross-Fault Debounce Isolation (Human-Paced)

* **Priority:** 🟠 P1
* **Objective:** Verify that `SAFE MODE` enforces ALL sensor recovery guards simultaneously (no matter which fault tripped) and resets all fault latches/counters on exit without requiring fast `<20 ms` Proteus clicks.
* **Environment:** ECU in `STATE_RUN`, `U2 = 45.0°C`, `RV2 = 58%` (`~13.0 V`).
* **Execution Steps:**
  1. Raise `U2` to **`92.0°C`** to trigger **`F001` (`DTC:F001`)**.
  2. While in `SAFE MODE`, lower `RV2` to **`30%`** (`~7.3 V`), and cool `U2` to **`45.0°C`**.
  3. Observe Line 3 & Line 4 (`T:45.0C V: 7.3V 100%` / `WAIT: FIX SENS & RST`) and press **`PE7`**.
  4. Restore `RV2` to **`58%`** (`~13.0 V`). Wait for **`READY: PRESS PE7 RST`**, then press **`PE7`** -> exits to `STATE_OFF`.
  5. Press **`PE6`** -> enter `STATE_RUN` at `45.0°C` and `58%` -> raise `U2` to **`88.0°C`** (below `90.0°C`) and set `RV2` to **`54%`** (`~12.2 V`) -> wait **3 seconds** in `RUN`.
* **Expected Results:**
  * Step 3: Even though `F001` triggered first and temperature is now `45.0°C < 75.0°C`, bad battery (`7.3 V`) keeps `SAFE MODE` locked and rejects `PE7`.
  * Step 4–5: `PE7` clears all fault modules (`Fault_Temp`, `Fault_Batt`, `Fault_Sensor`), and subsequent `RUN` at `88.0°C` / `12.2 V` remains stable without false-tripping.

---

### `TC-13` — Fresh `0xFF` EEPROM Format Without Watchdog Reset (`F005`)

* **Priority:** 🟠 P1
* **Execution Steps:**
  1. Erase `U1 (ATMEGA128)` internal EEPROM to `0xFF` in Proteus properties.
  2. Start simulation, wait **5 seconds** in `STATE_OFF`, then press **`PE6`**.
* **Expected Results:**
  * WDT is armed after `DTC_Init()` formats EEPROM; no Watchdog reset occurs in `STATE_OFF`, and `PE6` enters `STATE_RUN` cleanly (`FLT: NONE`, never `F005`).

---

### `TC-14` — Threshold Boundary Verification (`40°C`, `75°C`, `90°C`, `10.5V`, `12.0V`, `14.5V`, `16.0V`)

* **Priority:** 🟠 P1
* **Objective:** Confirm exact boundary operators (`>` vs `>=`, `<` vs `<=`) in `RUN` and `SAFE MODE`.
* **Execution Steps & Expected Results:**
  1. **Fan Turn-On Boundary (`RUN`):** `U2 = 40.0°C` -> `FAN: 0%`; `U2 = 41.0°C` -> `FAN: 2%`.
  2. **Over-Temp Boundary (`RUN`):** `U2 = 90.0°C` -> stays in `RUN` (`FAN: 100%`, `FLT: NONE`) for 2 s; `U2 = 91.0°C` -> trips `F001` within `50 ms`.
  3. **Hysteresis Boundary (`SAFE MODE`):** At `U2 = 75.0°C` -> Line 4 stays `WAIT: FIX SENS & RST`; at `U2 = 74.0°C` -> Line 4 becomes `READY: PRESS PE7 RST`.
  4. **Battery Boundaries (`RUN` & `SAFE MODE`):**
     * In `RUN`: `10.6 V` (`46%`) stays in `RUN`; `< 10.5 V` (`30%`) trips `F002`.
     * In `RUN`: `15.6 V` (`73%`) stays in `RUN`; `> 16.0 V` (`85%`) trips `F002`.
     * In `SAFE MODE`: `11.8 V` (`52%`) and `14.6 V` (`67%`) show `WAIT`; `12.2 V – 14.3 V` (`54% – 65%`) show `READY`.

---

### `TC-15` — `STATE_DIAGNOSTIC` Over-Temp (`F001`) & Saturation (`F003`) Safety Abort

* **Priority:** 🟡 P2
* **Execution Steps:**
  1. Enter `STATE_DIAGNOSTIC` (via diagnostic trigger / V2 hook) and raise `U2` to **`92.0°C`** (Test A) or **`0.0°C` / `ADC >= 1014`** (Test B).
* **Expected Results:**
  * Diagnostic session aborts immediately into `SAFE MODE` showing **`DTC:F001 (OVER-TEMP)`** (Test A) or **`DTC:F003 (SENS-DISC)`** (Test B) — never `DTC: NONE`.

---

### `TC-16` — Host Unity Unit-Test Verification (`MCAL`, `HAL`, `APP`) & AVR Build Gate

* **Priority:** 🔴 P0
* **Execution Steps:**
  1. Run `make clean-build && make build` and `make clean-test && make test HOST_CC=gcc GCOV=gcov` inside `Embedded/`.
* **Expected Results:**
  * `avr-gcc` compiles with **0 errors, 0 warnings** (`-Wall -Wextra`).
  * All 8 Unity test suites pass (**`115/115` tests, `0` failures**): `test_EXTI` (46), `test_GIE` (18), `test_FAN` (36), `test_DTC_Manager` (5), `test_Fault_Temp` (3), `test_Fault_Batt` (3), `test_Fault_Sensor` (2), `test_State_Safe_Mode` (2).

---

## 4. Sign-Off Checklist (V1.0 Gate)

| Check | Requirement | Pass / Fail | Notes |
|:---|:---|:---:|:---|
| Build (`avr-gcc`) | `0` errors, `0` warnings (`-Wall -Wextra`) | ✅ Pass | `19032 B` text, `1320 B` data, `1186 B` bss |
| Host Unit Tests (`TC-16`) | All 8 Unity suites pass (`115/115`) | ✅ Pass | Verified with `make test HOST_CC=gcc GCOV=gcov` |
| `TC-01` – `TC-08` | Standby, OFF isolation, POST, Fan PWM, `F001`/`F002` + Repeat | ✅ / ⬜ | Passed in prior run; re-verify `SAFE MODE` LCD Line 3/4 |
| `TC-09` | `F003` Open/Short detection & `READY: PRESS PE7 RST` recovery | ⬜ Re-Test Pending | Verified `ADC_VALID_MIN=25` + `RV2 54–65%` + LCD `READY` cue |
| `TC-10` | `PE4/PE5` encoder & `PC7` `MAX485` Hi-Z isolation | ✅ Pass | Verified in `hw_testcases_report (1).md` |
| `TC-11` – `TC-14` | EEPROM Persistence (`A–D`), Multi-Fault Lockout, Fresh `0xFF`, Boundaries | ⬜ Re-Test Pending | Use `PE7` (not `RESET/CLEAR`) for recovery in `TC-11 Case B` |
| `TC-15` | `STATE_DIAGNOSTIC` Over-Temp / Saturation abort | ✅ Pass | Verified in `hw_testcases_report (1).md` |
| GitHub Actions | `embedded-ci` green (`build`, `unit-tests`, `coverage`, `misra-c`, `size`) | ⬜ Pending | |
