/**
 * @file    test_State_Safe_Mode.c
 * @brief   Host unit tests for State_Safe_Mode (single DTC_Log, non-latching early PE7).
 */

#include <string.h>
#include "unity.h"
#include "App/FSM/STATE_Safe_Mode/State_Safe_Mode.h"
#include "OS/EventFlags/EventFlags_Interface.h"
#include "Mcal/Exti/EXTI_Interface.h"

ECUData_t g_ecuData;

static uint32_t s_uptimeMs = 100U;
static uint32_t s_uptimeS = 5U;
static EventMask_t s_events = EVENT_NONE;
static EcuState_t s_lastTransitionTarget = StateOff;
static uint8_t s_transitionCalls = 0U;
static uint8_t s_dtcLogCalls = 0U;
static DtcCode_t s_storedDtc = DtcNone;
static bool s_tempRecoveryOk = false;
static bool s_battActive = false;
static bool s_battRecoveryOk = true;
static bool s_sensorRecoveryOk = true;
static uint8_t s_faultClearCalls = 0U;

uint32_t Scheduler_GetUptime_ms(void) { return s_uptimeMs; }
uint32_t Scheduler_GetUptime_s(void) { return s_uptimeS; }

void Event_Set(EventMask_t eventMask) { s_events |= eventMask; }
void Event_Clear(EventMask_t eventMask) { s_events &= ~eventMask; }
EventMask_t Event_Consume(EventMask_t eventMask)
{
    EventMask_t hit = s_events & eventMask;
    s_events &= ~eventMask;
    return hit;
}

Std_ReturnType FSM_Transition(ECU_State_t targetState)
{
    s_transitionCalls++;
    s_lastTransitionTarget = targetState;
    return EOk;
}

void FSM_UpdateActuators(uint8_t fanDutyPct) { g_ecuData.fanDutyPct = fanDutyPct; }

void DTC_Log(DtcCode_t code, uint32_t timestamp_s, int16_t freezeFrame)
{
    (void)timestamp_s;
    (void)freezeFrame;
    s_dtcLogCalls++;
    s_storedDtc = code;
}

bool DTC_Clear(DtcCode_t code)
{
    if (s_storedDtc == code)
    {
        s_storedDtc = DtcNone;
        return true;
    }
    return false;
}

DtcCode_t DTC_GetActiveCode(void) { return s_storedDtc; }
bool DTC_IsStored(DtcCode_t code) { return (code != DtcNone) && (s_storedDtc == code); }

void mEXTI_SetCallback(uint8_t Line, EXTI_Callback_t CallbackPtr)
{
    (void)Line;
    (void)CallbackPtr;
}

void hFAN_ForceMax(void) {}
void hFAN_Stop(void) {}
Std_ReturnType hBUZZER_SetBeep(uint8_t beepFreq_hz) { (void)beepFreq_hz; return EOk; }
Std_ReturnType hBUZZER_SetState(BuzzerState_t state) { (void)state; return EOk; }
Std_ReturnType hLED_SetState(LedId_t ledId, LedState_t state) { (void)ledId; (void)state; return EOk; }
Std_ReturnType hLED_Blink(LedId_t ledId, uint8_t freq_hz) { (void)ledId; (void)freq_hz; return EOk; }
Std_ReturnType hLCD_WriteString(uint8_t row, uint8_t col, const char *str) { (void)row; (void)col; (void)str; return EOk; }
int16_t hLM35_GetLastTemp_x10(void) { return 920; }
uint16_t hLM35_GetLastRawADC(void) { return 188U; }
uint16_t hBATT_GetLastVoltage_mV(void) { return 12600U; }
uint16_t hBATT_GetLastRawADC(void) { return 645U; }

bool Fault_Temp_IsRecoveryAllowed(float currentTemp_C) { (void)currentTemp_C; return s_tempRecoveryOk; }
void Fault_Temp_Clear(void) { s_faultClearCalls++; }
bool Fault_Batt_IsActive(void) { return s_battActive; }
bool Fault_Batt_IsRecoveryAllowed(float currentVoltage_V) { (void)currentVoltage_V; return s_battRecoveryOk; }
void Fault_Batt_Clear(void) { s_faultClearCalls++; }
bool Fault_Sensor_IsRecoveryAllowed(uint16_t rawAdcTemp, uint16_t rawAdcBatt) { (void)rawAdcTemp; (void)rawAdcBatt; return s_sensorRecoveryOk; }
void Fault_Sensor_Clear(void) { s_faultClearCalls++; }

void setUp(void)
{
    memset(&g_ecuData, 0, sizeof(g_ecuData));
    g_ecuData.engineTemp_C = 92.0f;
    g_ecuData.batteryVoltage_V = 12.6f;
    g_ecuData.activeDTC = DtcF001OverTemp;
    s_events = EVENT_NONE;
    s_lastTransitionTarget = StateOff;
    s_transitionCalls = 0U;
    s_dtcLogCalls = 0U;
    s_storedDtc = DtcNone;
    s_tempRecoveryOk = false;
    s_battActive = false;
    s_battRecoveryOk = true;
    s_sensorRecoveryOk = true;
    s_faultClearCalls = 0U;
}

void tearDown(void)
{
}

void test_State_FAULT_OnEntry_LogsNewDtcOnceAndSkipsDuplicateIfAlreadyStored(void)
{
    State_FAULT_OnEntry();
    TEST_ASSERT_EQUAL_UINT8(1U, s_dtcLogCalls);
    TEST_ASSERT_EQUAL(DtcF001OverTemp, s_storedDtc);

    /* Reboot recovery path where DTC is already active in EEPROM */
    State_FAULT_OnEntry();
    TEST_ASSERT_EQUAL_UINT8(1U, s_dtcLogCalls);
}

void test_State_SAFE_MODE_OnRun_DoesNotLatchPrematureResetButtonPress(void)
{
    State_FAULT_OnEntry();
    State_SAFE_MODE_OnEntry();
    s_transitionCalls = 0U;

    /* Press PE7 while temperature is still too high (s_tempRecoveryOk = false) */
    Event_Set(EVENT_FAULT_RESET);
    State_SAFE_MODE_OnRun();
    TEST_ASSERT_FALSE(State_SAFE_MODE_AreConditionsMet());
    TEST_ASSERT_EQUAL_UINT8(0U, s_transitionCalls);

    /* Temperature cools below hysteresis: must NOT auto-exit without fresh PE7 press */
    s_tempRecoveryOk = true;
    g_ecuData.engineTemp_C = 70.0f;
    State_SAFE_MODE_OnRun();
    TEST_ASSERT_TRUE(State_SAFE_MODE_AreConditionsMet());
    TEST_ASSERT_EQUAL_UINT8(0U, s_transitionCalls);
    TEST_ASSERT_EQUAL(DtcF001OverTemp, s_storedDtc);

    /* Fresh PE7 press while recovery conditions are met -> clears DTC and exits to OFF */
    Event_Set(EVENT_FAULT_RESET);
    State_SAFE_MODE_OnRun();
    TEST_ASSERT_EQUAL_UINT8(1U, s_transitionCalls);
    TEST_ASSERT_EQUAL(STATE_OFF, s_lastTransitionTarget);
    TEST_ASSERT_EQUAL(DtcNone, s_storedDtc);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_State_FAULT_OnEntry_LogsNewDtcOnceAndSkipsDuplicateIfAlreadyStored);
    RUN_TEST(test_State_SAFE_MODE_OnRun_DoesNotLatchPrematureResetButtonPress);
    return UNITY_END();
}
