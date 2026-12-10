# HAL Layer Analysis Report — Automotive Mini-ECU

> **Target MCU:** ATmega128 @ 16 MHz  
> **Firmware Architecture:** 4-Layer (`MCAL` → `HAL` → `OS` → `APP`)  
> **Audit Scope:** `Embedded/Firmware/Src/Hal/` (`Actuators`, `Lcd`, `Sensors`, `Bluetooth`, `Wifi`), MCAL/APP boundaries, `EP-02` / `UML_Module_HAL.md` compliance, AVR build (`avr-gcc -Wall -Wextra -Werror`), and host unit-test compilation (`gcc -DTEST`).

---

## 1. Executive Summary

| Area | Status | Summary of Findings |
|---|---|---|
| **AVR Compilation** | ✅ Compiles | All 6 implemented HAL `.c` files compile with `avr-gcc -mmcu=atmega128 -Os -Wall -Wextra -Werror -std=gnu99` (0 warnings, 0 errors). |
| **Host Unit-Test Compilation** | ⚠️ Partial Fail | 5/6 modules compile under host `gcc -DTEST`; `Lcd_Program.c` **fails** because `Lcd_Interface.h` includes `<util/delay.h>`. |
| **Critical Runtime / HW Bugs** | 🔴 3 Severe Bugs | 1) `Lcd_Config.h` maps `E` & `D4..D7` to wrong `PORTC` pins (`PC1..PC5` instead of `PC2, PC4..PC7`).<br>2) `Buzzer_Program.c` resets `group`/`pin` to `0` (`PA0`) inside `hBUZZER_SetState()` & `hBUZZER_SetBeep()`.<br>3) `BATT_Program.c` uses a 4:1 scaling (`* 625 >> 5`, 0–20V) instead of the documented 3:1 divider (`* 1875 / 128`, 0–15V), **over-reading voltage by +33.3%**. |
| **Missing Specs (`EP-02` / V2-V3)** | 🔴 Missing | `LM35` & `BATT` lack ADC saturation/disconnect detection (`US-011`). `hLCD_LoadCustomGlyphs()` is missing. `Hal/Bluetooth/` (HC-05) and `Hal/Wifi/` (ESP-01) contain `.gitkeep` only. |
| **Layering & Header Hygiene** | 🔴 Broken | `Lcd_Interface.h` leaks `Atmega128Register.h` and `<util/delay.h>`; `LED_Private.h` & `LM35_Config.h` include MCAL `*_Private.h`; `Buzzer_Interface.h` uses a wrong relative include path (`../../Common/Config.h`). |
| **Scheduler Integration Gaps** | ⚠️ Unwired | `hBUZZER_UpdatePeriodic()` and `hLED_UpdatePeriodic()` are never invoked by any OS task, so non-blocking blinking/beeping never toggles at runtime. |

---

## 2. Critical Hardware, Logic & Math Bugs

### 2.1 LCD Hardware Pin Mapping Mismatch (`Hal/Lcd/Lcd_Config.h`) — 🔴 Critical
- **Actual Code (`Lcd_Config.h:31-68`)**:
  - `RS = PC0` (`Pin0`), `RW` commented out, **`E = PC1` (`Pin1`)**, **`D4..D7 = PC2..PC5` (`Pin2..Pin5`)**.
- **Project Hardware / `System.Init.c` / `EP-02` / `UML_Module_HAL.md`**:
  - `System.Init.c:81-88`, `Lcd_Interface.h:32`, `EP-02_HAL_Layer.md:48`, and `UML_Module_HAL.md:18-26` specify:
    `RS = PC0`, `RW = PC1` (held LOW), `E = PC2`, `D4 = PC4`, `D5 = PC5`, `D6 = PC6`, `D7 = PC7`.
- **Impact**: `hLCD_Init()` drives `PC1` (wired to RW) as Enable, leaves `PC6`/`PC7` uninitialized, and shifts the 4-bit data bus onto `PC2..PC5` (garbled/dead LCD on real hardware & Proteus).

### 2.2 Buzzer Control Block Zeroing Bug (`Hal/Actuators/Buzzer/Buzzer_Program.c`) — 🔴 Critical
- `hBUZZER_Init()` (`lines 28-35`) initializes `g_buzzerControl.group = Buzzer_GroupD` (`GroupD`) and `.pin = Buzzer_Pin7` (`Pin7`).
- However, `hBUZZER_SetState()` (`lines 51-55`) and `hBUZZER_SetBeep()` (`lines 96-101`) reassign `g_buzzerControl` using partial C99 compound literals:
  ```c
  g_buzzerControl = (BuzzerControlBlock_t){
      .state = state,
      .mode = BUZZER_MODE_CONTINUOUS,
      .tickCounter_ms = Low,
  };
  ```
- **Impact**: All omitted fields are zero-initialized by C99 rules, resetting `.group = 0` (`GroupA`) and `.pin = 0` (`Pin0`)! Subsequent calls to `hBUZZER_Toggle()` (`line 81`) and `hBUZZER_UpdatePeriodic()` (`line 131`) toggle **`PA0` instead of `PD7`**, while `PD7` remains stuck HIGH.

### 2.3 Battery Voltage +33.3% Scaling Bug (`Hal/Sensors/Batt/BATT_Program.c`) — 🔴 Critical
- `BATT_Private.h:35-40` documents a 3:1 voltage divider (`0–15 V`) and defines:
  - `BATT_SCALING_NUMERATOR = 1875UL`, `BATT_SCALING_DENOMINATOR = 128UL` (`15000 / 1024`).
- `BATT_Program.c:40, 81` **ignores those constants** and computes:
  ```c
  sample_mV = (uint16_t)(((uint32_t)raw * 625UL) >> 5);
  ```
  which equals `raw * 20000 / 1024` (a **4:1 divider / 0–20 V** range; matches `UT-HAL` test fixture `640 -> 12.5V`, but contradicts `EP-02` / `UML_Module_HAL` / `BATT_Private.h` 3:1 divider!).
- **Impact**: At a true 12.0 V battery (`V_adc = 4.0 V`, `raw ≈ 819`), `BATT_Program.c` computes `15,996 mV` (`16.0 V`), and at 12.5 V (`raw ≈ 853`) it computes `16.66 V` — **falsely triggering `DtcF002BatteryFault` (`> 16.0 V`)**.

---

## 3. Module-by-Module Findings

### 3.1 LCD (`Hal/Lcd/`)
- **Hardware Pin Mismatch**: `Lcd_Config.h` (`E=PC1`, `D4..D7=PC2..PC5`) conflicts with `System.Init.c` (`RW=PC1`, `E=PC2`, `D4..D7=PC4..PC7`).
- **Stale Trailing Characters in `hLCD_WriteString()` (`Lcd_Program.c:228-245`)**: Writing a shorter string over a longer string on the same row leaves old characters in `g_lcdShadow[row]` unless the caller pads all 20 columns.
- **Blocking Full-Row Flush (`Lcd_Program.c:269-287`)**: `hLCD_UpdateDirtyLines()` rewrites all 20 characters per dirty line (~2.2 ms/line, up to ~8.8 ms if all 4 lines are dirty) inside a 10 ms cooperative scheduler tick.
- **Layer & Host-Test Violations (`Lcd_Interface.h:15-27`)**:
  - Directly includes `../../Mcal/Atmega128Register.h` (violates `EP-02`).
  - Includes `<util/delay.h>` in the public header, causing `Lcd_Program.c` to fail host `gcc -DTEST` builds (`util/delay.h: No such file or directory`).
- **Docstring / Type Mismatch**: `Lcd_Interface.h:92-97` documents `@return bool`, whereas `hLCD_IsDirty()` returns `uint8_t`.
- **Missing API**: `System.Init.c:189-191` guards out `hLCD_LoadCustomGlyphs()` with `#if 0` because it is not implemented (`hLCD_CreateCustomChar` exists instead).
- **Missing `default:` Branch**: `hLCD_SetCursor()` (`Lcd_Program.c:200-214`) has no `default:` case in `switch (row)`.

### 3.2 Buzzer Actuator (`Hal/Actuators/Buzzer/`)
- **Compound Literal Pin Wipe**: `hBUZZER_SetState()` & `hBUZZER_SetBeep()` reset `group`/`pin` to `GroupA`/`Pin0` (`PA0`).
- **Broken Relative Include Path (`Buzzer_Interface.h:17`)**: `#include "../../Common/Config.h"` resolves only two levels up (`Hal/Common/Config.h`, non-existent) instead of `../../../Common/Config.h`; builds only by coincidence because `Makefile` adds 2-level directories to `-I`.
- **Frequency Limit & Truncation (`Buzzer_Program.c:89-95`)**: `beepFreq_hz` is `uint8_t` (max 255 Hz, cannot represent the 2 kHz tone from `EP-02` US-013), and `halfperiod = 1000 / (2 * beepFreq_hz)` truncates to integer ms.
- **Legacy Aliases & Style**: `hBUZZER_On()`/`hBUZZER_Off()` call alias `Buzzer_SetState()`; `Low` (`0`) is used for integer periods/counters/frequencies; `Buzzer_Config.h` hardcodes pin numbers in macro names (`Buzzer_GroupD`, `Buzzer_Pin7`).
- **Caller Mismatch & Unwired Update**: `State_Safe_Mode.c:46, 88` passes `BUZZER_STATE_ON` (`1`) and `BUZZER_MODE_BEEP` (`1`) as `beepFreq_hz`, and `hBUZZER_UpdatePeriodic()` is never scheduled in OS/APP.

### 3.3 LED Actuator (`Hal/Actuators/Led/`)
- **Missing `state` Validation (`LED_Program.c:69-88`)**: `hLED_SetState()` validates `ledId < LED_COUNT` but never checks that `state` is `LED_STATE_OFF` or `LED_STATE_ON`.
- **MCAL Encapsulation Leak (`LED_Private.h:18`)**: Includes `../../../Mcal/Dio/DIO_Private.h` instead of `DIO_Interface.h`.
- **Circular Header Include**: `LED_Interface.h:26` includes `LED_Config.h` while `LED_Config.h:16` includes `LED_Interface.h`.
- **Aliases in Private Header**: Compatibility macros (`LED_Init`, `LED_SetState`, etc.) are placed in `LED_Private.h:68-76` instead of `LED_Interface.h`.
- **Unwired Periodic Handler**: `hLED_UpdatePeriodic()` is never invoked by the scheduler.

### 3.4 Fan PWM Actuator (`Hal/Actuators/Fan/`)
- **Overall Quality**: Cleanest HAL module; compiles cleanly on AVR and host with zero warnings.
- **Minor Issues**:
  - `hFAN_Init()` (`FAN_Program.c:56`) calls `mTimer0_Init_FastPWM()` redundantly after `System_Init_MCAL()`.
  - `FAN_Config.h` manually duplicates integer thermal constants (`400`, `900`) alongside `EngineTempMin`/`EngineTempMax` floats from `Common/Config.h`.
  - `FAN_Interface.h` leaks `FAN_Private.h`, `FAN_Config.h`, `Common/Definition.h`, and 9 compatibility macros (`Fan_*`).

### 3.5 LM35 Temperature Sensor (`Hal/Sensors/LM35/`)
- **Missing Disconnect / Saturation Detection (`EP-02` US-011)**: Never checks `raw == 0 || raw == 1023`. Open-circuit (`1023`) is reported as `~499.5 °C`, and short-to-GND (`0`) is reported as `0.0 °C`.
- **Unbounded Blocking ADC Call (`LM35_Program.c:27, 43`)**: Calls `mADC_ReadChannel()` (infinite polling loop) instead of `mADC_ReadChannelTimeout()`.
- **Boundary Bug in `hLM35_IsOverTemp()` (`LM35_Program.c:85-95`)**: Checks `Last_temp > 900` on integer-truncated `lastTemp_x10`, so `90.0 °C..90.09 °C` (`900`) returns `False`.
- **Header & Guard Defects**:
  - `LM35_Config.h:15` includes `ADC_Private.h` instead of `ADC_Interface.h`.
  - `LM35_Private.h:33` uses `bool` without `#include <stdbool.h>`.
  - `LM35_Program.c:14` uses `#if ModuleLm35Enabled` instead of `#if ModuleLm35Enabled == Enable`.
  - `hLM35_Init()` calls `mADC_Init()` redundantly after `System_Init_MCAL()`.

### 3.6 Battery Voltage Sensor (`Hal/Sensors/Batt/`)
- **Scaling Factor Bug**: Uses `* 625UL >> 5` (0–20 V) instead of `BATT_SCALING_NUMERATOR` / `BATT_SCALING_DENOMINATOR` (`1875 / 128`, 0–15 V).
- **Missing Disconnect / Saturation Detection**: No `raw == 0 || raw == 1023` check (`US-011`).
- **Unbounded Blocking ADC Call**: Uses `mADC_ReadChannel()` instead of `mADC_ReadChannelTimeout()`.
- **Redundant Init & Disabled in System**: `hBATT_Init()` re-runs `mADC_Init()`, and `System.Init.c:200-203` currently disables `hBATT_Init()` with `#if 0`.
- **Header Dependency Order**: `BATT_Private.h:17` includes `BATT_Config.h` (which references `ADC_Channel1`) before `BATT_Interface.h:31` includes `ADC_Interface.h`.

### 3.7 Missing HAL Modules (`Hal/Bluetooth/` & `Hal/Wifi/`)
- Both directories contain only `.gitkeep`, while `Common/Config.h:38-39` enables `ModuleHc05Enabled = 1` and `ModuleEsp01Enabled = 1`, and `System.Init.c:208-211` stubs out `hBT_Init()` / `hWiFi_Init()` with `#if 0`.

---

## 4. HAL Architectural & Consistency Matrix

| Module | `avr-gcc` | Host `gcc -DTEST` | Leaks Private/MCAL | Uses `bool` vs `uint8_t` | Unwired Periodic / Missing Feature |
|---|:---:|:---:|:---:|:---:|:---|
| **Buzzer** | ✅ | ✅ | Leaks `Private` + broken `../../Common` | No `bool` | `group`/`pin` wiped; `UpdatePeriodic` unwired |
| **Fan** | ✅ | ✅ | Leaks `Private` | No `bool` | Clean functionally |
| **LED** | ✅ | ✅ | Includes `DIO_Private.h`; circular `Config`/`Interface` | No `bool` | Missing `state` check; `UpdatePeriodic` unwired |
| **LCD** | ✅ | ❌ `<util/delay.h>` | Leaks `Atmega128Register.h` + `<util/delay.h>` | Doc says `bool`, code `uint8_t` | Wrong `PC1..PC5` pin map; `WriteString` stale tail |
| **LM35** | ✅ | ✅ | Includes `ADC_Private.h`; `Private.h` lacks `<stdbool.h>` | Uses `bool` | No disconnect detect; blocking ADC; `>` 900 bug |
| **Batt** | ✅ | ✅ | `BATT_Config.h` before `ADC_Interface.h` | Uses `bool` | +33.3% scaling bug; no disconnect detect; blocking ADC |
| **Bluetooth** | ❌ Missing | ❌ Missing | — | — | `.gitkeep` only |
| **WiFi** | ❌ Missing | ❌ Missing | — | — | `.gitkeep` only |

---

## 5. Recommended Remediation Priority

1. **P0 — Fix `Lcd_Config.h` pin map** (`E=PC2`, `D4..D7=PC4..PC7`) to match `System.Init.c` and hardware schematics.
2. **P0 — Fix `Buzzer_Program.c` compound literal assignments** so `.group` and `.pin` are preserved in `hBUZZER_SetState()` and `hBUZZER_SetBeep()`, and fix `Buzzer_Interface.h` include path (`../../../Common/Config.h`).
3. **P0 — Align `BATT_Program.c` voltage divider math** (`1875/128` vs `625/32`) with hardware divider & `UT-HAL-006` tests.
4. **P1 — Decouple HAL headers**: remove `Atmega128Register.h` and `<util/delay.h>` from `Lcd_Interface.h`, replace `DIO_Private.h`/`ADC_Private.h` includes with `*_Interface.h`, and resolve `LED_Config.h` circular include.
5. **P1 — Harden Sensors & Actuators**: switch `LM35`/`BATT` to `mADC_ReadChannelTimeout()`, add saturation/disconnect detection (`US-011`), fix `hLM35_IsOverTemp()` boundary, validate `state` in `hLED_SetState()`, and wire `hLED_UpdatePeriodic()` / `hBUZZER_UpdatePeriodic()` into the OS scheduler.
6. **P2 — Complete V2/V3 HAL modules**: implement `Hal/Bluetooth/` (HC-05) and `Hal/Wifi/` (ESP-01) once `Mcal/Usart1` is implemented.
