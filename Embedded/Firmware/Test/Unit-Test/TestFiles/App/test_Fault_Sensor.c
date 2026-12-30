/**
 * @file    test_Fault_Sensor.c
 * @brief   Host unit tests for Fault_Sensor (F003 open-circuit & short-to-GND).
 */

#include <string.h>
#include "unity.h"
#include "App/Fault/Fault_Sensor.h"
#include "App/FSM/CORE/FSM_Interface.h"

ECUData_t g_ecuData;

static EcuState_t s_currentState = StateRun;
static Std_ReturnType s_transitionResult = EOk;
static uint8_t s_transitionCalls = 0U;
static DtcCode_t s_dtcSeenInsideTransition = DtcNone;
static uint16_t s_rawTemp = 500U;
static uint16_t s_rawBatt = 500U;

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

uint16_t hLM35_GetLastRawADC(void)
{
    return s_rawTemp;
}

uint16_t hBATT_GetLastRawADC(void)
{
    return s_rawBatt;
}

void setUp(void)
{
    memset(&g_ecuData, 0, sizeof(g_ecuData));
    g_ecuData.activeDTC = DtcNone;
    s_currentState = StateRun;
    s_transitionResult = EOk;
    s_transitionCalls = 0U;
    s_dtcSeenInsideTransition = DtcNone;
    s_rawTemp = 500U;
    s_rawBatt = 500U;
    Fault_Sensor_Init();
}

void tearDown(void)
{
}

void test_Fault_Sensor_OpenCircuit_SetsF003BeforeTransition(void)
{
    TEST_ASSERT_FALSE(Fault_Sensor_Monitor(500U, 1023U));
    TEST_ASSERT_FALSE(Fault_Sensor_Monitor(500U, 1023U));
    TEST_ASSERT_TRUE(Fault_Sensor_Monitor(500U, 1023U));

    TEST_ASSERT_EQUAL_UINT8(1U, s_transitionCalls);
    TEST_ASSERT_EQUAL(DtcF003SensorError, s_dtcSeenInsideTransition);
    TEST_ASSERT_EQUAL(DtcF003SensorError, g_ecuData.activeDTC);
    TEST_ASSERT_TRUE(Fault_Sensor_IsActive());
}

void test_Fault_Sensor_ShortToGnd_ClearsAndReArmsForSecondFault(void)
{
    TEST_ASSERT_FALSE(Fault_Sensor_Monitor(0U, 500U));
    TEST_ASSERT_FALSE(Fault_Sensor_Monitor(0U, 500U));
    TEST_ASSERT_TRUE(Fault_Sensor_Monitor(0U, 500U));
    TEST_ASSERT_EQUAL(DtcF003SensorError, s_dtcSeenInsideTransition);

    TEST_ASSERT_TRUE(Fault_Sensor_IsRecoveryAllowed(500U, 500U));
    TEST_ASSERT_TRUE(Fault_Sensor_IsRecoveryAllowed(36U, 645U)); /* ~17.6 C room temp */
    TEST_ASSERT_FALSE(Fault_Sensor_IsRecoveryAllowed(24U, 645U));
    Fault_Sensor_Clear();
    TEST_ASSERT_FALSE(Fault_Sensor_IsActive());
    TEST_ASSERT_EQUAL(DtcNone, g_ecuData.activeDTC);

    s_currentState = StateRun;
    s_dtcSeenInsideTransition = DtcNone;
    TEST_ASSERT_FALSE(Fault_Sensor_Monitor(500U, 0U));
    TEST_ASSERT_FALSE(Fault_Sensor_Monitor(500U, 0U));
    TEST_ASSERT_TRUE(Fault_Sensor_Monitor(500U, 0U));

    TEST_ASSERT_EQUAL_UINT8(2U, s_transitionCalls);
    TEST_ASSERT_EQUAL(DtcF003SensorError, s_dtcSeenInsideTransition);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Fault_Sensor_OpenCircuit_SetsF003BeforeTransition);
    RUN_TEST(test_Fault_Sensor_ShortToGnd_ClearsAndReArmsForSecondFault);
    return UNITY_END();
}
