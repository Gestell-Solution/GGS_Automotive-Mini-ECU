/**
 * @file      EEPROM_Interface.h
 * @brief     Public API prototypes for the ATmega128 Internal EEPROM MCAL driver.
 * @details   Contains only the public function prototypes for byte, block,
 *            wear-leveled update, range erase, and EE_READY interrupt control.
 * @version   1.0.1
 * @date      2026-12-10
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#ifndef EEPROM_INTERFACE_H
#define EEPROM_INTERFACE_H

#include <stdint.h>
#include "EEPROM_Private.h"
#include "EEPROM_Config.h"

/**
 * @brief Initializes the EEPROM peripheral into a known idle state.
 * @details Disables the EEPROM Ready interrupt (EERIE) and clears any registered
 *          callback without modifying stored EEPROM contents.
 * @return EEPROM_Status_t EEPROM_Status_Ok on success.
 */
EEPROM_Status_t mEEPROM_Init(void);

/**
 * @brief Reads a single byte from the ATmega128 internal EEPROM.
 * @param[in]  Address  Byte address (0x0000 .. 0x0FFF).
 * @param[out] DataPtr  Destination pointer to receive the read byte.
 * @return EEPROM_Status_t EEPROM_Status_Ok, EEPROM_Status_Error, or EEPROM_Status_Timeout.
 */
EEPROM_Status_t mEEPROM_ReadByte(uint16_t Address, uint8_t *DataPtr);

/**
 * @brief Writes a single byte unconditionally to the internal EEPROM.
 * @param[in] Address  Byte address (0x0000 .. 0x0FFF).
 * @param[in] Data     Byte value to program.
 * @return EEPROM_Status_t EEPROM_Status_Ok, EEPROM_Status_Error, or EEPROM_Status_Timeout.
 */
EEPROM_Status_t mEEPROM_WriteByte(uint16_t Address, uint8_t Data);

/**
 * @brief Writes a byte only if the current EEPROM value differs (wear-leveling).
 * @param[in] Address  Byte address (0x0000 .. 0x0FFF).
 * @param[in] Data     Desired byte value.
 * @return EEPROM_Status_t EEPROM_Status_Ok, EEPROM_Status_Error, or EEPROM_Status_Timeout.
 */
EEPROM_Status_t mEEPROM_UpdateByte(uint16_t Address, uint8_t Data);

/**
 * @brief Reads a contiguous block of bytes from internal EEPROM into RAM.
 * @param[in]  StartAddress  Starting byte address (0x0000 .. 0x0FFF).
 * @param[out] DestPtr       Destination RAM buffer.
 * @param[in]  Length        Number of bytes to read (> 0 and within 4 KB bounds).
 * @return EEPROM_Status_t EEPROM_Status_Ok, EEPROM_Status_Error, or EEPROM_Status_Timeout.
 */
EEPROM_Status_t mEEPROM_ReadBlock(uint16_t StartAddress, void *DestPtr, uint16_t Length);

/**
 * @brief Writes a contiguous block of bytes from RAM into internal EEPROM.
 * @details Uses wear-leveling when EEPROM_WEAR_LEVELING is Enable.
 * @param[in] StartAddress  Starting byte address (0x0000 .. 0x0FFF).
 * @param[in] SrcPtr        Source RAM buffer.
 * @param[in] Length        Number of bytes to write (> 0 and within 4 KB bounds).
 * @return EEPROM_Status_t EEPROM_Status_Ok, EEPROM_Status_Error, or EEPROM_Status_Timeout.
 */
EEPROM_Status_t mEEPROM_WriteBlock(uint16_t StartAddress, const void *SrcPtr, uint16_t Length);

/**
 * @brief Erases a contiguous EEPROM address range to 0xFF (wear-leveled).
 * @param[in] StartAddress  Starting byte address (0x0000 .. 0x0FFF).
 * @param[in] Length        Number of bytes to erase (> 0 and within 4 KB bounds).
 * @return EEPROM_Status_t EEPROM_Status_Ok, EEPROM_Status_Error, or EEPROM_Status_Timeout.
 */
EEPROM_Status_t mEEPROM_EraseRange(uint16_t StartAddress, uint16_t Length);

/**
 * @brief Checks non-blockingly whether an EEPROM write cycle is currently active.
 * @return uint8_t 1 if EEWE is set (write in progress), 0 if idle.
 */
uint8_t mEEPROM_IsBusy(void);

/**
 * @brief Returns the total capacity of the ATmega128 internal EEPROM in bytes.
 * @return uint16_t 4096 bytes.
 */
uint16_t mEEPROM_GetSizeBytes(void);

/**
 * @brief Enables the EEPROM Ready interrupt and registers an ISR callback.
 * @param[in] CallbackPtr  Callback function invoked when EEPROM becomes ready.
 */
void mEEPROM_EnableReadyInterrupt(EEPROM_Callback_t CallbackPtr);

/**
 * @brief Disables the EEPROM Ready interrupt and clears the registered callback.
 */
void mEEPROM_DisableReadyInterrupt(void);

#endif /* EEPROM_INTERFACE_H */
