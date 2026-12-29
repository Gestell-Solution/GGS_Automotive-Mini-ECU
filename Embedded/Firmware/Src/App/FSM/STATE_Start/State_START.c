/**
 * @file      State_START.c
 * @brief     Implementation of ECU STATE_START boot and hardware self-test logic.
 * @details   Executes the 2000 ms Power-On Self-Test (POST) sequence, validates
 *            LM35 (ADC0) and Battery (ADC1) channels across consecutive samples,
 *            verifies LCD and Timer0 PWM readiness, and transitions to StateRun
 *            on success or StateFault on failure.
 * @version   1.0.0
 * @author    Developer: Naira Mohammed (naira.mohammed.76@gmail.com)
 * @date      2026-11-21
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#include "../../../Common/Config.h"
#include "../../../Common/Definition.h"

#if ModuleFsmEnabled == Enable
#include "State_START.h"
#include "../../../Hal/Lcd/Lcd_Interface.h"
#include "../../../OS/Schedular/Scheduler_Interface.h"
#include "../../../Hal/Sensors/LM35/LM35_Interface.h"
#include "../../../Hal/Sensors/Batt/BATT_Interface.h"
#include "../../../App/FSM/CORE/FSM_Interface.h"
#include "../../../App/DTC/DTC_Manager_Interface.h"
#include "../../../Hal/Actuators/Fan/FAN_Interface.h"
#include "../../../Hal/Actuators/Led/LED_Interface.h"
#include "../../../Mcal/Dio/DIO_Interface.h"
#include "../../../Mcal/Timer2/TIMER2_interface.h"

/**
 * @brief Control block instance managing STATE_START timing, step, and POST status.
 * @note  Make sure LCD strings match the display column width.
 */
static StartControlBlock_t g_startControl;

/** @brief Status returned by LCD cursor positioning check during entry. */
static Std_ReturnType g_lcdStatus = ENotOk;

/** @brief Flag indicating a hardware or ADC self-test fault occurred during POST. */
static bool g_postFaultDetected = False;

/** @brief Non-blocking consecutive faulty sample counters during POST. */
static uint8_t g_badLm35Samples = 0U;
static uint8_t g_badBattSamples = 0U;


/**
 * @brief  Entry callback for STATE_START.
 * @details Resets fan PWM to 0% AUTO, resets control block state
 *          and flags, and stages the boot splash screen on the LCD.
 * @todo V2: init HC05 and ESP-01
 * @return void
 */
void State_START_OnEntry(void)
{
    /* Ensure fan starts at 0% AUTO mode */
    hFAN_Init();

    /* Initialize control block flags and counters */
    g_startControl.startEntryTimestamp_ms = Scheduler_GetUptime_ms();
    g_startControl.selfTestComplete = False;
    g_startControl.selfTestPassed = False;
    g_startControl.selfTestStep = 0U;
    g_postFaultDetected = False;
    g_badLm35Samples = 0U;
    g_badBattSamples = 0U;

    /* Check LCD cursor status and stage boot splash screen */
    g_lcdStatus = hLCD_SetCursor(FirstLine, 0);
    hLCD_WriteString(FirstLine, 0, "  GESTELL MINI-ECU  ");
    hLCD_WriteString(SecondLine, 0, "SELF-TEST RUNNING...");
    hLCD_WriteString(ThirdLine, 0, "CHECKING SENSORS...");
    hLCD_WriteString(FourthLine, 0, "SYSTEM V1.0.0-OFFLINE");
}

/**
 * @brief  Cyclic execution callback for STATE_START.
 * @details Non-blocking POST: triggers fresh LM35 and battery ADC reads,
 *          checks LCD and fan status, latches DTCs after consecutive bad samples,
 *          and transitions to StateFault or StateRun.
 * @return void
 */
void State_START_OnRun(void)
{
    uint32_t elapsed = Scheduler_GetUptime_ms() - g_startControl.startEntryTimestamp_ms;

    /* Trigger fresh ADC samples (non-blocking across FSM_Run ticks) */
    float tempC = (float)hLM35_ReadTemp_x10() / 10.0f;
    float battV = (float)hBATT_ReadVoltage_mV() / 1000.0f;
    uint16_t rawLM35 = hLM35_GetLastRawADC();
    uint16_t rawBATT = hBATT_GetLastRawADC();
    FSM_UpdateSensors(tempC, battV);

    /* LM35: validate unsaturated range */
    if ((rawLM35 < START_LM35_RAW_MIN) || (rawLM35 > START_LM35_RAW_MAX))
    {
        g_badLm35Samples++;
        if (g_badLm35Samples >= START_SAMPLES_TO_LATCH)
        {
            g_postFaultDetected = True;
            if (g_ecuData.activeDTC == DtcNone)
            {
                g_ecuData.activeDTC = DtcF003SensorError;
            }
            if (!DTC_IsStored(DtcF003SensorError))
            {
                DTC_Log(DtcF003SensorError, Scheduler_GetUptime_s(), (int16_t)rawLM35);
            }
        }
    }
    else
    {
        g_badLm35Samples = 0U;
    }

    /* Battery: validate harness saturation & minimum threshold */
    if ((rawBATT < START_BATT_RAW_MIN) || (rawBATT > START_LM35_RAW_MAX))
    {
        g_badBattSamples++;
        if (g_badBattSamples >= START_SAMPLES_TO_LATCH)
        {
            DtcCode_t battDtc = (rawBATT > START_LM35_RAW_MAX) ? DtcF003SensorError : DtcF002BatteryFault;
            g_postFaultDetected = True;
            if (g_ecuData.activeDTC == DtcNone)
            {
                g_ecuData.activeDTC = battDtc;
            }
            if (!DTC_IsStored(battDtc))
            {
                DTC_Log(battDtc, Scheduler_GetUptime_s(), (int16_t)rawBATT);
            }
        }
    }
    else
    {
        g_badBattSamples = 0U;
    }

    /* LCD / fan check */
    if ((g_lcdStatus != EOk) || (hFAN_GetSpeed() != 0U))
    {
        g_postFaultDetected = True;
        if (g_ecuData.activeDTC == DtcNone)
        {
            g_ecuData.activeDTC = DtcF003SensorError;
        }
    }

    /* Enter FAULT if POST failed or a stale DTC is still stored */
    if ((g_postFaultDetected == True) || (DTC_GetActiveCode() != DtcNone))
    {
        if (g_ecuData.activeDTC == DtcNone)
        {
            g_ecuData.activeDTC = DTC_GetActiveCode();
        }

        g_startControl.selfTestComplete = True;
        g_startControl.selfTestPassed   = False;
        g_ecuData.selfTestPassed        = False;
        (void)FSM_Transition(StateFault);
        return;
    }

    if (elapsed >= START_SELFTEST_DURATION_MS)
    {
        g_startControl.selfTestComplete = True;
        g_startControl.selfTestPassed   = True;
        g_ecuData.selfTestPassed        = True;
        (void)FSM_Transition(StateRun);
    }
}

/**
 * @brief  Exit callback for STATE_START.
 * @details Resets control block fields and clears the LCD buffer before leaving
 *          the state.
 * @return void
 */
void State_START_OnExit(void)
{
    g_startControl.startEntryTimestamp_ms = 0U;
    g_startControl.selfTestComplete = False;
    g_startControl.selfTestPassed = False;
    g_startControl.selfTestStep = 0U;

    hLCD_Clear();
}

/**
 * @brief  Returns whether the Power-On Self-Test passed.
 * @return bool True if self-test passed, False otherwise.
 */
bool State_START_IsSelfTestPassed(void)
{
    return g_startControl.selfTestPassed;
       
}
#endif