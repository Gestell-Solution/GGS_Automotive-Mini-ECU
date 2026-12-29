/**
 * @file      WDT_Private.h
 * @brief     Private hardware definitions and types for the ATmega128 Watchdog Timer driver.
 * @details   Contains WDTCR and MCUCSR bit positions, prescaler masks,
 *            driver enums, and low-level WDR instruction wrapper.
 * @version   1.0.1
 * @date      2026-12-10
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#ifndef WDT_PRIVATE_H
#define WDT_PRIVATE_H

#include <stdint.h>

/* =========================================================================
 * WDTCR Bit Positions (prefixed to avoid avr/iom128.h collisions)
 * ========================================================================= */

/** @brief Watchdog Timer Prescaler bit 0 in WDTCR (bit 0). */
#define WDT_WDP0_BIT            (0U)

/** @brief Watchdog Timer Prescaler bit 1 in WDTCR (bit 1). */
#define WDT_WDP1_BIT            (1U)

/** @brief Watchdog Timer Prescaler bit 2 in WDTCR (bit 2). */
#define WDT_WDP2_BIT            (2U)

/** @brief Watchdog Enable bit in WDTCR (bit 3). */
#define WDT_WDE_BIT             (3U)

/** @brief Watchdog Change Enable bit in WDTCR (bit 4). */
#define WDT_WDCE_BIT            (4U)

/** @brief Bit mask covering WDP2:0 prescaler bits. */
#define WDT_PRESCALER_MASK      (0x07U)

/* =========================================================================
 * MCUCSR Reset Flag Bit Positions
 * ========================================================================= */

/** @brief Power-on Reset Flag in MCUCSR (bit 0). */
#define WDT_PORF_BIT            (0U)

/** @brief External Reset Flag in MCUCSR (bit 1). */
#define WDT_EXTRF_BIT           (1U)

/** @brief Brown-out Reset Flag in MCUCSR (bit 2). */
#define WDT_BORF_BIT            (2U)

/** @brief Watchdog Reset Flag in MCUCSR (bit 3). */
#define WDT_WDRF_BIT            (3U)

/** @brief JTAG Reset Flag in MCUCSR (bit 4). */
#define WDT_JTRF_BIT            (4U)

/** @brief Mask covering all ATmega128 reset status flags in MCUCSR. */
#define WDT_RESET_FLAGS_MASK    (0x1FU)

/** @brief Number of valid WDP2:0 timeout entries. */
#define WDT_TIMEOUT_TABLE_SIZE  (8U)

/* =========================================================================
 * Driver Enumerations
 * ========================================================================= */

/**
 * @enum WDT_Timeout_t
 * @brief ATmega128 Watchdog Timer prescaler selections (WDTCR bits WDP2:0).
 * @note Nominal timeouts are typical values at VCC = 5.0V per ATmega128 datasheet.
 */
typedef enum {
    WDT_Timeout_16ms   = 0,  /**< 16K cycles   (~16.3 ms @ 5V) */
    WDT_Timeout_32ms   = 1,  /**< 32K cycles   (~32.5 ms @ 5V) */
    WDT_Timeout_65ms   = 2,  /**< 64K cycles   (~65 ms @ 5V)   */
    WDT_Timeout_130ms  = 3,  /**< 128K cycles  (~130 ms @ 5V)  */
    WDT_Timeout_260ms  = 4,  /**< 256K cycles  (~260 ms @ 5V)  */
    WDT_Timeout_520ms  = 5,  /**< 512K cycles  (~520 ms @ 5V)  */
    WDT_Timeout_1000ms = 6,  /**< 1024K cycles (~1000 ms @ 5V) */
    WDT_Timeout_2048ms = 7   /**< 2048K cycles (~2100 ms @ 5V) */
} WDT_Timeout_t;

/**
 * @enum WDT_Status_t
 * @brief Return status codes for Watchdog Timer driver APIs.
 */
typedef enum {
    WDT_Status_Ok    = 0,  /**< Operation completed successfully */
    WDT_Status_Error = 1   /**< Invalid timeout configuration */
} WDT_Status_t;

/**
 * @enum WDT_ResetSource_t
 * @brief Decoded hardware reset source captured from MCUCSR.
 */
typedef enum {
    WDT_ResetSource_Unknown  = 0x00U,
    WDT_ResetSource_PowerOn  = 0x01U,
    WDT_ResetSource_External = 0x02U,
    WDT_ResetSource_BrownOut = 0x04U,
    WDT_ResetSource_Watchdog = 0x08U,
    WDT_ResetSource_Jtag     = 0x10U
} WDT_ResetSource_t;

/* =========================================================================
 * Hardware Watchdog Reset Instruction Seam
 * ========================================================================= */

#ifdef TEST
extern volatile uint32_t g_wdtTestRefreshCount;
#define WDT_HW_RESET()  do { g_wdtTestRefreshCount++; } while (0)
#else
#define WDT_HW_RESET()  __asm__ __volatile__ ("wdr" ::: "memory")
#endif

#endif /* WDT_PRIVATE_H */
