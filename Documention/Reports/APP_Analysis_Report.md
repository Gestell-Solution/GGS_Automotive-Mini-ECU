# APP Layer Analysis Report — Automotive Mini-ECU

> **Target MCU:** ATmega128 @ 16 MHz  
> **Firmware Architecture:** 4-Layer (`MCAL` → `HAL` → `OS` → `APP`)  
> **Audit Scope:** `Embedded/Firmware/Src/App/` (`DTC`, `Fault`, `FSM`, `System`, `UI`), `Embedded/Firmware/Src/main.c`, `EP-04` / `EP-05` / `UML_Module_APP.md` compliance, and `avr-gcc -mmcu=atmega128 -Wall -Wextra -std=gnu99` diagnostics.

---

## 1. Executive Summary

| Category | Status | Key Findings |
|---|---|---|
| **Build & Compilation** | 🔴 Failing | Full firmware `make build` fails in 3 APP files: `main.c:1` (`APP/` case mismatch), `State_DIAG.c:61` (missing `LM35_Interface.h`), and `System.Init.c:242-247` (`Scheduler_AddTask` called with enum IDs instead of function pointers). |
| **System Execution & Integration** | 🔴 Non-Functional | `main.c` calls `Scheduler_Run()` only once (no `while(1)` superloop). `FSM_Run()`, `Fault_*_Monitor()`, and `LCD_Cockpit_RenderTask_200ms()` are **never scheduled or called**. `State_START_OnEntry()` calls `Scheduler_Init()` a second time, wiping all registered tasks. |
| **Safety & FSM Logic** | 🔴 Critical Bugs | `Fault_Batt_Monitor()` requests illegal `StateRun → StateSafeMode` transition. `State_START` never triggers fresh ADC reads (and `hBATT_Init()` is `#if 0`), causing POST to fail on boot. `State_SAFE_MODE` permanently deadlocks on `DtcF003SensorError` / `DtcF005Watchdog` and prints literal `"DTC: F00%d ACTIVE"`. |
| **DTC & Persistence** | ⚠️ Partial | Inline EEPROM access was migrated to MCAL `mEEPROM_*`, but `DTC_Header_t.checksum` is never verified on boot, `DTC_DumpAll()` is unimplemented, and `DTC_IsStored()` returns `true` even for cleared DTCs. |
| **UI / HMI (`LCD_Cockpit`)** | ⚠️ Bugs & Flash Cost | `g_customIcons[5][8]` leaves icons 2–4 (Fan, BT, WiFi) all zeros; `FormatFloat1dp` uses `snprintf()` despite docs forbidding it (4 `-Wformat` warnings) and drops decimal digit when `temp >= 100°C`. |
| **Missing V1/V2/V3 Modules** | 🔴 Missing | `Telemetry_Manager` (`App/Telemetry/` or `Tele_*`) does not exist yet; Fault `F004` (Comms Timeout) is unimplemented. |

---

## 2. Build Errors & Warnings in APP

1. **[`main.c#L1`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/main.c#L1)** *(Fatal Error)*:
   - `#include"APP/System/System_Init.h"` fails on case-sensitive filesystems (`App/` vs `APP/`).
2. **[`System.Init.c#L242-L247`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/App/System/System.Init.c#L242-L247)** *(Compile Errors)*:
   - `Scheduler_AddTask(TASK_ID_CMD_PARSER, ...)` passes `SchedulerTaskId_t` integer constants instead of `SchedulerTaskFunc_t` function pointers (`-Wint-conversion`).
3. **[`State_DIAG.c#L61`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/App/FSM/STATE_Diag/State_DIAG.c#L61)** *(Compile Errors)*:
   - Calls `hLM35_IsOverTemp()` and `hLM35_GetLastTemp_C()` without including `LM35_Interface.h` (`-Wimplicit-function-declaration`).
   - `State_DIAG.h:16-19` and `State_DIAG.c:11-12` also use broken 2-level relative includes (`../../Common/...`, `../../Hal/...`) instead of `../../../`.
4. **[`LCD_Cockpit.c#L311,L317`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/App/UI/LCD_Cockpit.c#L311-L317)** *(4 Warnings)*:
   - `snprintf(..., "%2u.%1u", (uint32_t)whole, (uint32_t)fraction)` emits `-Wformat` warnings (`%u` expects `unsigned int`, passed `uint32_t`).
5. **[`State_OFF.c#L24-L25`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/App/FSM/STATE_Off/State_OFF.c#L24-L25)** *(1 Warning)*:
   - Including `Usart0_Interface.h` before `Scheduler_Interface.h` triggers `'TIMER2_COMP_vect' redefined` via `TIMER2_private.h`.

---

## 3. System-Level Execution & Integration Defects

1. **No Superloop in [`main.c#L12-L18`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/main.c#L12-L18)** — 🔴 Critical:
   - `Scheduler_Run()` executes a single pass over `g_taskTable`. `main.c` calls `Scheduler_Run();` **once** and then falls into an empty `while (1)` loop, so cyclic tasks stop running after iteration 1 and the 2048 ms Watchdog resets the MCU.
2. **Orphaned Core Modules (Never Scheduled or Called)** — 🔴 Critical:
   - `FSM_Run()` (`FSM_Program.c:165`) is never registered or called — none of the 6 FSM `OnRun` state handlers execute.
   - `Fault_Temp_Init`/`Monitor`, `Fault_Batt_Init`/`Monitor`, and `Fault_Sensor_Init`/`Monitor` are never called anywhere.
   - `LCD_Cockpit_RenderTask_200ms()` (`LCD_Cockpit.c:190`) is never registered in the scheduler.
   - Fault `F004` (BT/Wi-Fi Comms Timeout) and `Telemetry_Manager` do not exist (`#if 0 Telemetry_Init();`).
3. **Task Name Mismatch Breaks FSM Task Control** — 🔴 Critical:
   - `System.Init.c:242-247` registers `"cmd praser"`, `"falut monitor"`, `"adc sampling"`, `"lcd refresh"`, `"telementry"`, `"heartbeat"`.
   - `State_OFF.c:65` and `State_RUN.c:68-70, 144-146` call `Scheduler_DisableTask`/`EnableTask` with `"ADC"`, `"LCD"`, `"TELE"` — string lookup always fails (`ENotOk`).
4. **Double `Scheduler_Init()` Wipes Registered Tasks** — 🔴 Critical:
   - `System_Init_OS()` registers the 6 tasks, and then `State_START_OnEntry()` (`State_START.c:58`) calls `Scheduler_Init()` again, resetting `g_activeTaskCount = 0` and erasing the entire task table.
5. **Disabled HAL/MCAL Prerequisites (`#if 0`)** — ⚠️ Integration Gap:
   - `System.Init.c` disables `mUSART1_Init()`, `hLCD_LoadCustomGlyphs()`, `hBATT_Init()`, `hBT_Init()`, `hWiFi_Init()`, `RingBuf_Init()`, and `Telemetry_Init()` with `#if 0`.

---

## 4. Module-by-Module Findings

### 4.1 FSM Core (`App/FSM/CORE/`)
- **Layer Violation ([`FSM_Program.c#L19,L139-L161`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/App/FSM/CORE/FSM_Program.c#L19))**:
  - Includes `Atmega128Register.h`, accesses `SREG_Reg`, and invokes `cli()` directly instead of MCAL `GIE_SaveAndDisable()`/`GIE_Restore()`.
- **Long Blocking LCD Calls Inside Global-Interrupt-Disabled Critical Section (`FSM_Program.c:142-161`)**:
  - `FSM_Transition()` wraps `onExit()` and `onEntry()` inside `cli() .. SREG_Reg = temp`.
  - `State_START_OnEntry()` calls `hLCD_Init()` (>55 ms of delays), and `State_START_OnExit()` / `State_RUN_OnExit()` call `hLCD_Clear()` + `hLCD_UpdateDirtyLines()` (~8.8 ms) — blocking the 10 ms SysTick ISR and USART0 RX ISR for >50 ms.
- **Public Mutable Global State (`FSM_Interface.h:20`)**:
  - Exposes `extern ECUData_t g_ecuData;` publicly alongside `FSM_GetECUData()`, and `Fault_*` / `State_Safe_Mode` mutate `g_ecuData.activeDTC` directly without critical-section protection.

### 4.2 FSM States (`STATE_Off`, `STATE_Start`, `STATE_Run`, `STATE_Diag`, `STATE_Safe_Mode`)
- **`State_OFF.c`**:
  - Registers EXTI callback on `EXTI_Line_INT6` (`line 68`), whereas `State_OFF.h:33` and `EP-04` document `INT4 (PE4)`.
  - `State_OFF_TriggerIgnition()` (`lines 133-139`) checks `DTC_GetActiveCode() != DTC_NONE`, while `State_OFF.h:100` notes SAFE_MODE reset-lock is not enforced; `g_ecuData.ignitionActive` is never updated on ignition/exit.
- **`State_START.c`**:
  - **POST Always Fails on Boot**: `State_START_OnRun()` (`lines 95, 111`) reads cached `hLM35_GetLastRawADC()` / `hBATT_GetLastRawADC()` without triggering any conversion; because `hBATT_Init()` is `#if 0` in `System.Init.c`, `hBATT_GetLastRawADC()` returns `0` (`< START_BATT_RAW_MIN`), forcing `StateFault` on every start.
  - **60 ms Blocking Loop Inside `OnRun`**: `lines 105, 121` execute two `3 × 10 ms` `mTimer2_DelayMs()` loops inside a single non-preemptive task pass, exceeding the 10 ms scheduler tick.
  - **Redundant Hardware Re-Init**: `State_START_OnEntry()` re-initializes `LM35`, `BATT`, `LCD`, `FAN`, `LED`, and `Scheduler_Init()`.
- **`State_RUN.c`**:
  - **Never Updates `g_ecuData`**: Reads `g_temp = hLM35_ReadTemp_C()` and `volt = hBATT_GetLastVoltage_V()`, but never calls `FSM_UpdateSensors()` or `FSM_UpdateActuators()`, leaving `LCD_Cockpit` displaying `0.0°C`, `0.0V`, `0%`.
  - **No Over-Temp Fault Check**: Never monitors `g_temp > 90°C` or invokes `Fault_Temp_Monitor()`.
  - **Stale Battery Reading & Cleared DTC Bug (`lines 100-108`)**: Reads cached `hBATT_GetLastVoltage_V()` (never samples ADC1), checks `if (!DTC_IsStored(DtcF002BatteryFault))` (which returns `true` even for previously **cleared** EEPROM records!), and calls `FSM_Transition(StateFault)` without setting `g_ecuData.activeDTC` or cutting actuators.
  - **Duplicate Heartbeat**: Toggles `LED_POWER_GREEN` every 1000 ms (`line 94`) while `System.Init.c` also registers a `1000 ms` `"heartbeat"` task.
- **`State_DIAG.c`**:
  - **Zero-Duration Session Bug (`lines 50, 73-76`)**: `State_DIAG_OnEntry()` sets `reportTransmitted = True` while `Tele_BuildDiagReport()` / `Tele_BroadcastBothChannels()` are commented out, causing `State_DIAG_OnRun()` to exit back to `STATE_RUN` immediately on the first tick.
- **`State_Safe_Mode.c`**:
  - **Skips Stabilization Delay (`line 60`)**: `State_FAULT_OnRun()` immediately transitions to `STATE_SAFE_MODE` instead of waiting the documented 5 seconds.
  - **Broken Buzzer Calls (`lines 46, 88`)**: Passes `BUZZER_STATE_ON` (`1`) and `BUZZER_MODE_BEEP` (`1`) as `beepFreq_hz` to `hBUZZER_SetBeep()` instead of 2000 Hz (and hits Buzzer's `PA0` bug).
  - **Unformatted LCD String (`line 95`)**: `hLCD_WriteString(ThirdLine, 0, "DTC: F00%d ACTIVE");` prints literal `%d` on the LCD.
  - **Permanent Safe-Mode Deadlock (`lines 114-155`)**: Recovery checks exist ONLY for `DtcF001OverTemp` and `DtcF002BatteryFault` (with hardcoded `14.0f` instead of `SAFE_MODE_BATT_MAX_RECOVERY_V = 14.5f`). For `DtcF003SensorError`, `DtcF005Watchdog`, or `DtcNone`, `recoveryConditionsMet` can **never** become `true`.
  - **Fault Detectors Never Cleared (`lines 150-155`)**: Calls `DTC_Clear()` without calling `Fault_Temp_Clear()`, `Fault_Batt_Clear()`, or `Fault_Sensor_Clear()`.

### 4.3 Fault Detectors (`App/Fault/`)
- **Illegal State Transition ([`Fault_Batt.c#L115`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/App/Fault/Fault_Batt.c#L115))**: Calls `FSM_Transition(StateSafeMode)` directly; `FSM_IsTransitionLegal()` forbids `StateRun → StateSafeMode` (only `StateRun → StateFault → StateSafeMode` is legal), so the transition silently fails with `ENotOk`!
- **Flag Overloading (`Fault_Batt.c:111, 157`)**: Reuses `overVoltTripCounter` as `FAULT_BATT_RECOVERY_ACTIVE_FLAG` (`0xFFU`).
- **Threshold Duplication**: `Fault_Temp.h` and `Fault_Batt.h` redefine `90.0f`, `10.5f`, `16.0f` instead of referencing `Common/Config.h`.
- **Missing `Fault_Comms` (F004)**: No F004 comms timeout detector exists.

### 4.4 DTC Manager (`App/DTC/`)
- **Header Checksum Unverified (`DTC_Manager.c:109`)**: `DTC_Init()` computes `header.checksum = header.magic ^ header.version` on format, but never checks `header.checksum` on boot and does not protect `dtcCount` or `DTC_Record_t` records with a checksum/CRC.
- **`DTC_IsStored()` Includes Cleared Faults (`DTC_Manager.c:223`)**: Returns `true` for any entry matching `code`, even if `DTC_FLAG_CLEARED` is set and `DTC_FLAG_ACTIVE` is clear.
- **Eviction Overwrites Active Faults (`DTC_Manager.c:104-110`)**: When 16 slots are full with no cleared entries, slot `0` is overwritten unconditionally.
- **Unimplemented API (`DTC_Manager_Interface.h:189`)**: `DTC_DumpAll()` has a prototype but no implementation.
- **Host Alignment Risk (`DTC_Config.h:32`)**: `DTC_RECORD_SIZE = 14U` matches unpadded 8-bit AVR `sizeof(DTC_Record_t)`, but differs on 32/64-bit host test builds unless `#pragma pack` or explicit serialization is used.

### 4.5 LCD Cockpit UI (`App/UI/`)
- **3 Missing Custom Glyphs ([`LCD_Cockpit.c#L37-L40`](file:///HeshamFiles/Work/Projects/Gestell-Training/Geeks/Automotive-Mini-ECU/Embedded/Firmware/Src/App/UI/LCD_Cockpit.c#L37-L40))**: `g_customIcons[5][8]` initializes only Degree (0) and Battery (1); Fan (2), Bluetooth (3), and Wi-Fi (4) are all-zero blank glyphs.
- **`snprintf` Used Despite Flash-Budget Spec (`LCD_Cockpit.c:311, 317`)**: Docstring claims `stdio.h` and `snprintf` are strictly avoided, yet `FormatFloat1dp` calls `snprintf` with mismatched `%u` format specifiers (`4 -Wformat` warnings).
- **Digit Overwrite at `>= 100.0°C` (`LCD_Cockpit.c:355-356`)**: `tempStr` for `>= 100°C` is 5 chars (cols `0..4`), and line 356 overwrites col `4` with `LCD_ICON_DEGREE`, erasing the decimal digit (e.g., `"105.4"` becomes `"105.°C"`).

### 4.6 System Init (`App/System/`)
- **`Scheduler_AddTask` Wrong Arguments (`System.Init.c:242-247`)**: Passes `TASK_ID_*` integers instead of function pointers; task names contain typos (`"cmd praser"`, `"falut monitor"`, `"telementry"`).
- **EXTI Pin Config Mismatch (`System.Init.c:100-101` vs `147-149`)**: Configures `PE6` and `PE7` as inputs while comments/specs reference `INT4 (PE4)` and `INT5 (PE5)`.

---

## 5. Priority Action Plan for APP

1. **P0 — Unblock Full Firmware Build**: Fix `main.c:1` (`App/System/System_Init.h`), add `LM35_Interface.h` to `State_DIAG.c` (and fix `../../../` paths in `State_DIAG.h`/`.c`), add task wrapper functions in `System.Init.c` for `Scheduler_AddTask()`, and add `while (1) { Scheduler_Run(); }` in `main.c`.
2. **P0 — Fix Runtime Control & Safety Flow**:
   - Remove the duplicate `Scheduler_Init()` call from `State_START_OnEntry()` and standardize scheduler task names (`"ADC"`, `"LCD"`, `"TELE"`, etc.).
   - Wire `FSM_Run()`, `Fault_*_Monitor()`, `hLM35`/`hBATT` sampling + `FSM_UpdateSensors()`, and `LCD_Cockpit_RenderTask_200ms()` into the cyclic tasks.
   - Fix `Fault_Batt_Monitor()` to transition via `StateFault` (not `StateSafeMode`), and fix `State_SAFE_MODE_OnRun()` to support `DtcF003SensorError` & `DtcF005Watchdog` recovery and clear `Fault_*` latches.
3. **P1 — Harden FSM, DTC & UI**:
   - Remove `Atmega128Register.h` / `SREG_Reg` from `FSM_Program.c` (use `GIE_SaveAndDisable`/`GIE_Restore`) and avoid blocking LCD delays inside `cli()`.
   - Verify `header.checksum` in `DTC_Init()`, implement `DTC_DumpAll()`, and distinguish active vs cleared in `DTC_IsStored()`.
   - Populate `g_customIcons[2..4]`, replace `snprintf` in `LCD_Cockpit_FormatFloat1dp` with integer ASCII formatting, and fix `>= 100°C` column layout.
4. **P2 — Complete V2/V3 APP Modules**: Implement `Telemetry_Manager` and Fault `F004` (Comms Timeout), and enable `USART1` / `BT` / `WiFi` initialization in `System.Init.c`.
