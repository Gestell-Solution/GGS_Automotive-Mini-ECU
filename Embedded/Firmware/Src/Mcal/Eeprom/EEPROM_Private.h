/**
 * @file      EEPROM_Private.h
 * @brief     Private hardware definitions and types for the ATmega128 Internal EEPROM driver.
 * @details   Contains ATmega128 EEPROM size limits, EECR/SPMCSR bit positions,
 *            status enum, callback typedef, and interrupt vector definitions.
 * @version   1.0.1
 * @date      2026-12-10
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#ifndef EEPROM_PRIVATE_H
#define EEPROM_PRIVATE_H

#include <stdint.h>

/* =========================================================================
 * Hardware Capacity & Address Bounds (ATmega128: 4 KB Internal EEPROM)
 * ========================================================================= */

/** @brief Total ATmega128 internal EEPROM capacity in bytes (0x0000 .. 0x0FFF). */
#define EEPROM_SIZE_BYTES       (4096U)

/** @brief Highest valid byte address in internal EEPROM. */
#define EEPROM_MAX_ADDRESS      (0x0FFFU)

/** @brief Erased EEPROM byte value (factory/erased state). */
#define EEPROM_ERASED_VALUE     (0xFFU)

/** @brief Mask for valid bits [3:0] in EEARH (12-bit address space). */
#define EEPROM_EEARH_MASK       (0x0FU)

/* =========================================================================
 * EECR & SPMCSR Bit Positions (prefixed to avoid avr/iom128.h collisions)
 * ========================================================================= */

/** @brief EEPROM Read Enable bit in EECR (bit 0). */
#define EEPROM_EERE_BIT         (0U)

/** @brief EEPROM Write Enable bit in EECR (bit 1). */
#define EEPROM_EEWE_BIT         (1U)

/** @brief EEPROM Master Write Enable bit in EECR (bit 2). */
#define EEPROM_EEMWE_BIT        (2U)

/** @brief EEPROM Ready Interrupt Enable bit in EECR (bit 3). */
#define EEPROM_EERIE_BIT        (3U)

/** @brief Store Program Memory Enable bit in SPMCSR (bit 0). */
#define EEPROM_SPMEN_BIT        (0U)

/* =========================================================================
 * Driver Types & Enumerations
 * ========================================================================= */

/**
 * @enum EEPROM_Status_t
 * @brief Return status codes for EEPROM driver operations.
 */
typedef enum {
    EEPROM_Status_Ok      = 0,  /**< Operation completed successfully */
    EEPROM_Status_Error   = 1,  /**< Invalid address, range, or Null pointer */
    EEPROM_Status_Timeout = 2,  /**< Hardware busy wait exceeded timeout limit */
    EEPROM_Status_Busy    = 3   /**< EEPROM write currently in progress */
} EEPROM_Status_t;

/**
 * @typedef EEPROM_Callback_t
 * @brief Function pointer prototype for EEPROM Ready (EE_READY) ISR callback.
 */
typedef void (*EEPROM_Callback_t)(void);

/* =========================================================================
 * Interrupt Vector Definition (ATmega128 Vector #23 -> GCC __vector_22)
 * ========================================================================= */

/** @brief EEPROM Ready vector: datasheet vector no. 23, address 0x002C. */
#define EEPROM_READY_VECTOR     __vector_22

#ifdef TEST
#define EEPROM_ISR(Vector) \
    void Vector(void); \
    void Vector(void)
#else
#define EEPROM_ISR(Vector) \
    void Vector(void) __attribute__((signal, used)); \
    void Vector(void)
#endif

#endif /* EEPROM_PRIVATE_H */
