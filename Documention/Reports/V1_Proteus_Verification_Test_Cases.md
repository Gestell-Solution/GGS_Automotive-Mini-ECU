# Gestell Automotive Mini-ECU — V1.0 Proteus Verification & Test Plan

> **Document ID:** `QA-V1-PRO-001`  
> **Scope:** Firmware **V1.0 (Local Autonomous ECU)** on **ATmega128 @ 16 MHz**  
> **Target Binary:** [`Embedded/Firmware/Src/build/bin/Gestell_Automotive_Mini_ECU.hex`](../../Embedded/Firmware/Src/build/bin/Gestell_Automotive_Mini_ECU.hex)  
> **Hardware Schematic:** [`Embedded/HardwareDesign/AutoMotive_MiniECU.pdsprj`](../../Embedded/HardwareDesign/AutoMotive_MiniECU.pdsprj) ([PDF](../../Embedded/HardwareDesign/AutoMotive_MiniECU.PDF))  
> **Target Branch:** `Master` (post-V1.0 runtime & DTC/EEPROM fixes)  
> **Date:** 2026-12-30

---

## 1. Test Environment & Baseline Setup

Before running any test case, configure the Proteus simulation environment with the exact baseline below so all measurements, thresholds, and pin states match the V1.0 firmware and schematic.

### 1.1 Hardware & Simulation Setup (Proteus 8 Professional)

| Component / Instrument | Designator | Schematic Pin / Net | Configuration / Value |
|:---|:---:|:---|:---|
| **Microcontroller** | `U1` | ATmega128 | Clock = **16.000 MHz** (`X1`), Program File = `Gestell_Automotive_Mini_ECU.hex`, `CKSEL` = External Crystal |
| **LCD 20×4** | `LCD2` (`LM044L`) | `RS=PC0`, `E=PC1`, `RW=GND`, `D4..D7=PC2..PC5` | `RV3 = 55%` (Contrast `VEE`) |
| **Engine Temp Sensor** | `U2` (`LM35`) | `PF0 / ADC0` (`R7=10Ω`, `C10=470nF`) | Nominal start: **`30.0°C`** (10 mV/°C → 0.30 V) |
| **Battery Voltage Divider** | `20V` + `R3` + `RV2` | `PF1 / ADC1` (`R3=30kΩ`, `RV2=10kΩ`, 4:1 ratio) | Nominal start: **`RV2 = 63%`** (~**12.6 V**, ADC ≈ 645) |
| **Cooling Fan & Driver** | `U5` (`L298`) + Motor | `ENA=PB4 (OC0)`, `IN1=VCC`, `IN2=GND` | Fast PWM ~977 Hz (`÷64`), `12V` motor supply (`VS`) |
| **Ignition Pushbutton** | `IGNITION BUTTON` | `PE6 / INT6` (`10kΩ` pull-up + RC) | Falling-edge trigger, 200 ms SW lockout |
| **Fault Reset Pushbutton** | `FAULT RESET BUTTON` | `PE7 / INT7` (`10kΩ` pull-up + RC) | Falling-edge trigger (Safe Mode recovery) |
| **MCU Reset Pushbutton** | `RESET/CLEAR` | `RESET` (Pin 20) | Active-LOW hardware reset |
| **Power / Heartbeat LED** | `D1` (Green) | `PD4` (`330Ω`) | Initialized ON in HAL; 1 Hz blink in `RUN` |
| **Engine Status LED** | `D2` (Blue) | `PD5` (`330Ω`) | ON steady in `RUN`; OFF in all other states |
| **Warning LED** | `D3` (Yellow) | `PD6` (`330Ω`) | OFF in normal states; 2 Hz blink in `SAFE MODE` |
| **Alarm Buzzer** | `BUZ1` (`Q1` BC547) | `PD7` (`R19=1kΩ`, `D8=1N4148`) | OFF in normal states; 2 Hz pulsed alarm in `FAULT`/`SAFE MODE` |
| **RS485 Transceiver** | `U3` (`MAX485`) | `PC7` (`RS485/Mode-PIN`) | Driven `HIGH` in `System_Init_MCAL()` (`RO` Hi-Z) |
| **Logic Analyzer** | `ATMEGA-UART` / LA | Ch A=`IGNITION`, Ch B=`Motor_PWM_A` (`PB4`) | Used to verify PWM duty cycle & frequency (~977 Hz) |

### 1.2 Quick Reference: Battery Potentiometer (`RV2`) Voltage Mapping

Because `R3 = 30kΩ` and `RV2 = 10kΩ` form a **4:1 divider** fed from `20V`:

$$V_{\text{batt}} \approx 20.0 \times \frac{\text{RV2}\%}{100} \quad (\text{10-bit ADC} \approx \text{RV2}\% \times 10.23)$$

| `RV2` Setting | Ideal `V_batt` | Proteus Observed LCD Reading (`hw_testcases_report`) | Expected Raw ADC (`ADC1`) | Firmware Interpretation |
|:---:|:---:|:---:|:---:|:---|
| `0%` | `0.0 V` | `0.0 V` | `0` (`<= 10`) | **F003** Sensor Short-to-GND |
| `<= 30%` | `6.0 V` | `< 10.5 V` | `< 500` | **F002** Under-Voltage (`< 10.5 V` and POST Fail) |
| `48%` | `9.6 V` | `~11.0 V` | `~563` | Valid in `RUN`, **Out of `[12.0V, 14.5V]` recovery band** |
| `55% – 72%` | `11.0 V – 14.4 V` | `~12.4 V – 14.4 V` | `~634 – 737` | **Nominal** (valid for POST, `RUN`, and `F002` Recovery) |
| `85%` | `17.0 V` | `> 16.0 V` | `~870` | **F002** Over-Voltage (`> 16.0 V`) |
| `100%` | `20.0 V` | `20.0 V` | `1023` (`>= 1014`) | **F003** Sensor Open / Short-to-High |

> **Calibration Note:** Because Proteus `RV2` exhibited a `+1.4 V` offset vs. the ideal linear ratio (`48% -> 11.0 V`, `55% -> 12.4 V`), always verify the **displayed LCD voltage** when setting `F002` test thresholds.

---

## 2. Master Test Case Matrix

| ID | Category | Test Title | Priority |
|:---:|:---|:---|:---:|
| `TC-01` | Boot & Standby | Cold Power-On Boot, Standby LCD & Peripheral Idle Check | 🔴 P0 |
| `TC-02` | State Isolation | Fault Suppression While ECU Is in `STATE_OFF` | 🔴 P0 |
| `TC-03` | Startup / POST | Ignition Start, Non-Blocking 2s Boot Splash & Transition to `RUN` | 🔴 P0 |
| `TC-04` | Startup / POST | POST Failure on Boot When Sensor Is Faulty (`F002` / `F003`) | 🔴 P0 |
| `TC-05` | Closed-Loop Control | Cooling Fan Linear PWM Control (`0%` → `50%` → `90%`) & `>= 100°C` Formatting | 🔴 P0 |
| `TC-06` | Normal Ignition Off | Ignition Debounce Lockout & Clean Shutdown (`RUN` → `OFF`) | 🟠 P1 |
| `TC-07` | FDIR — `F001` | Engine Over-Temperature (`> 90°C`), `SAFE MODE` Lock, Buzzer/LED & 75°C Hysteresis Recovery | 🔴 P0 |
| `TC-08` | FDIR — `F002` | Battery Under-Voltage (`< 10.5V`) & Over-Voltage (`> 16.0V`), 200ms Stability & Re-Arm | 🔴 P0 |
| `TC-09` | FDIR — `F003` | Sensor Disconnection / Saturation (`ADC <= 10` or `>= 1014`) Detection & Recovery | 🔴 P0 |
| `TC-10` | Hardware / Safety | Motor Encoder Feedback Isolation (`PE4/PE5`) & `RS485` Hi-Z Check (`PC7`) | 🟠 P1 |
| `TC-11` | Persistence / Reset | Hardware Reset Mid-Run & EEPROM DTC Persistence Across Power Cycle | 🔴 P0 |
| `TC-12` | Fault Isolation | Cross-Fault Debounce Reset & Multi-Fault Recovery Isolation | 🟠 P1 |
| `TC-13` | Cold EEPROM / WDT | Fresh `0xFF` EEPROM Format Without Watchdog Reset | 🟠 P1 |
| `TC-14` | Diagnostic Safety | `STATE_DIAGNOSTIC` Over-Temp (`F001`) & Saturation (`F003`) Abort | 🟡 P2 |
| `TC-15` | Host Unit Tests | Automated Unity Suite (`MCAL`, `HAL`, `APP` — 115 Tests) | 🔴 P0 |

---

## 3. Detailed Test Cases

---

### `TC-01` — Cold Power-On Boot, Standby LCD & Peripheral Idle Check

* **Priority:** 🔴 P0
* **Environment:**
  * Clean simulation start (fresh MCU reset / first power-on with clean EEPROM).
  * `U2 (LM35) = 30.0°C`, `RV2 = 63%` (~12.6 V).
  * Both `IGNITION` (`PE6`) and `FAULT RESET` (`PE7`) unpressed (HIGH via `10kΩ` pull-ups).
* **Execution Steps:**
  1. Load `Gestell_Automotive_Mini_ECU.hex` into `U1 (ATMEGA128)`.
  2. Start Proteus simulation and observe the system for **3 seconds** without pressing any button.
  3. Inspect `LCD2`, LEDs (`D1`, `D2`, `D3`), `BUZ1`, Motor `U5`, and pin `PC7`.
* **Expected Results:**
  * `LCD2` updates within 200 ms and displays the Standby layout:
    * Line 1: `MODE: OFF   IGN: OFF`
    * Line 2: `STANDBY V1.0-OFFLINE`
    * Line 3: `ACTUATORS: SILENCED `
    * Line 4: `PRESS START TO CRANK`
  * **LEDs:** `D1` (Green `PD4`) is **ON** steady; `D2` (Blue `PD5`) is **OFF**; `D3` (Yellow `PD6`) is **OFF**.
  * **Actuators:** Motor is completely stopped (`0.00`), `PB4 (OC0)` is `LOW`, `BUZ1 (PD7)` is silent (`LOW`).
  * **Bus Safety:** `PC7` (`RS485/Mode-PIN`) is driven **HIGH** (red probe), keeping `MAX485 RO` disabled.
  * **Stability:** MCU does not reset every ~2 seconds (confirms `Scheduler_Run()` pets Watchdog properly).

---

### `TC-02` — Fault Suppression While ECU Is in `STATE_OFF`

* **Priority:** 🔴 P0
* **Objective:** Verify that out-of-range sensors while the ignition is OFF do **not** trigger `FAULT`, spin the fan to 100%, or lock out `STATE_OFF`.
* **Environment:**
  * Start from `TC-01` steady `STATE_OFF`.
* **Execution Steps:**
  1. Raise `U2 (LM35)` to **`95.0°C`** and hold for **2 seconds**.
  2. Lower `RV2` to **`40%`** (~8.0 V) and hold for **2 seconds**.
  3. Return `U2 (LM35)` to **`30.0°C`** and `RV2` to **`63%`** (~12.6 V).
  4. Press **`IGNITION BUTTON` (`PE6`)** once.
* **Expected Results:**
  * During steps 1–2:
    * `LCD2` remains on `MODE: OFF   IGN: OFF` (never jumps to `SAFE MODE`).
    * Motor remains stopped (`0.00`), `D3` (Yellow) stays **OFF**, `BUZ1` stays **OFF**.
  * During step 4:
    * ECU accepts ignition normally and transitions to `STATE_START` (not blocked by a latched fault).

---

### `TC-03` — Ignition Start, Non-Blocking 2s Boot Splash & Transition to `RUN`

* **Priority:** 🔴 P0
* **Environment:**
  * ECU in `STATE_OFF`, `U2 (LM35) = 35.0°C`, `RV2 = 63%` (~12.6 V).
* **Execution Steps:**
  1. Press and release **`IGNITION BUTTON` (`PE6`)**.
  2. Observe `LCD2` continuously over the next **2.5 seconds**.
  3. Once `MODE: RUN` appears, observe `D1`, `D2`, `D3`, `LCD2` icons, and readings for **5 seconds**.
* **Expected Results:**
  * Immediately on button press, ECU enters `STATE_START` and cycles smoothly through the 3-phase animated POST screen (non-blocking):
    * `0.0 – 0.6 s`: `  GESTELL MINI-ECU  ` / `FIRMWARE V1.0.0-OFF ` / `ATMEGA128 @ 16.000M ` / `BOOTING SYSTEM..... `
    * `0.6 – 1.4 s`: `POST: SENSORS CHECK ` / `LM35 TEMP ADC0: [OK]` / `BATT VOLT ADC1: [OK]` / `HARNESS SIG: PASSED `
    * `1.4 – 2.0 s`: `POST: ACTUATOR CHECK` / `PWM FAN PB4: READY  ` / `SAFETY GUARD: ARMED ` / `SYSTEM READY TO RUN `
  * At `~2.0 s`, ECU transitions to `STATE_RUN`:
    * `LCD2` Line 1: `MODE: RUN   IGN: ON`
    * `LCD2` Line 2: `35.x°C` (with valid **Degree** icon) and Battery icon + `12.6V` (±0.2V).
    * `LCD2` Line 3: **Fan** icon + `FAN:  0% FLT: NONE`
    * `LCD2` Line 4: **Bluetooth** icon + `BT:DISC  ` + **Wi-Fi** icon + `WF:DISC   `
    * **LEDs:** `D1` (Green `PD4`) blinks at **1 Hz** (1 s ON / 1 s OFF); `D2` (Blue `PD5`) is **ON** steady; `D3` (Yellow `PD6`) is **OFF**.
    * **Motor:** Stopped (`0.00`) since `35.0°C <= 40.0°C`.

---

### `TC-04` — POST Failure on Boot When Sensor Is Faulty (`F002` / `F003`)

* **Priority:** 🔴 P0
* **Objective:** Verify `State_START_OnRun()` performs fresh ADC reads and aborts to `FAULT -> SAFE MODE` if battery or sensor harness fails during startup.
* **Environment:**
  * ECU in `STATE_OFF`.
  * Set `RV2` to **`40%`** (~8.0 V, `rawADC ≈ 410 < 500`), `U2 (LM35) = 35.0°C`.
* **Execution Steps:**
  1. Press **`IGNITION BUTTON` (`PE6`)**.
  2. Wait **200 ms** and observe `LCD2`, `D3`, `BUZ1`, and Motor `U5`.
  3. Restore `RV2` to **`63%`** (~12.6 V), wait **300 ms**, and press **`FAULT RESET BUTTON` (`PE7`)**.
* **Expected Results:**
  * Within ~60–100 ms (3 bad samples across `FSM_Run` 20 ms ticks), POST detects `rawBATT < 500`, aborts startup before 2.0 s, logs `F002`, and transitions `START -> FAULT -> SAFE MODE`.
  * `LCD2` displays `!CRITICAL FAULT DET!` and `DTC:F002 (BATT-VOLT)`.
  * Motor runs at **100%**, `D3` blinks at **2 Hz**, `BUZ1` beeps at **2 Hz**.
  * After step 3, ECU cleanly recovers to `MODE: OFF   IGN: OFF`.

---

### `TC-05` — Cooling Fan Linear PWM Control (`0%` → `50%` → `90%`) & `>= 100°C` Formatting

* **Priority:** 🔴 P0
* **Environment:**
  * ECU in `STATE_RUN`, `RV2 = 63%` (~12.6 V).
  * Logic Analyzer / Oscilloscope attached to `PB4 (Motor_PWM_A)`.
* **Execution Steps:**
  1. Set `U2 (LM35)` to **`40.0°C`** (or `35.0°C`) and wait 1 s.
  2. Set `U2 (LM35)` to **`65.0°C`** and wait 1 s.
  3. Set `U2 (LM35)` to **`85.0°C`** and wait 1 s.
  4. Verify `PB4` waveform frequency and duty cycle on the Logic Analyzer.
* **Expected Results:**
  * At `<= 40.0°C`: `LCD2` shows `FAN:  0%`, `PB4` is static `LOW`, Motor slows to **`0.00`** and stops.
  * At `65.0°C`: `LCD2` shows `65.x°C` and `FAN: 50%` (±1%), `PB4` outputs ~**977 Hz** square wave at **~50% duty cycle**, Motor runs at medium speed.
  * At `85.0°C`: `LCD2` shows `85.x°C` and `FAN: 90%` (±1%), `PB4` outputs **~90% duty cycle**, Motor runs near full speed.

---

### `TC-06` — Ignition Debounce Lockout & Clean Shutdown (`RUN` → `OFF`)

* **Priority:** 🟠 P1
* **Environment:**
  * ECU in `STATE_RUN`, `U2 (LM35) = 65.0°C` (Fan spinning at ~50%), `RV2 = 63%`.
* **Execution Steps:**
  1. Press **`IGNITION BUTTON` (`PE6`)** once to shut down.
  2. Immediately (< 150 ms) press `PE6` rapidly twice (simulate bounce/double-press), then wait 1 s.
  3. Inspect `LCD2`, LEDs, and Motor.
* **Expected Results:**
  * First press transitions `RUN -> OFF`.
  * Rapid repeat inside 200 ms lockout (`IGNITION_DEBOUNCE_LOCKOUT_MS`) is ignored (or wait >200 ms to confirm clean toggle).
  * In `STATE_OFF`: `LCD2` returns to Standby (`MODE: OFF   IGN: OFF`), `D2` (Blue) turns **OFF**, `D1` (Green) stops blinking, and Motor stops (`0%`).

---

### `TC-07` — Engine Over-Temperature (`F001`), `SAFE MODE` Lock, Non-Latching Reset & Repeat Re-Arm

* **Priority:** 🔴 P0
* **Environment:**
  * ECU in `STATE_RUN`, `U2 (LM35) = 70.0°C`, `RV2 = 63%` (~12.6 V on LCD).
* **Execution Steps:**
  1. Increase `U2 (LM35)` to **`92.0°C`** (strictly `> 90.0°C`, staying below saturation `1014`).
  2. Observe `LCD2`, `D1`, `D2`, `D3`, `BUZ1`, and Motor `U5` within **100 ms**.
  3. Try pressing **`IGNITION BUTTON` (`PE6`)** while in `SAFE MODE`.
  4. Lower `U2 (LM35)` to **`80.0°C`** (above `75.0°C` hysteresis) and press **`FAULT RESET BUTTON` (`PE7`)**. Observe for 1 s.
  5. Lower `U2 (LM35)` to **`70.0°C`** (strictly `< 75.0°C`) and wait **1 second WITHOUT pressing `PE7`** to confirm premature `PE7` was NOT latched.
  6. Press **`FAULT RESET BUTTON` (`PE7`)** once while `Temp < 75.0°C`.
  7. **Repeat Occurrence Check (same power cycle):** Press `PE6` -> wait for `RUN` -> raise `U2 (LM35)` to **`92.0°C`** a **second time** -> recover to `70.0°C` + `PE7` -> repeat a **third time**.
* **Expected Results:**
  * Step 2: Within `<= 50 ms` after 2 samples (`40 ms`), ECU transitions `RUN -> FAULT -> SAFE MODE`:
    * `LCD2`: Line 1 `!CRITICAL FAULT DET!`, Line 2 **`DTC:F001 (OVER-TEMP)`** (never `DTC: NONE`), Line 3 `COOLING FAN: 100% PW`, Line 4 `PRESS INT7 TO RESET `.
    * Motor forced to **100%** (`PB4` solid `HIGH`), `D3` & `BUZ1` oscillate at **2 Hz**, `D1` & `D2` are **OFF**.
  * Step 3: Pressing `PE6` is ignored; ECU remains locked in `SAFE MODE`.
  * Step 4: While `Temp >= 75.0°C`, ECU rejects `PE7` and does **not** latch `resetSignalReceived`.
  * Step 5: Even after cooling to `70.0°C`, ECU **remains in `SAFE MODE`** until a fresh `PE7` press occurs.
  * Step 6: Fresh `PE7` press clears `F001` (`Fault_Temp_Clear()` + `DTC_Clear()`), silences `BUZ1`, turns `D3` **OFF**, resets fan to **0%**, and transitions to `MODE: OFF`.
  * Step 7: On the 2nd and 3rd occurrences in the same lifetime, ECU enters `SAFE MODE` cleanly and displays **`DTC:F001 (OVER-TEMP)`** every time (never `DTC: NONE` and never stuck latched).

---

### `TC-08` — Battery Under/Over-Voltage (`F002`), 200ms Stability & Repeat Re-Arm Check

* **Priority:** 🔴 P0
* **Environment:**
  * ECU in `STATE_RUN`, `U2 (LM35) = 45.0°C`, `RV2` adjusted so LCD reads **`12.4 V – 13.5 V`** (`~55% – 65%` in Proteus).
* **Execution Steps:**
  1. Lower `RV2` until LCD voltage drops below `10.5 V` (**`<= 30%`** in Proteus, staying above `ADC > 10`). Wait 200 ms.
  2. Observe `LCD2`, Motor, `D3`, and `BUZ1`.
  3. Set `RV2` so LCD reads **`~11.0 V`** (`~48%` in Proteus — valid in `RUN`, but **below** `12.0 V` recovery minimum) and press **`FAULT RESET` (`PE7`)**.
  4. Set `RV2` back to nominal **`12.6 V – 13.5 V`** (`~58% – 65%`), wait **250 ms** without pressing `PE7` (confirm no premature latch), then press **`FAULT RESET` (`PE7`)**.
  5. Re-start ECU (`PE6`), wait for `MODE: RUN`, then raise `RV2` to **`85%`** (`> 16.0 V`, `ADC < 1014`).
  6. Recover back to nominal `12.6 V – 13.5 V`, wait 250 ms, press `PE7`.
* **Expected Results:**
  * Step 1–2: After 3 consecutive samples (~60 ms), ECU enters `SAFE MODE` displaying **`DTC:F002 (BATT-VOLT)`**, Motor `100%`, `D3` & `BUZ1` at `2 Hz`.
  * Step 3: Recovery rejected (`11.0 V < 12.0 V`), and early `PE7` press is discarded.
  * Step 4: ECU remains in `SAFE MODE` until fresh `PE7` press after `>= 200 ms` in `[12.0V, 14.5V]`, then clears `Fault_Batt` and transitions to `MODE: OFF`.
  * Step 5: Second `F002` (Over-Voltage `> 16.0 V`) triggers cleanly and displays **`DTC:F002 (BATT-VOLT)`** (never `DTC: NONE`).

---

### `TC-09` — Sensor Disconnection / Saturation (`F003`) Detection & Recovery

* **Priority:** 🔴 P0
* **Environment:**
  * ECU in `STATE_RUN`, `U2 (LM35) = 45.0°C`, `RV2` in nominal `12.4 V – 13.5 V` range (`~58% – 65%`).
* **Execution Steps:**
  1. **Battery Open-Circuit Simulation (`ADC >= 1014`):** Set `RV2` directly to **`100%`** (`~20.0 V`, `rawADC = 1023`). Wait 200 ms.
  2. Observe `LCD2`.
  3. Set `RV2` back to nominal (`12.6 V`), wait 250 ms, and press **`FAULT RESET` (`PE7`)**.
  4. **Battery Short-to-GND Simulation (`ADC <= 10`):** Restart (`PE6` -> wait for `RUN`), then set `RV2` directly to **`0%`** (`rawADC = 0`). Wait 200 ms.
  5. Restore `RV2` to nominal, wait 250 ms, and press **`FAULT RESET` (`PE7`)**.
  6. **LM35 Short-to-GND Simulation (`ADC <= 10`):** Restart (`PE6` -> wait for `RUN`), then set `U2 (LM35)` to **`0.0°C`** (`rawADC = 0`). Wait 200 ms, then restore `45.0°C` + `PE7`.
* **Expected Results:**
  * Steps 1–2, 4, and 6: Because `Fault_BatteryTask` and `Fault_TempTask` yield saturated values (`<= 10` or `>= 1014`) to `Fault_Sensor_Task`, ECU latches **`DTC:F003 (SENS-DISC)`** (NEVER `DTC: NONE` and NEVER `F002`) after 3 consecutive samples (~60 ms) and enters `SAFE MODE`.
  * Steps 3, 5, and 6: `Fault_Sensor_IsRecoveryAllowed()` confirms both ADC channels are inside `[50, 950]`, clears `F003`, and exits cleanly to `MODE: OFF`.

---

### `TC-10` — Motor Encoder Feedback Isolation (`PE4/PE5`) & `RS485` Hi-Z Check (`PC7`)

* **Priority:** 🟠 P1
* **Objective:** Verify the two hardware-conflict mitigations in `System_Init_MCAL()`.
* **Environment:**
  * ECU in `STATE_RUN`, `U2 (LM35) = 85.0°C` (motor spinning fast, generating pulses on `INT0/FeedBack/chA` -> `PE4/INT4` and `chB` -> `PE5/INT5`).
* **Execution Steps:**
  1. Observe `PE4` and `PE5` pins toggling in Proteus while motor runs for **5 seconds**.
  2. Observe `PC7` (`RS485/Mode-PIN`) and `PE0` (`UART_RX` / `U3 RO` pin 1).
* **Expected Results:**
  * Even with continuous motor feedback pulses on `PE4`/`PE5`, ECU **never** falsely triggers `IGNITION_OFF` or `FAULT_RESET` (because `INT4` and `INT5` are masked in `System_Init_MCAL()`).
  * `PC7` stays **HIGH** (`5V`), disabling `U3 (MAX485)` receiver output (`RO`) so `PE0` (`RXD0`) is not driven into contention.

---

### `TC-11` — Hardware Reset Mid-Run & EEPROM DTC Persistence Across Power Cycle

* **Priority:** 🔴 P0
* **Environment:**
  * ECU in `STATE_RUN` or `SAFE MODE`.
* **Execution Steps:**
  1. **Case A (Un-cleared `F001` before reset):** Trigger `F001` (`U2 > 90°C`), confirm `LCD2` shows `DTC:F001 (OVER-TEMP)` -> cool `U2` to `35.0°C` **without pressing `PE7`** -> press MCU hardware **`RESET/CLEAR` button** (Pin 20) or restart Proteus simulation -> press **`PE6` (`IGNITION`)**.
  2. **Case B (Cleared `F001` via `PE7` before reset):** In `SAFE MODE` at `35.0°C`, press **`PE7`** to return to `MODE: OFF` -> press **`RESET/CLEAR`** (or power-cycle Proteus) -> press **`PE6`**.
  3. **Case C (Persistence of `F002` and `F003`):** Repeat Case A separately with `F002` (return `RV2` to nominal before reset) and `F003` (return sensor to nominal before reset).
  4. **Case D (Re-occurrence after Clear):** Trigger `F001` -> clear via `PE7` -> enter `RUN` -> trigger `F001` a second time -> cool to `35.0°C` -> press **`RESET/CLEAR`** without pressing `PE7` -> press **`PE6`**.
* **Expected Results:**
  * **Case A:** `DTC_Init()` restores `currentActiveDTC = DtcF001OverTemp` from EEPROM; pressing `PE6` enters `START` and immediately trips to `SAFE MODE` displaying **`DTC:F001 (OVER-TEMP)`** (never enters `RUN`).
  * **Case B:** `DTC_IsStored()` ignores `DTC_FLAG_CLEARED` records; `currentActiveDTC == DtcNone`; ECU completes 2s POST and enters **`STATE_RUN`** normally.
  * **Case C:** Reboot + `PE6` trips into `SAFE MODE` showing the exact persisted fault (**`DTC:F002`** or **`DTC:F003`**).
  * **Case D:** `DTC_Log()` clears `DTC_FLAG_CLEARED` and sets `DTC_FLAG_ACTIVE` in EEPROM on re-occurrence, so reboot holds **`DTC:F001 (OVER-TEMP)`**.

---

### `TC-12` — Cross-Fault Debounce Reset & Multi-Fault Recovery Isolation

* **Priority:** 🟠 P1
* **Objective:** Verify that exiting `SAFE MODE` resets debounce counters across **all** fault detectors (not only the fault that tripped) so partial counts cannot leak into the next `RUN` cycle.
* **Execution Steps:**
  1. In `STATE_RUN`, create a brief transient fault on `LM35` (`> 90°C` for < 20 ms) or `RV2` (`< 10.5 V` for 1–2 samples), then trigger **`F003`** (`RV2 = 100%`).
  2. Restore `U2 = 45.0°C` and `RV2` to nominal, wait 250 ms, press `PE7` -> returns to `OFF`.
  3. Restart (`PE6 -> RUN`) and apply a single-sample dip (`< 30 ms`) then back to nominal.
* **Expected Results:**
  * `Fault_Temp_Clear()`, `Fault_Batt_Clear()`, and `Fault_Sensor_Clear()` reset all debounce counters unconditionally on `SAFE MODE` exit; transient 1-sample dips in the next `RUN` do not false-trip.

---

### `TC-13` — Fresh `0xFF` EEPROM Format Without Watchdog Reset

* **Priority:** 🟠 P1
* **Objective:** Verify cold boot on an unformatted (`0xFF`) EEPROM completes `DTC_Init()` without triggering a Watchdog reset (`DtcF005Watchdog`).
* **Execution Steps:**
  1. In Proteus `U1 (ATMEGA128)` properties, reset/erase internal EEPROM to `0xFF` (factory blank).
  2. Start simulation, wait 5 seconds in `STATE_OFF`, then press `PE6` to start engine.
* **Expected Results:**
  * Because WDT is armed after `System_Init_APP()`, `DTC_Init()` formats EEPROM cleanly without WDT expiry.
  * Pressing `PE6` transitions cleanly `OFF -> START -> RUN` (no phantom `F005` Watchdog fault).

---

### `TC-14` — `STATE_DIAGNOSTIC` Over-Temp (`F001`) & Saturation (`F003`) Safety Abort

* **Priority:** 🟡 P2
* **Objective:** Verify `State_DIAG_OnRun()` sets the correct `activeDTC` (`F001` vs `F003`) before calling `FSM_Transition(STATE_FAULT)`.
* **Execution Steps:**
  1. Enter `STATE_DIAGNOSTIC` (via diagnostic trigger / test hook), then raise `U2 (LM35)` to `92.0°C` (test 1) or saturate `ADC0 >= 1014` (test 2).
* **Expected Results:**
  * ECU aborts diagnostic session into `SAFE MODE` and displays **`DTC:F001 (OVER-TEMP)`** for test 1 and **`DTC:F003 (SENS-DISC)`** for test 2 (never `DTC: NONE`).

---

### `TC-15` — Host Unity Unit-Test Verification (`MCAL`, `HAL`, `APP`)

* **Priority:** 🔴 P0
* **Objective:** Verify host-side unit tests for MCAL (`EXTI`, `GIE`), HAL (`FAN`), and APP (`DTC_Manager`, `Fault_Temp`, `Fault_Batt`, `Fault_Sensor`, `State_Safe_Mode`).
* **Execution Steps:**
  1. Run `make clean-test && make test HOST_CC=gcc GCOV=gcov` inside `Embedded/`.
* **Expected Results:**
  * All 8 test suites compile cleanly with `-Wall -Wextra` and pass with **0 failures** (`115/115` tests).

---

## 4. Sign-Off Checklist (V1.0 Gate)

| Check | Requirement | Pass / Fail | Notes |
|:---|:---|:---:|:---|
| Build (`avr-gcc`) | `0` errors, `0` warnings (`-Wall -Wextra`) | ✅ Pass | Verified locally (`18758 B` text, `1284 B` data, `1186 B` bss) |
| Host Unit Tests (`TC-15`) | `MCAL`, `HAL`, `APP` Unity suites pass | ✅ Pass | `115` tests, `0` failures (`test_EXTI`, `test_GIE`, `test_FAN`, `test_DTC_Manager`, `test_Fault_Temp`, `test_Fault_Batt`, `test_Fault_Sensor`, `test_State_Safe_Mode`) |
| `TC-01` – `TC-06` | Standby, OFF isolation, POST, Fan PWM, Debounced OFF | ✅ Pass | Verified in `hw_testcases_report.md` |
| `TC-07` – `TC-09` | `F001`, `F002`, `F003` + Non-latching `PE7` + Repeat Re-Arm | ⬜ Re-Test Pending | Fixes applied; re-verify updated `.hex` in Proteus |
| `TC-10` – `TC-14` | `PE4/PE5` & `PC7` isolation + EEPROM Persistence + Fresh `0xFF` | ⬜ Pending | Re-verify updated `.hex` in Proteus |
| GitHub Actions | `embedded-ci` green (`build`, `unit-tests`, `coverage`, `misra-c`, `size`) | ⬜ Pending | |
