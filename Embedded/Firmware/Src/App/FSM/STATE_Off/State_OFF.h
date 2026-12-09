/**
 * @file      State_OFF.h
 * @brief     FSM STATE_OFF enums, control block data types, and public API.
 * @details   Defines ignition trigger sources, debounce lockout timing, control block
 *            state tracking, and lifecycle hooks for the STATE_OFF handler.
 * @version   1.0.0
 * @author    Developer: Naira Mohammed (naira.mohammed.76@gmail.com)
 * @date      2026-11-17
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#ifndef _STATE_OFF_H_
#define _STATE_OFF_H_

#include "../../../Common/Definition.h"
#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Minimum lockout time between accepted ignition requests.
 * @details Requests received within this period are rejected to prevent
 *          repeated triggers caused by button bouncing.
 * @unit Milliseconds
 * @implements AC-4 (Debounce Suppression)
 */
#define IGNITION_DEBOUNCE_LOCKOUT_MS    200U

/**
 * @brief Defines the possible sources of an ignition request.
 */
typedef enum {
    IGN_SOURCE_NONE      = 0U, /**< No trigger source / uninitialized. */
    IGN_SOURCE_BUTTON    = 1U, /**< Physical push button on INT4 (PE4). */
    IGN_SOURCE_BLUETOOTH = 2U, /**< Remote command over Bluetooth (USART0). */
    IGN_SOURCE_WIFI      = 3U  /**< Remote command over Wi-Fi (USART1). */
} IgnitionSource_t;

/**
 * @brief Stores ignition status and request tracking information.
 */
typedef struct {
    bool             ignitionState;          /**< Current ignition state flag (true when active/requested). */
    IgnitionSource_t lastTriggerSource;      /**< Source that triggered the last accepted ignition toggle. */
    uint32_t         lastToggleTimestamp_ms; /**< System uptime (ms) at the last accepted toggle. */
} IgnitionControlBlock_t;

/**
 * @fn void State_OFF_OnEntry(void)
 * @brief Initializes the ECU STATE_OFF state.
 *
 * @details Stops actuators, turns OFF the status and warning LEDs and buzzer,
 *          updates the LCD, resets ignition status, disables the ADC task,
 *          and registers ignition callbacks on INT4 and INT6.
 *
 * @return void
 */
void State_OFF_OnEntry(void);

/**
 * @fn void State_OFF_OnRun(void)
 * @brief Processes pending ignition events while in STATE_OFF.
 *
 * @details Consumes EVENT_IGNITION_ON and forwards the request to
 *          State_OFF_TriggerIgnition() with IGN_SOURCE_BUTTON.
 *
 * @implements AC-2 (Tactile Button Ignition).
 *
 * @return void
 */
void State_OFF_OnRun(void);

/**
 * @fn void State_OFF_OnExit(void)
 * @brief Cleans up STATE_OFF resources before leaving the state.
 *
 * @details Detaches the ignition callbacks from INT4 and INT6,
 *          then clears pending ignition events.
 *
 * @return void
 */
void State_OFF_OnExit(void);

/**
 * @fn Std_ReturnType State_OFF_TriggerIgnition(IgnitionSource_t source, bool startRequested)
 * @brief Validates and processes an ignition start request.
 *
 * @details Validates the request source, applies the debounce lockout,
 *          checks for active FATAL DTCs, updates the ignition control block,
 *          and requests a transition to STATE_START.
 *
 * @param[in] source         Origin of the ignition request.
 * @param[in] startRequested Indicates whether an ignition start is requested.
 *
 * @return Std_ReturnType
 * @retval EOk    Request passed the implemented checks.
 * @retval ENotOk Request was rejected.
 *
 * @implements AC-4 (Debounce Suppression).
 *
 * @note AC-5 is partially implemented: ignition is blocked when the active
 *       DTC has FATAL severity, but SAFE_MODE reset-lock enforcement is
 *       not implemented in this function.
 */
Std_ReturnType State_OFF_TriggerIgnition(IgnitionSource_t source, bool startRequested);

/**
 * @fn bool State_OFF_IsIgnitionActive(void)
 * @brief Gets the current ignition status.
 *
 * @details Returns the ignitionState value stored in the internal
 *          ignition control block.
 *
 * @return bool
 * @retval true  Ignition is active.
 * @retval false Ignition is OFF.
 */
bool State_OFF_IsIgnitionActive(void);

#endif /* _STATE_OFF_H_ */