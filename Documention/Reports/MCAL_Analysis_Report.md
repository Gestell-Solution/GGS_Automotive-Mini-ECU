# MCAL Layer Analysis Report — Automotive Mini-ECU

> **Target MCU:** ATmega128 @ 16 MHz  
> **Firmware Architecture:** 4-Layer (`MCAL` → `HAL` → `OS` → `APP`)  
> **Audit Scope:** `Embedded/Firmware/Src/Mcal/`, register definitions, compiler diagnostics (`avr-gcc -mmcu=atmega128 -Wall -Wextra -std=gnu99`), cross-layer boundaries, and host unit-test readiness.

---

## 1. Executive Summary

| Area | Status | Summary of Findings |
|---|---|---|
| **Compiler & Build** | ⚠️ Issues | `DIO_Program.c` emits 2 `-Wreturn-type` warnings (Undefined Behavior). Including `Usart0` + `Timer2` in the same TU (`State_OFF.c`) emits a `TIMER2_COMP_vect` macro redefinition warning. Full `make build` fails on `main.c:1` (`APP/` vs `App/` case mismatch) and `System.Init.c` / `State_DIAG.c`. |
| **Register Map** | 🔴 Critical Bugs | `Atmega128Register.h` has wrong `TCNT3` addresses (`0x8E/0x8D` instead of `0x88/0x89`), defines non-existent ATmega128 registers (`ADCSRB_Reg`, `TWAMR_Reg`), omits `SPMCSR_Reg`, and contains contradictory EEPROM comments. |
| **Missing MCAL Drivers** | 🔴 Critical Gaps | `Usart1` is empty (`.gitkeep` only). `EEPROM` and `WDT` drivers do not exist in `Mcal/` and are instead hardcoded inside `APP` (`DTC_Manager.c` & `System.Init.c`) with timing/safety bugs. |
| **Layering & Encapsulation** | 🔴 Broken | `Atmega128Register.h`, `*_Private.h`, and `<avr/interrupt.h>` leak via public `*_Interface.h` headers. `HAL`, `OS`, and `APP` directly access `SREG_Reg`, `MCUCSR_Reg`, `WDTCR_Reg`, and `EE*` registers. |
| **ISR & Timing Correctness** | 🔴 Bugs | `Timer2` ISR still performs 32-bit modulo (`g_sysTick_ms % 1000U`) despite declaring `g_subSecondTicks` to avoid it. `DTC_Manager.c` EEPROM polling timeout (`10000U`) is shorter than ATmega128's ~8.5 ms write cycle. |
| **Host Unit Testing** | ⚠️ Blocked | Several MCAL modules directly include `<avr/interrupt.h>`, `<util/delay.h>`, or `__attribute__((signal))` without `#ifdef TEST` seams, and `Firmware/Test/TestFiles/` is not populated. |

---

## 2. Register Map Verification (`Mcal/Atmega128Register.h`)

All 108 register macros in `Embedded/Firmware/Src/Mcal/Atmega128Register.h` were verified against `avr-gcc -mmcu=atmega128` (`<avr/iom128.h>`):

1. **Wrong `TCNT3` Data-Space Addresses (Critical Bug)** — lines 259–266:
   - Defined as `TCNT3_Reg = 0x8EU`, `TCNT3H_Reg = 0x8DU`, `TCNT3L_Reg = 0x8EU`.
   - On ATmega128, `TCNT3L` is `0x88` (`TCNT3 = 0x88`) and `TCNT3H` is `0x89`. Addresses `0x8D`/`0x8E` are reserved.
2. **Non-Existent ATmega128 Registers** — lines 130 & 411:
   - `ADCSRB_Reg` (`0x7BU`) and `TWAMR_Reg` (`0x75U`) do **not** exist in ATmega128 (both are Reserved in the ATmega128 datasheet; they belong to ATmega328P/1280/2560).
3. **Missing `SPMCSR_Reg` (`0x68U`)**:
   - Required to poll `SPMEN` (bit 0) before EEPROM write operations per the ATmega128 datasheet.
4. **Contradictory & Draft Comments**:
   - Lines 416–417 state `Actual data-space: EEARH=0x42, EEARL=0x41, EEDR=0x40, EECR=0x3F` (ATmega328P addresses), while lines 421–430 define `0x3F`, `0x3E`, `0x3D`, `0x3C` (which are the **true** ATmega128 data-space addresses: I/O `0x1F..0x1C` + `0x20`).
   - Line 307 states `EIMSK=0x39, EIFR=0x38 (Classic I/O — data-space addresses)` (those are I/O addresses; lines 320/323 use `0x59`/`0x58`).
   - Line 157 marks `TCCR1A`/`TCCR1B` as Extended I/O (they are Classic I/O).
   - Line 390 contains unfinished draft text (`... wait`).
5. **No `#ifdef TEST` Redirection**:
   - `Embedded/Firmware/Test/Unit-Test/support/RegisterSeam.h` documents that it is a temporary `-include` workaround because `Atmega128Register.h` has no host-test branch yet.

---

## 3. Driver-by-Driver Findings

### 3.1 DIO (`Mcal/Dio/`)
- **Compiler Warnings (`-Wreturn-type`) & Undefined Behavior** — `DIO_Program.c` lines 162–197 (`mDIO_ReadPin`) and 381–413 (`mDIO_ReadGroup`):
  - Control reaches the end of non-void functions without returning a value when `GroupName > GroupG`, `PinNo > Pin7`, or `GroupName == GroupG && PinNo > Pin4`.
- **Missing Pin Bounds Validation**: `mDIO_InitPin`, `mDIO_WritePin`, `mDIO_TogglePin`, `mDIO_SetPinHigh`, and `mDIO_SetPinLow` do not validate `PinNo <= Pin7` for `GroupA..GroupF`.
- **Inconsistent Parameter Types**: `mDIO_InitGroup` takes `uint8_t GroupName` while `mDIO_WriteGroup`/`mDIO_ReadGroup` take `DIO_GroupName_t`.
- **Public Header Leaks Registers**: `DIO_Interface.h` includes `DIO_Private.h`, which includes `Atmega128Register.h`, exposing all MCU registers to every `HAL`/`APP` module.
- **Unreachable `break;` Statements**: Present after `return` in `mDIO_ReadPin` and `mDIO_ReadGroup`.
- **32-bit Promotion in Bit Macros**: `Common/MacroFunction.h` uses `1UL << BitNo`, forcing 32-bit operations on 8-bit AVR registers and `unsigned long` return types from `GetBit()`.

### 3.2 GIE (`Mcal/Gie/`)
- **Bypassed Across Firmware**: `GIE_SaveAndDisable()` and `GIE_Restore()` exist, yet `Timer2`, `Usart0`, `EXTI`, `OS/Schedular`, `FSM`, and `DTC_Manager` bypass them and access `SREG_Reg` / `cli()` directly.
- **RMW on SREG**: `GIE_Enable()`/`GIE_Disable()` use `SetBit`/`ClearBit` on `SREG_Reg` rather than single-cycle `sei`/`cli` (with `#ifdef TEST` fallback).

### 3.3 EXTI (`Mcal/Exti/`)
- **Unmasks Unconfigured Pins**: `mEXTI_Init()` enables all 4 lines (`INT4..INT7`), whereas `System.Init.c` only configures `PE6` and `PE7` as inputs (leaving `PE4`/`PE5` unconfigured).
- **Incomplete Line Coverage**: Supports `INT4..INT7` (`EICRB`) only; `INT0..INT3` (`EICRA`) are unsupported.
- **Direct `SREG_Reg` Access**: `mEXTI_SetCallback()` manipulates `SREG_Reg` and `GIE_Disable()` directly instead of using `GIE_SaveAndDisable()`/`GIE_Restore()`.
- **APP Semantics in MCAL**: `mEXTI_GetIgnitionFlag()` / `mEXTI_GetResetFlag()` embed application domain concepts in MCAL (matching current `EP-01` / `UML_Module_MCAL.md`, though tightly coupled).
- **Host Compilation**: `EXTI_ISR` uses `__attribute__((signal, used))` without an `#ifdef TEST` guard.

### 3.4 ADC (`Mcal/Adc/`)
- **Unbounded Polling & Stale Return in `mADC_ReadChannel()`** (`ADC_Program.c:165-174`):
  - Loops `while (mADC_IsConversionComplete() == 0)` with no timeout, and if `ChannelNo > 7` or ADC is disabled (`ADEN == 0`), `mADC_StartConversion()` returns early and `mADC_ReadChannel()` returns stale `ADCL`/`ADCH` values.
- **Signed Shift**: `mADC_GetResult()` (`ADC_Program.c:156`) performs `(High_byte << 8)` without casting `High_byte` to `uint16_t`.
- **Return Type Inconsistency**: `mADC_Init()` returns `ADC_Status_t`, while `mADC_ReadChannelTimeout()` returns `uint8_t`.
- **Host Test Portability**: Includes `<util/delay.h>` directly without `#ifdef TEST` abstraction and uses `#if ModuleAdcEnabled` instead of `#if ModuleAdcEnabled == Enable`.

### 3.5 Timer0 (`Mcal/Timer0/`)
- **`Timer0_Config.h` Ignored**: `TIMER0_DEFAULT_PRESCALER` and `TIMER0_PWM_MODE` are unused; `Timer0_Program.c` hardcodes bit positions `0..6` and `977U` in `mTimer0_GetFrequency_Hz()`.
- **Missing Module Guard**: Does not check `#if ModuleTimer0Enabled == Enable`.
- **Fragile Include Paths**: `Timer0_Private.h` and `Timer0_Program.c` use flat `#include "Atmega128Register.h"` / `"MacroFunction.h"` relying on recursive `-I` flags in `Makefile`.
- **Doc vs Code Discrepancy**: `UML_Module_MCAL.md` documents `TCCR0 = 0x6B` (÷32 on ATmega128), while `Timer0_Program.c` sets `CS02=1, CS01=0, CS00=0` (`0x6C`, which is ÷64 on ATmega128).
- **Formatting**: Broken indentation across `Timer0_Program.c`.

### 3.6 Timer2 (`Mcal/Timer2/`)
- **32-bit Modulo in ISR (Performance Bug)**: `TIMER2_program.c:38` declares `g_subSecondTicks` specifically to avoid 32-bit division in the ISR, yet `ISR(TIMER2_COMP_vect)` (line 189) still computes `(g_sysTick_ms % 1000U) == 0U` (`__udivmodsi4`).
- **Unsafe `|=` on Init**: `TIMER2_program.c:78` uses `TCCR2_Reg |= ...` instead of `=`, risking leftover mode/prescaler bits.
- **Non-Atomic 16-bit Callback Write**: `mTimer2_SetCallback()` writes `g_timer2Callback` without disabling interrupts, risking pointer tearing on 8-bit AVR.
- **`TIMER2_COMP_vect` Redefinition Warning**: `TIMER2_private.h:74` defines `TIMER2_COMP_vect` as `__vector_9`, while `TIMER2_interface.h` (or `Usart0_Interface.h` when included first, e.g. in `State_OFF.c`) pulls in `<avr/interrupt.h>` → `<avr/iom128.h>`, which defines `TIMER2_COMP_vect` as `_VECTOR(9)`.
- **OS Coupling & Header Leaks**: `TIMER2_program.c` defines weak `Scheduler_Tick_ISR`, and `TIMER2_interface.h` leaks `TIMER2_private.h`, `<avr/interrupt.h>`, and `Atmega128Register.h`.
- **Deadlock Risk**: `mTimer2_DelayMs()` spins forever if interrupts are disabled or Timer2 is not running.
- **File Naming Casing**: `TIMER2_config.h`, `TIMER2_interface.h`, `TIMER2_private.h`, `TIMER2_program.c` differ from the PascalCase suffix convention.

### 3.7 USART0 (`Mcal/Usart0/`)
- **Macro Collisions**: `Usart0_Private.h` defines unprefixed bit names (`RXC0`, `TXC0`, `UDRE0`, `UDRIE0`, etc.) that collide with `<avr/iom128.h>` pulled in by `<avr/interrupt.h>` in `Usart0_Interface.h`.
- **Public Header Leaks ISRs & AVR Headers**: `Usart0_Interface.h` includes `<avr/interrupt.h>` and declares `ISR(USART0_RX_vect)` / `ISR(USART0_UDRE_vect)`.
- **Unchecked Power-of-2 Assumption**: Ring buffer wrapping uses `& (USART0_RING_BUFFER_SIZE - 1)` with no compile-time check.
- **Silent Data/Error Loss**: `mUSART0_SendString()` and `mUSART0_SendBuffer()` return `void` and silently drop remaining bytes when the TX buffer is full; `ISR(USART0_RX_vect)` silently drops framing/overrun/parity errors and RX overruns without counters.
- **Docstring Mismatch**: `mUSART0_Init` claims to configure `PE0`/`PE1` pins, but does not touch `DDRE`.

### 3.8 USART1 (`Mcal/Usart1/`)
- **Not Implemented**: Only `.gitkeep` exists, even though `Common/Config.h` enables `ModuleUsart1Enabled = 1` and `System.Init.c` has `mUSART1_Init()` guarded with `#if 0`.

---

## 4. Layering Violations & Missing EEPROM / WDT Drivers

1. **Internal EEPROM Implemented in `APP`**:
   - `App/DTC/DTC_Manager.c` (lines 8–92) and `DTC_Manager_Interface.h` (lines 197–220) implement `EEPROM_ReadByte`, `EEPROM_WriteByte`, `EEPROM_ReadBlock`, and `EEPROM_WriteBlock` directly on `EECR_Reg`, `EEARH_Reg`, `EEARL_Reg`, `EEDR_Reg`, and `SREG_Reg`.
   - **Too-Short Timeout Bug**: `timeout = 10000U` polling loop finishes in ~6.25 ms at 16 MHz, shorter than ATmega128's ~8.5 ms EEPROM write duration, risking dropped/corrupted consecutive writes in `EEPROM_WriteBlock`.
   - **4-Cycle Window Risk**: `EECR_Reg |= (1U << 2U); EECR_Reg |= (1U << 1U);` uses two RMW operations which can exceed 4 CPU cycles between `EEMWE` and `EEWE` depending on optimization level.
   - **Missing Validation**: No address range (`<= 0x0FFF`) or `Null` pointer checks.
2. **Watchdog Timer & Reset Flags Implemented in `APP`**:
   - `App/System/System.Init.c` directly reads/clears `MCUCSR_Reg` (lines 47–68), arms/disables `WDTCR_Reg` (lines 58–59, 243–247), and invokes `__asm__("wdr")` (line 352).
   - `System_EvaluateResetSource()` disables WDT without an explicit `cli` guard around the 4-cycle `WDCE|WDE` clear sequence.
   - `Scheduler_Run()` does not pet the watchdog during normal cyclic execution.
3. **Upper-Layer Register Leaks**:
   - `Hal/Lcd/Lcd_Interface.h`, `App/FSM/CORE/FSM_Program.c`, `App/DTC/DTC_Manager_Interface.h` include `Atmega128Register.h`, and `OS/Schedular/Scheduler_Program.c` / `FSM_Program.c` read/write `SREG_Reg` directly.

---

## 5. Build & Test Status Observed During Audit

- `make build` fails at `Embedded/Firmware/Src/main.c:1` (`#include"APP/System/System_Init.h"` vs `App/` directory on Linux).
- `System.Init.c:234-238` fails compilation (`Scheduler_AddTask` called with enum `TASK_ID_*` instead of `SchedulerTaskFunc_t` function pointers).
- `State_DIAG.c:61` fails compilation (implicit declarations of `hLM35_IsOverTemp` and `hLM35_GetLastTemp_C`).
- `LCD_Cockpit.c:311,317` emits 4 `-Wformat` warnings (`%u` vs `uint32_t`).
- `Scheduler_Program.c:71` emits 1 `-Wunused-variable` warning (`count`).
- `Firmware/Test/TestFiles/` does not exist yet, so `make test` executes 0 unit tests.
