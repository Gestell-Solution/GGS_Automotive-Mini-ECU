/**
 * @file      State_OFF.c
 * @brief     FSM STATE_OFF driver implementation.
 * @details   Implements standby actuator shutdown, ignition event handling, debounce
 *            filtering, safety fault checks, and state exit cleanup for STATE_OFF.
 * @version   1.0.0
 * @author    Developer: Naira Mohammed (naira.mohammed.76@gmail.com)
 * @date      2026-11-17
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#include "../../../Common/Config.h"
#include <stdint.h>
#include "State_OFF.h"
#include "../../../Mcal/Exti/EXTI_Interface.h"

#if ModuleFsmEnabled == Enable

#include "../../../Hal/Actuators/Buzzer/Buzzer_Interface.h"
#include "../../../Hal/Actuators/Fan/FAN_Interface.h"
#include "../../../Hal/Actuators/Led/LED_Interface.h"
#include "../../../Hal/Actuators/Led/LED_Private.h"
#include "../../../Hal/Lcd/Lcd_Interface.h"
#include "../../../Mcal/Usart0/Usart0_Interface.h"
#include "../../../OS/Schedular/Scheduler_Interface.h"
#include "../../../OS/EventFlags/EventFlags_Interface.h"
#include "../CORE/FSM_Interface.h"
#include "../../../Common/Definition.h"
#include "../../DTC/DTC_Manager_Interface.h"

/** @brief Internal ignition control and arbitration block initialized to safe default values. */
static IgnitionControlBlock_t g_ignitionControl = {
    .ignitionState = false,
    .lastTriggerSource = IGN_SOURCE_NONE,
    .lastToggleTimestamp_ms = 0U
};

/* Indicates whether a previous ignition transition occurred. */
static bool g_hasPreviousToggle = false;


/**
- @brief EXTI callback executed inside the ignition button ISR while in STATE_OFF.
 */
static void State_OFF_IgnitionCallback(void)
{
    Event_Set(EVENT_IGNITION_ON);
}

void State_OFF_OnEntry(void)
{
    /* 1. Silence actuators: release FAILSAFE mode, stop fan, turn off warning/status LEDs, silence buzzer */
    hFAN_Init();
    hLED_SetState(LED_POWER_GREEN, LED_STATE_ON);
    hLED_SetState(LED_STATUS_BLUE, LED_STATE_OFF);
    hLED_SetState(LED_WARNING_YELLOW, LED_STATE_OFF);
    hBUZZER_SetState(BUZZER_STATE_OFF);

    /* 2. Update LCD cockpit layout to standby mode (flushed by 200ms LCD task) */
    hLCD_WriteString(0, 0, "MODE: OFF | IGN: OFF");

    /* 3. Update shared ignition state to off */
    g_ignitionControl.ignitionState = false;
    g_ecuData.ignitionActive = false;
    g_ecuData.fanDutyPct = 0U;

    // Scheduler_DisableTask("ADC");

    /* 4. Register ignition EXTI callback for STATE_OFF */
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT6, State_OFF_IgnitionCallback);
}

void State_OFF_OnRun(void)
{
    EventMask_t evt;
    
    /* 1. Check for pending ignition events from the Event Flag Queue */
    evt = Event_Consume(EVENT_IGNITION_ON);

    /* 2. If ignition event is set, trigger ignition from button source */
    if (evt & EVENT_IGNITION_ON)
    {
        (void)State_OFF_TriggerIgnition(IGN_SOURCE_BUTTON, True);
    }
}

void State_OFF_OnExit(void)
{
    /* 1. Detach STATE_OFF ignition callbacks on state exit */
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT6, Null);

    /* 2. Clear pending ignition event flags on exit from STATE_OFF */
    Event_Clear(EVENT_IGNITION_ON | EVENT_IGNITION_OFF);
}

Std_ReturnType State_OFF_TriggerIgnition(IgnitionSource_t source, bool startRequested)
{
    /* 1. Capture current uptime */
    uint32_t now = Scheduler_GetUptime_ms();

    /* 1. Reject invalid ignition requests. */

    if (startRequested != true)
    {
        return ENotOk;
    }

    if ((source < IGN_SOURCE_BUTTON) ||
        (source > IGN_SOURCE_WIFI))
    {
        return ENotOk;
    }

    /* Accept ignition requests only while ECU is in STATE_OFF */
    if (FSM_IsState(STATE_OFF) == False)
    {
        return ENotOk;
    }

    /* 2. Check debounce lockout window; reject if within lockout period 
     *    Apply debounce protection.
     *    The first ignition request is always allowed.
     */
    if (g_hasPreviousToggle == true)
    {
        if ((now - g_ignitionControl.lastToggleTimestamp_ms) < IGNITION_DEBOUNCE_LOCKOUT_MS)
        {
            return ENotOk;
        }
    }

    /* 3. If startRequested is true: verify safety, update control block, transition to STATE_START */
    if (startRequested == true)
    {
        DtcCode_t activeDTC = g_ecuData.activeDTC;

        /* Verify safety: reject if an active DTC forbids ignition */
        if (activeDTC != DTC_NONE)
        {
            return ENotOk;    
        }

        /* Update control block */
        g_ignitionControl.ignitionState = True;
        g_ignitionControl.lastTriggerSource = source;
        g_ignitionControl.lastToggleTimestamp_ms = now;
        g_hasPreviousToggle = True;

        /* Command FSM transition */
        (void)FSM_Transition(STATE_START);
        return EOk;
    }

    /* 4. Return ENotOk if start was not requested */
    return ENotOk;
}

bool State_OFF_IsIgnitionActive(void)
{
    /* Return current ignition active flag from control block */
    return g_ignitionControl.ignitionState;
}
#endif