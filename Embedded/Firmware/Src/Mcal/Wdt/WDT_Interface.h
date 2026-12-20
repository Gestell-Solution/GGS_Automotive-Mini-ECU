/**
 * @file      WDT_Interface.h
 * @brief     Public API prototypes for the ATmega128 Watchdog Timer MCAL driver.
 * @details   Contains only the public function prototypes for safe enable,
 *            timed disable, watchdog refresh (pet), timeout query, reset-source
 *            capture from MCUCSR, and forced MCU reset APIs.
 * @version   1.0.1
 * @date      2026-12-10
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#ifndef WDT_INTERFACE_H
#define WDT_INTERFACE_H

#include <stdint.h>
#include "WDT_Private.h"
#include "WDT_Config.h"

/**
 * @brief Initializes and arms the Watchdog Timer with WDT_DEFAULT_TIMEOUT.
 * @return WDT_Status_t WDT_Status_Ok on success, WDT_Status_Error otherwise.
 */
WDT_Status_t mWDT_Init(void);

/**
 * @brief Arms or updates the Watchdog Timer with the requested timeout period.
 * @details Executes a WDR first and updates WDTCR atomically using the ATmega128
 *          timed sequence (WDCE + WDE) with global interrupts masked.
 * @param[in] Timeout  Desired timeout prescaler (WDT_Timeout_16ms .. WDT_Timeout_2048ms).
 * @return WDT_Status_t WDT_Status_Ok on success, WDT_Status_Error if Timeout is invalid.
 */
WDT_Status_t mWDT_Enable(WDT_Timeout_t Timeout);

/**
 * @brief Safely disables the Watchdog Timer.
 * @details Clears MCUCSR.WDRF first (required by ATmega128 datasheet so WDE can
 *          be cleared), executes WDR, then performs the 4-cycle WDCE+WDE -> 0x00
 *          disable sequence inside a critical section.
 * @note Has no effect if the WDTON fuse is programmed in hardware.
 */
void mWDT_Disable(void);

/**
 * @brief Resets (pets) the Watchdog Timer counter via the AVR WDR instruction.
 */
void mWDT_Refresh(void);

/**
 * @brief Checks whether the Watchdog Timer is currently enabled (WDTCR.WDE == 1).
 * @return uint8_t 1 if enabled, 0 if disabled.
 */
uint8_t mWDT_IsEnabled(void);

/**
 * @brief Returns the configured nominal Watchdog timeout in milliseconds.
 * @return uint16_t Nominal timeout in ms, or 0U if the Watchdog is disabled.
 */
uint16_t mWDT_GetTimeoutMs(void);

/**
 * @brief Reads and decodes the MCU reset source from MCUCSR.
 * @param[in] ClearFlags  Non-zero (1U) to clear hardware reset flags in MCUCSR
 *                        after capturing them; 0U to preserve flags.
 * @return WDT_ResetSource_t Decoded reset cause.
 */
WDT_ResetSource_t mWDT_CaptureResetSource(uint8_t ClearFlags);

/**
 * @brief Returns the most recently captured MCU reset source.
 * @return WDT_ResetSource_t Cached reset source from mWDT_CaptureResetSource().
 */
WDT_ResetSource_t mWDT_GetLastResetSource(void);

/**
 * @brief Forces an immediate hardware reset using the shortest WDT timeout (16 ms).
 * @warning Disables global interrupts and does not return.
 */
void mWDT_ForceReset(void);

#endif /* WDT_INTERFACE_H */
