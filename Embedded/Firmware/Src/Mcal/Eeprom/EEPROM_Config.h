/**
 * @file      EEPROM_Config.h
 * @brief     Pre-compile configuration parameters for the Internal EEPROM driver.
 * @version   1.0.0
 * @date      2026-12-09
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#ifndef EEPROM_CONFIG_H
#define EEPROM_CONFIG_H

#include "../../Common/Definition.h"

/**
 * @def EEPROM_TIMEOUT_LIMIT
 * @brief Maximum polling iterations while waiting for EEWE / SPMEN to clear.
 * @note At F_CPU = 16 MHz, an ATmega128 EEPROM write cycle takes ~8.5 ms
 *       (~136,000 CPU cycles). 250,000 loop iterations guarantee > 60 ms
 *       worst-case margin so consecutive writes never time out prematurely.
 */
#define EEPROM_TIMEOUT_LIMIT        (250000UL)

/**
 * @def EEPROM_WEAR_LEVELING
 * @brief When Enable, block writes skip bytes whose stored value already matches
 *        the target data, reducing EEPROM cell wear and write latency.
 */
#define EEPROM_WEAR_LEVELING        Enable

/**
 * @def EEPROM_CHECK_SPM_READY
 * @brief When Enable, waits for SPMCSR.SPMEN to clear before starting an EEPROM
 *        write, as recommended by the ATmega128 datasheet.
 */
#define EEPROM_CHECK_SPM_READY      Enable

#endif /* EEPROM_CONFIG_H */
