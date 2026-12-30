/**
 * @file    test_Fault_Temp.c
 * @brief   Host unit tests for Fault_Temp (EOk transition, activeDTC order, repeat recovery).
 */

#include <string.h>
#include "unity.h"
#include "App/Fault/Fault_Temp.h"
#include "App/FSM/CORE/FSM_Interface.h"

/* =========================================================================
 * Link-Time Fakes & Spies
 * ========================================================================= */
ECUData_t g_ecuData;

static EcuState_t s_currentState = StateRun;
static Std_ReturnType s_transitionResult = EOk;
static uint8_t s_transitionCalls = 0U;
static DtcCode_t s_dtcSeenInsideTransition = DtcNone;
static uint8_t s_fanForceMaxCalls = 0U;
static uint32_t s_uptimeMs = 100U;
static float s_fakeTempC = 30.0f;
static uint16_t s_fakeRawTemp = 62U;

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

void hFAN_ForceMax(void)
{
    s_fanForceMaxCalls++;
}

float hLM35_ReadTemp_C(void)
{
    return s_fakeTempC;
}

uint16_t hLM35_GetLastRawADC(void)
{
    return s_fakeRawTemp;
}

void setUp(void)
{
    memset(&g_ecuData, 0, sizeof(g_ecuData));
    g_ecuData.activeDTC = DtcNone;
    s_currentState = StateRun;
    s_transitionResult = EOk;
    s_transitionCalls = 0U;
    s_dtcSeenInsideTransition = DtcNone;
    s_fanForceMaxCalls = 0U;
    s_uptimeMs = 100U;
    s_fakeTempC = 30.0f;
    s_fakeRawTemp = 62U;
    Fault_Temp_Init();
}

void tearDown(void)
{
}

void test_Fault_Temp_Monitor_SetsActiveDtcBeforeFsmTransitionAndLatchesOnEOk(void)
{
    TEST_ASSERT_FALSE(Fault_Temp_Monitor(92.0f));
    TEST_ASSERT_TRUE(Fault_Temp_Monitor(92.0f));

    TEST_ASSERT_EQUAL_UINT8(1U, s_transitionCalls);
    TEST_ASSERT_EQUAL(DtcF001OverTemp, s_dtcSeenInsideTransition);
    TEST_ASSERT_EQUAL(DtcF001OverTemp, g_ecuData.activeDTC);
    TEST_ASSERT_TRUE(Fault_Temp_IsActive());
    TEST_ASSERT_EQUAL_UINT8(1U, s_fanForceMaxCalls);
}

void test_Fault_Temp_RepeatFaultAfterSafeModeRecovery_TriggersSecondFault(void)
{
    /* 1st fault */
    TEST_ASSERT_FALSE(Fault_Temp_Monitor(92.0f));
    TEST_ASSERT_TRUE(Fault_Temp_Monitor(92.0f));
    TEST_ASSERT_TRUE(Fault_Temp_IsActive());

    /* Simulate cooling in SafeMode (Fault_TempTask does not run in SafeMode) */
    TEST_ASSERT_FALSE(Fault_Temp_IsRecoveryAllowed(80.0f));
    TEST_ASSERT_TRUE(Fault_Temp_IsRecoveryAllowed(70.0f));

    /* State_SAFE_MODE_OnExit clears fault */
    Fault_Temp_Clear();
    TEST_ASSERT_FALSE(Fault_Temp_IsActive());
    TEST_ASSERT_EQUAL(DtcNone, g_ecuData.activeDTC);

    /* 2nd fault in next RUN cycle */
    s_currentState = StateRun;
    s_dtcSeenInsideTransition = DtcNone;
    TEST_ASSERT_FALSE(Fault_Temp_Monitor(93.0f));
    TEST_ASSERT_TRUE(Fault_Temp_Monitor(93.0f));

    TEST_ASSERT_EQUAL_UINT8(2U, s_transitionCalls);
    TEST_ASSERT_EQUAL(DtcF001OverTemp, s_dtcSeenInsideTransition);
    TEST_ASSERT_TRUE(Fault_Temp_IsActive());
}

void test_Fault_Temp_Monitor_RejectedTransition_RestoresPreviousDtc(void)
{
    s_transitionResult = ENotOk;
    g_ecuData.activeDTC = DtcNone;

    TEST_ASSERT_FALSE(Fault_Temp_Monitor(92.0f));
    TEST_ASSERT_FALSE(Fault_Temp_Monitor(92.0f));

    TEST_ASSERT_EQUAL(DtcNone, g_ecuData.activeDTC);
    TEST_ASSERT_FALSE(Fault_Temp_IsActive());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Fault_Temp_Monitor_SetsActiveDtcBeforeFsmTransitionAndLatchesOnEOk);
    RUN_TEST(test_Fault_Temp_RepeatFaultAfterSafeModeRecovery_TriggersSecondFault);
    RUN_TEST(test_Fault_Temp_Monitor_RejectedTransition_RestoresPreviousDtc);
    return UNITY_END();
}
