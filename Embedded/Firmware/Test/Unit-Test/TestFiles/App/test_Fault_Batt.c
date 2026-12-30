/**
 * @file    test_Fault_Batt.c
 * @brief   Host unit tests for Fault_Batt (EOk transition, activeDTC order, UV/OV repeat).
 */

#include <string.h>
#include "unity.h"
#include "App/Fault/Fault_Batt.h"
#include "App/FSM/CORE/FSM_Interface.h"

ECUData_t g_ecuData;

static EcuState_t s_currentState = StateRun;
static Std_ReturnType s_transitionResult = EOk;
static uint8_t s_transitionCalls = 0U;
static DtcCode_t s_dtcSeenInsideTransition = DtcNone;
static uint32_t s_uptimeMs = 100U;
static float s_fakeBattV = 12.6f;
static uint16_t s_fakeRawBatt = 645U;

Std_ReturnType FSM_Transition(ECU_State_t targetState)
{
    s_transitionCalls++;
    s_dtcSeenInsideTransition = g_ecuData.activeDTC;
    if (s_transitionResult == EOk)
    {
        s_currentState = targetState;
    }
    return s_transitionResult;
}

ECU_State_t FSM_GetState(void)
{
    return s_currentState;
}

uint32_t Scheduler_GetUptime_ms(void)
{
    return s_uptimeMs;
}

float hBATT_ReadVoltage_V(void)
{
    return s_fakeBattV;
}

uint16_t hBATT_GetLastRawADC(void)
{
    return s_fakeRawBatt;
}

void setUp(void)
{
    memset(&g_ecuData, 0, sizeof(g_ecuData));
    g_ecuData.activeDTC = DtcNone;
    s_currentState = StateRun;
    s_transitionResult = EOk;
    s_transitionCalls = 0U;
    s_dtcSeenInsideTransition = DtcNone;
    s_uptimeMs = 100U;
    s_fakeBattV = 12.6f;
    s_fakeRawBatt = 645U;
    Fault_Batt_Init();
}

void tearDown(void)
{
}

void test_Fault_Batt_Monitor_SetsActiveDtcBeforeFsmTransitionAndLatchesOnEOk(void)
{
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(9.5f));
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(9.5f));
    TEST_ASSERT_TRUE(Fault_Batt_Monitor(9.5f));

    TEST_ASSERT_EQUAL_UINT8(1U, s_transitionCalls);
    TEST_ASSERT_EQUAL(DtcF002BatteryFault, s_dtcSeenInsideTransition);
    TEST_ASSERT_EQUAL(DtcF002BatteryFault, g_ecuData.activeDTC);
    TEST_ASSERT_TRUE(Fault_Batt_IsActive());
}

void test_Fault_Batt_UnderVoltageThenClearThenOverVoltage_ReArmsCleanly(void)
{
    /* 1st fault: Under-voltage */
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(9.0f));
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(9.0f));
    TEST_ASSERT_TRUE(Fault_Batt_Monitor(9.0f));

    /* Recovery stability for 200 ms inside [12.0V, 14.5V] */
    s_uptimeMs = 1000U;
    TEST_ASSERT_FALSE(Fault_Batt_IsRecoveryAllowed(13.0f));
    s_uptimeMs = 1200U;
    TEST_ASSERT_TRUE(Fault_Batt_IsRecoveryAllowed(13.0f));

    Fault_Batt_Clear();
    TEST_ASSERT_FALSE(Fault_Batt_IsActive());
    TEST_ASSERT_EQUAL(DtcNone, g_ecuData.activeDTC);

    /* 2nd fault: Over-voltage */
    s_currentState = StateRun;
    s_dtcSeenInsideTransition = DtcNone;
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(17.0f));
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(17.0f));
    TEST_ASSERT_TRUE(Fault_Batt_Monitor(17.0f));

    TEST_ASSERT_EQUAL_UINT8(2U, s_transitionCalls);
    TEST_ASSERT_EQUAL(DtcF002BatteryFault, s_dtcSeenInsideTransition);
    TEST_ASSERT_TRUE(Fault_Batt_IsActive());
}

void test_Fault_Batt_Clear_WhenInactive_ResetsPartialDebounceCounters(void)
{
    /* 2 under-voltage samples (below 3-sample trip threshold) */
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(9.0f));
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(9.0f));
    TEST_ASSERT_FALSE(Fault_Batt_IsActive());

    /* Another fault causes SafeMode exit -> Fault_Batt_Clear() called */
    Fault_Batt_Clear();

    /* Next cycle needs full 3 consecutive samples again */
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(9.0f));
    TEST_ASSERT_FALSE(Fault_Batt_Monitor(9.0f));
    TEST_ASSERT_EQUAL_UINT8(0U, s_transitionCalls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Fault_Batt_Monitor_SetsActiveDtcBeforeFsmTransitionAndLatchesOnEOk);
    RUN_TEST(test_Fault_Batt_UnderVoltageThenClearThenOverVoltage_ReArmsCleanly);
    RUN_TEST(test_Fault_Batt_Clear_WhenInactive_ResetsPartialDebounceCounters);
    return UNITY_END();
}
