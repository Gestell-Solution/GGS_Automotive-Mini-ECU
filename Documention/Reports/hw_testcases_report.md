# Hardware Test Execution Report — Gestell Automotive Mini-ECU (V1.0)

**Reference Test Plan:** `QA-V1-PRO-001` (`V1_Proteus_Verification_Test_Cases.md`)  
**Note on Numbering:** Test 10 in the raw report covers Hardware Reset Mid-Run & EEPROM DTC Persistence, which corresponds to **TC-11** in the test plan. Plan item **TC-10** (Motor Encoder Feedback Isolation & RS485 Hi-Z Check) is not included in the submitted report.

## Detailed Test Results

### TC-01 — Cold Power-On Boot, Standby LCD & Peripheral Idle Check
- **Status:** Passed
- **Notes:** All expected results achieved.

### TC-02 — Fault Suppression While ECU Is in `STATE_OFF`
- **Status:** Passed
- **Notes:** All expected results achieved.

### TC-03 — Ignition Start, Non-Blocking 2s Boot Splash & Transition to `RUN`
- **Status:** Passed
- **Notes:** All expected results achieved.

### TC-04 — POST Failure on Boot When Sensor Is Faulty (`F002` / `F003`)
- **Status:** Passed
- **Notes:** All expected results achieved.

### TC-05 — Cooling Fan Linear PWM Control (`0% → 50% → 90%`) & `>= 100°C` Formatting
- **Status:** Passed
- **Notes:** All expected results achieved.

### TC-06 — Ignition Debounce Lockout & Clean Shutdown (`RUN → OFF`)
- **Status:** Passed
- **Notes:** All expected results achieved.

### TC-07 — Engine Over-Temperature (`F001`), `SAFE MODE` Lock, Buzzer & 75°C Hysteresis Recovery
- **Status:** Passed (with note)
- **Notes:** Over-temperature faults display `DTC : None` instead of `F001` when the system enters the same fault twice during its lifetime.

### TC-08 — Battery Under/Over-Voltage (`F002`), 200ms Stability & Re-Arm Check
- **Status:** Passed (with notes)
- **Notes:**
  - Expected results were achieved with the adjustments below.
  - Lowering `RV2` to `48%` reads `11 V` instead of `9.6 V`; lowered `RV2` to `30%` to ensure entering the Under-Voltage fault.
  - Setting `RV2` to `55%` reads `12.4 V` instead of `11 V`; lowered `RV2` to `48%` to obtain `11 V`.
  - Battery fault displays `DTC : None` instead of `F002` when the system enters the same fault twice during its lifetime.

### TC-09 — Sensor Disconnection / Saturation (`F003`) Detection & Recovery
- **Status:** Passed (with notes)
- **Notes:**
  - Open-circuit test successfully puts the system into `SAFE MODE`, but displays `DTC : None` — cannot distinguish between an Over-Voltage case and Open-Circuit detection.
  - Same `DTC : None` behavior occurs for Short-to-GND.
  - System successfully recovers when the sensor returns to nominal and `PE7` is pressed.

### Test 10 (Plan `TC-11`) — Hardware Reset Mid-Run & EEPROM DTC Persistence Across Power Cycle
- **Status:** Failed
- **Case A — Failed:** System ran into Running mode instead of holding the fault.
  - **Environment:** Temperature sensor at `75%`, ECU in `STATE_RUN`.
  - **Actions Taken:** Raised temperature to `91` (above threshold) → pressed `RESET/CLEAR` button → lowered temperature to `35` (nominal).
- **Case B — Passed (with note):** Succeeded, though it appears the DTC may not have stored the fault properly and needs a closer check.

## Summary Table

| TC | Status | Small Notes |
|:---|:---|:---|
| TC-01 | Passed | All expected results achieved. |
| TC-02 | Passed | All expected results achieved. |
| TC-03 | Passed | All expected results achieved. |
| TC-04 | Passed | All expected results achieved. |
| TC-05 | Passed | All expected results achieved. |
| TC-06 | Passed | All expected results achieved. |
| TC-07 | Passed | Shows `DTC : None` instead of `F001` on the second occurrence of the same fault. |
| TC-08 | Passed | `RV2` readings shifted (`48%` → `11 V`, `55%` → `12.4 V`); adjusted to `30%` / `48%`. Shows `DTC : None` instead of `F002` on repeat occurrence. |
| TC-09 | Passed | Enters `SAFE MODE` and recovers via `PE7`, but shows `DTC : None` for both Open-Circuit and Short-to-GND. |
| Test 10 (Plan TC-11) | Failed | Case A failed (returned to `RUN` after `91°C` → `RESET/CLEAR` → `35°C`). Case B passed, but DTC storage needs further verification. |
