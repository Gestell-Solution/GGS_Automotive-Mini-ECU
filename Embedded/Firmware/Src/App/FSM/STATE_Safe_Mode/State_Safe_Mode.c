/**
 * @file      State_Safe_Mode_Program.c
 * @author    (Developer: Abdulrahman Ali)
 * @author    (Reviewer:Beshoy Esmat)
 * @brief     Implementation for the Safe Mode state.
 * @details   This source file contains the implementation for the Safe Mode state
 *  including actuator lockdown handling, dual-barrier recovery logic, and EEPROM logging.
 * @version   1.0.0
 * @date      22/11/2026
 * @copyright Copyright (c) 2026, Gestell Company
 */
#include "../../../Common/Config.h"
#include "../../../Common/Definition.h"
#include "../../../OS/Schedular/Scheduler_Interface.h"
#include "../../../OS/EventFlags/EventFlags_Interface.h"
#include "../CORE/FSM_Interface.h"
#include "../../DTC/DTC_Manager_Interface.h"
#include "State_Safe_Mode.h"
#include "../../../Mcal/Exti/EXTI_Interface.h"
#include "../../Fault/Fault_Batt.h"
#include "../../Fault/Fault_Sensor.h"
#include "../../Fault/Fault_Temp.h"
#if ModuleFsmEnabled == Enable

static SafeModeControlBlock_t g_safeModeControl;

/**
 * @brief   Entry handler for STATE_FAULT.
 * @details Latches the active DTC, captures entry timestamp, enforces emergency
 *          actuator fail-safes, and alerts the user on LCD.
 */

static void Reset_CallBack(void)
{
    Event_Set(EVENT_FAULT_RESET);
}

void State_FAULT_OnEntry(void)
{
    g_safeModeControl.resetSignalReceived = false;
    g_safeModeControl.recoveryConditionsMet = false;
    g_safeModeControl.faultEntryTimestamp_ms = Scheduler_GetUptime_ms();
    g_safeModeControl.lockedDTC = (g_ecuData.activeDTC != DtcNone) ? g_ecuData.activeDTC : DTC_GetActiveCode();
    g_ecuData.activeDTC = g_safeModeControl.lockedDTC;
    g_ecuData.ignitionActive = false;

    hFAN_ForceMax();
    FSM_UpdateActuators(100U);

    if ((g_safeModeControl.lockedDTC != DtcNone) &&
        !DTC_IsStored(g_safeModeControl.lockedDTC))
    {
        int16_t freezeFrame = 0;

        switch (g_safeModeControl.lockedDTC)
        {
            case DtcF001OverTemp:
                freezeFrame = hLM35_GetLastTemp_x10();
                break;
            case DtcF002BatteryFault:
                freezeFrame = (int16_t)hBATT_GetLastVoltage_mV();
                break;
            case DtcF003SensorError:
                freezeFrame = (int16_t)hBATT_GetLastRawADC();
                break;
            default:
                freezeFrame = 0;
                break;
        }

        DTC_Log(g_safeModeControl.lockedDTC, Scheduler_GetUptime_s(), freezeFrame);
    }

    (void)hBUZZER_SetBeep(2U);
    (void)hLED_SetState(LED_WARNING_YELLOW, LED_STATE_ON);
    (void)hLED_SetState(LED_STATUS_BLUE, LED_STATE_OFF);
    mEXTI_SetCallback(EXTI_Line_INT7, Reset_CallBack);
}

/**
 * @brief   Cyclic execution handler for STATE_FAULT.
 * @details Immediately transitions the FSM from STATE_FAULT into STATE_SAFE_MODE
 *          within the 50 ms safety latency budget.
 */
void State_FAULT_OnRun(void)
{
    (void)FSM_Transition(STATE_SAFE_MODE);
}

/**
 * @fn      void State_FAULT_OnExit(void)
 * @brief   Exit handler for STATE_FAULT.
 * @details Performs cleanup actions prior to transitioning out of the immediate fault state.
 */
void State_FAULT_OnExit(void)
{
    return;
}

/**
 * @brief   Entry handler for STATE_SAFE_MODE.
 * @details Configures degraded limp-home actuator limits and updates LCD status
 *          to indicate Safe Mode operation.
 */

void State_SAFE_MODE_OnEntry(void)
{

    /**
     * Enforce emergency cooling
     */
    hFAN_ForceMax();
    FSM_UpdateActuators(100U);
    /**
     * Enforce warning indication (2 Hz blink & 2 Hz beep)
     */
    (void)hLED_Blink(LED_WARNING_YELLOW, 2U);
    (void)hBUZZER_SetBeep(2U);
    (void)hLED_SetState(LED_STATUS_BLUE, LED_STATE_OFF);
    (void)hLED_SetState(LED_POWER_GREEN, LED_STATE_OFF);
    /**
     * Update LCD cockpit display
     */
    hLCD_WriteString(FirstLine, 0, "MODE: SAFE | ALARM!");
    hLCD_WriteString(SecondLine, 0, "COOLING AT 100%");
    switch (g_safeModeControl.lockedDTC)
    {
        case DtcF001OverTemp:
            hLCD_WriteString(ThirdLine, 0, "DTC: F001 ACTIVE    ");
            break;
        case DtcF002BatteryFault:
            hLCD_WriteString(ThirdLine, 0, "DTC: F002 ACTIVE    ");
            break;
        case DtcF003SensorError:
            hLCD_WriteString(ThirdLine, 0, "DTC: F003 ACTIVE    ");
            break;
        case DtcF004CommsTimeout:
            hLCD_WriteString(ThirdLine, 0, "DTC: F004 ACTIVE    ");
            break;
        case DtcF005Watchdog:
            hLCD_WriteString(ThirdLine, 0, "DTC: F005 ACTIVE    ");
            break;
        case DtcNone:
        default:
            hLCD_WriteString(ThirdLine, 0, "DTC: NONE           ");
            break;
    }
    hLCD_WriteString(FourthLine, 0, "PRESS INT7 TO RESET ");
    /**
     * Clear recovery flags (resetSignalReceived must be pressed while in SAFE_MODE)
     */
    g_safeModeControl.recoveryConditionsMet = false;
    g_safeModeControl.resetSignalReceived = false;
    Event_Clear(EVENT_FAULT_RESET);
}

/**
 * @brief   Cyclic execution handler for STATE_SAFE_MODE.
 * @details Evaluates sensor recovery thresholds and listens for hardware reset
 *          (PE7 / INT7) or wireless CLEAR_DTC commands to restore normal drive mode.
 */
void State_SAFE_MODE_OnRun(void)
{
    EventMask_t resetEvt = Event_Consume(EVENT_FAULT_RESET);

    /* Evaluate environmental/sensor recovery thresholds before latching reset input */
    (void)State_SAFE_MODE_IsRecoveryAllowed();

    if (g_safeModeControl.recoveryConditionsMet == 0U)
    {
        /* Do not latch premature INT7 presses while fault conditions still persist */
        g_safeModeControl.resetSignalReceived = false;
    }
    else if ((resetEvt & EVENT_FAULT_RESET) != 0U)
    {
        g_safeModeControl.resetSignalReceived = true;
    }

    if (State_SAFE_MODE_IsRecoveryAllowed() == True)
    {
        DtcCode_t locked = g_safeModeControl.lockedDTC;

        if (locked != DtcNone)
        {
            DTC_Clear(locked);
        }

        for (uint8_t i = 0U; (i < DTC_MAX_RECORDS) && (DTC_GetActiveCode() != DtcNone); i++)
        {
            DTC_Clear(DTC_GetActiveCode());
        }

        FSM_Transition(STATE_OFF);
    }
}

/**
 * @brief   Exit handler for STATE_SAFE_MODE.
 * @details Clears latched fault flags in the control block and restores normal
 *          operational LCD indicators upon returning to STATE_RUN.
 */
void State_SAFE_MODE_OnExit(void)
{
    /**
     * Silence emergency alarms
     */
    hBUZZER_SetState(BUZZER_STATE_OFF);
    hLED_SetState(LED_WARNING_YELLOW, LED_STATE_OFF);
    /**
     * Return cooling fan control from failsafe to normal mode
     */
    hFAN_Stop();
    /**
     * Clear internal control block
     */
    g_safeModeControl.lockedDTC = DTC_NONE;
    g_ecuData.activeDTC = DTC_NONE;
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT7, Null);
    Event_Clear(EVENT_FAULT_RESET);
    Fault_Batt_Clear(); 
    Fault_Temp_Clear();
    Fault_Sensor_Clear();
}

/**
 * @brief   Checks whether all hardware and environmental conditions allow exiting Safe Mode.
 * @details Verifies that engine temperature is <= SAFE_MODE_TEMP_RECOVERY_C,
 *          battery voltage is within [SAFE_MODE_BATT_MIN_RECOVERY_V, SAFE_MODE_BATT_MAX_RECOVERY_V],
 *          and a valid reset signal (EVENT_FAULT_RESET / CLEAR_DTC) has been received.
 */
uint8_t State_SAFE_MODE_IsRecoveryAllowed(void)
{
    bool tempOk = Fault_Temp_IsRecoveryAllowed(g_ecuData.engineTemp_C);
    bool battOk = Fault_Batt_IsActive()
                  ? Fault_Batt_IsRecoveryAllowed(g_ecuData.batteryVoltage_V)
                  : ((g_ecuData.batteryVoltage_V >= SAFE_MODE_BATT_MIN_RECOVERY_V) &&
                     (g_ecuData.batteryVoltage_V <= SAFE_MODE_BATT_MAX_RECOVERY_V));
    bool sensorOk = Fault_Sensor_IsRecoveryAllowed(hLM35_GetLastRawADC(), hBATT_GetLastRawADC());

    g_safeModeControl.recoveryConditionsMet = (tempOk && battOk && sensorOk) ? 1U : 0U;

    return (g_safeModeControl.recoveryConditionsMet && g_safeModeControl.resetSignalReceived);
}

bool State_SAFE_MODE_AreConditionsMet(void)
{
    return (g_safeModeControl.recoveryConditionsMet != 0U);
}

#endif