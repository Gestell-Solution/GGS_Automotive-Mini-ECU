/**
 * @file      FSM_Program.c
 * @brief     Finite State Machine (FSM) driver implementation for ECU state management.
 * @details   Implements initialization, validated state transitions with critical-section
 *            protection, periodic state execution, state queries, and ECU telemetry updates.
 * @version   1.0.0
 * @author    Developer: Naira Mohammed (naira.mohammed.76@gmail.com)
 * @date      2026-11-17
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#include "../../../Common/Config.h"
#include "../../../Common/Definition.h"
#if ModuleFsmEnabled == Enable

#include "FSM_Interface.h"
#include "FSM_Config.h"
#include "../../../Mcal/Atmega128Register.h"
#include "../../../OS/Schedular/Scheduler_Interface.h"
#include "../../../App/FSM/STATE_Off/State_OFF.h"
#include "../../../App/FSM/STATE_Start/State_START.h"
#include "../../../App/FSM/STATE_Start/State_RUN.h"
#include "../../../App/FSM/STATE_Safe_Mode/State_Safe_Mode.h"
#include "../../../App/FSM/STATE_Diag/State_DIAG.h"
#include "../../../Hal/Sensors/LM35/LM35_Interface.h"
#include "../../../Hal/Sensors/Batt/BATT_Interface.h"

/**
 * @brief Centralized runtime telemetry and state record for the ECU.
 */
ECUData_t g_ecuData;

/**
 * @brief Master state descriptor table indexed by EcuState_t.
 *        Hooks are initialized to Null until dedicated state modules (US-018..US-021)
 *        bind or register their handlers.
 */
static const FSM_StateDescriptor_t g_fsmStateTable[FSM_NUM_STATES] =
    {
        {StateOff, State_OFF_OnEntry, State_OFF_OnRun, State_OFF_OnExit, "OFF"},
        {StateStart, State_START_OnEntry, State_START_OnRun, State_START_OnExit, "START"},
        {StateRun, State_RUN_OnEntry, State_RUN_OnRun, State_RUN_OnExit, "RUN"},
        {StateDiagnostic, State_DIAG_OnEntry, State_DIAG_OnRun, State_DIAG_OnExit, "DIAGNOSTIC"},
        {StateFault, State_FAULT_OnEntry, State_FAULT_OnRun, State_FAULT_OnExit, "FAULT"},
        {StateSafeMode, State_SAFE_MODE_OnEntry, State_SAFE_MODE_OnRun, State_SAFE_MODE_OnExit, "SAFE_MODE"}};

/**
 * @brief  Validates whether a transition from currentState to targetState is permitted.
 */
static bool FSM_IsTransitionLegal(EcuState_t currentState, EcuState_t targetState)
{
    switch (currentState)
    {
    case StateOff:
        if (targetState == StateStart)
        {
            return True;
        }
        return False;

    case StateStart:
        if ((targetState == StateRun) || (targetState == StateFault))
        {
            return True;
        }
        return False;

    case StateRun:
        if ((targetState == StateOff) ||
            (targetState == StateDiagnostic) ||
            (targetState == StateFault))
        {
            return True;
        }
        return False;

    case StateDiagnostic:
        if ((targetState == StateRun) || (targetState == StateFault))
        {
            return True;
        }
        return False;

    case StateFault:
        if (targetState == StateSafeMode)
        {
            return True;
        }
        return False;

    case StateSafeMode:
        if (targetState == StateOff)
        {
            return True;
        }
        return False;

    default:
        return False;
    }
}

void FSM_Init(void)
{
    // Zero all fields in g_ecuData and set intial configurations
    g_ecuData = (ECUData_t){0};
    g_ecuData.currentState = STATE_OFF;
    g_ecuData.previousState = STATE_OFF;
    g_ecuData.stateEntryTimestamp_ms = Scheduler_GetUptime_ms();
    g_ecuData.activeDTC = DTC_NONE;

    /* Execute initial state entry hook if registered */
    if (g_fsmStateTable[STATE_OFF].onEntry != Null)
    {
        g_fsmStateTable[STATE_OFF].onEntry();
    }
}

Std_ReturnType FSM_Transition(ECU_State_t targetState)
{
    if (targetState >= FSM_NUM_STATES)
    {
        return ENotOk;
    }

    if (targetState == g_ecuData.currentState)
    {
        return EOk;
    }

    // Validate legality against transition matrix, achieving AC-3
    if (FSM_IsTransitionLegal(g_ecuData.currentState, targetState) == False)
    {
        return ENotOk;
    }

    // Enter Critical Section (save SREG and cli())
    uint8_t temp = SREG_Reg;

    // clear global interrupt enable bit inside SREG register
    cli();
    // Execute Exit Action of active state, achieving AC-4
    if (g_fsmStateTable[g_ecuData.currentState].onExit != Null)
    {
        g_fsmStateTable[g_ecuData.currentState].onExit();
    }

    // Update state variables
    g_ecuData.previousState = g_ecuData.currentState;
    g_ecuData.currentState = targetState;
    g_ecuData.stateEntryTimestamp_ms = Scheduler_GetUptime_ms();

    // Execute Entry Action of target state
    if (g_fsmStateTable[targetState].onEntry != Null)
    {
        g_fsmStateTable[targetState].onEntry();
    }

    // Restore SREG and return
    SREG_Reg = temp;
    return EOk;
}

void FSM_Run(void)
{
    // fetch active state descriptor
    const FSM_StateDescriptor_t *desc = &g_fsmStateTable[g_ecuData.currentState];

    // update time metric
    g_ecuData.uptimeSeconds = Scheduler_GetUptime_s();

    // Execute Action Function onRun
    if (desc->onRun != Null)
    {
        desc->onRun();
    }
    return;
}

ECU_State_t FSM_GetState(void)
{
    return g_ecuData.currentState;
}

const char *FSM_GetStateString(ECU_State_t state)
{
    if (state >= FSM_NUM_STATES)
    {
        return "Invalid_State";
    }

    return g_fsmStateTable[state].stateName;
}

bool FSM_IsState(ECU_State_t queryState)
{
    if (queryState == g_ecuData.currentState)
    {
        return True;
    }
    else
    {
        return False;
    }
}
// achieving AC-6
const ECUData_t *FSM_GetECUData(void)
{
    return &g_ecuData;
}

void FSM_UpdateSensors(float temp_C, float batt_V)
{
    g_ecuData.engineTemp_C = temp_C;
    g_ecuData.batteryVoltage_V = batt_V;
}

void FSM_UpdateActuators(uint8_t fanDutyPct)
{
    g_ecuData.fanDutyPct = fanDutyPct;
}

void FSM_UpdateCommsStatus(bool btActive, bool wifiActive)
{
    g_ecuData.btConnected = btActive;
    g_ecuData.wifiConnected = wifiActive;
}

void FSM_SampleTask()
{
    float temp = hLM35_ReadTemp_C();
    float volt = hBATT_GetLastVoltage_V();
    FSM_UpdateSensors(temp, volt);
    FSM_UpdateActuators(hFAN_GetSpeed());
    if (FSM_GetState() == StateRun)
    {
        hFAN_SetSpeedFromTemp(temp);
    }
}

#endif
