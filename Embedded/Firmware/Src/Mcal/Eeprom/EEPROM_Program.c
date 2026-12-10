/**
 * @file      EEPROM_Program.c
 * @brief     Implementation of the ATmega128 Internal EEPROM MCAL driver.
 * @details   Implements bounded polling, atomic 4-cycle EEMWE/EEWE write sequencing,
 *            wear-leveled byte/block updates, range erase, and EE_READY interrupt
 *            support using MCAL GIE critical sections.
 * @version   1.0.1
 * @date      2026-12-10
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#include "../../Common/Config.h"
#include "../../Common/Definition.h"
#include "../../Common/MacroFunction.h"
#include "../Atmega128Register.h"
#include "../Gie/GIE_Interface.h"
#include "EEPROM_Interface.h"
#include "EEPROM_Private.h"

#if ModuleEepromEnabled == Enable

/** @brief Registered callback for EE_READY interrupt. */
static volatile EEPROM_Callback_t g_eepromReadyCallback = Null;

/* =========================================================================
 * Private Helpers
 * ========================================================================= */

/**
 * @brief Checks whether [StartAddress, StartAddress + Length) fits in 4 KB EEPROM.
 * @return uint8_t 1U if valid, 0U if out of bounds.
 */
static uint8_t EEPROM_IsRangeValid(uint16_t StartAddress, uint16_t Length)
{
    uint8_t isValid = 0U;

    if ((Length > 0U) &&
        (StartAddress < EEPROM_SIZE_BYTES) &&
        (Length <= (uint16_t)(EEPROM_SIZE_BYTES - StartAddress)))
    {
        isValid = 1U;
    }

    return isValid;
}

/**
 * @brief Polls EEWE (and SPMEN if enabled) with a bounded iteration timeout.
 */
static EEPROM_Status_t EEPROM_WaitReady(void)
{
    uint32_t timeout = EEPROM_TIMEOUT_LIMIT;

    while (GetBit(EECR_Reg, EEPROM_EEWE_BIT) != 0U)
    {
        if (timeout == 0UL)
        {
            return EEPROM_Status_Timeout;
        }
        timeout--;
    }

#if EEPROM_CHECK_SPM_READY == Enable
    timeout = EEPROM_TIMEOUT_LIMIT;
    while (GetBit(SPMCSR_Reg, EEPROM_SPMEN_BIT) != 0U)
    {
        if (timeout == 0UL)
        {
            return EEPROM_Status_Timeout;
        }
        timeout--;
    }
#endif

    return EEPROM_Status_Ok;
}

/**
 * @brief Performs the low-level EEPROM byte read assuming hardware is ready.
 */
static uint8_t EEPROM_ReadRaw(uint16_t Address)
{
    uint8_t sreg = GIE_SaveAndDisable();

    EEARH_Reg = (uint8_t)((Address >> 8U) & EEPROM_EEARH_MASK);
    EEARL_Reg = (uint8_t)(Address & 0xFFU);
    SetBit(EECR_Reg, EEPROM_EERE_BIT);

    uint8_t value = EEDR_Reg;
    GIE_Restore(sreg);

    return value;
}

/**
 * @brief Performs the low-level ATmega128 timed EEPROM write sequence.
 */
static void EEPROM_WriteRaw(uint16_t Address, uint8_t Data)
{
    uint8_t sreg = GIE_SaveAndDisable();

    EEARH_Reg = (uint8_t)((Address >> 8U) & EEPROM_EEARH_MASK);
    EEARL_Reg = (uint8_t)(Address & 0xFFU);
    EEDR_Reg  = Data;

    /* Preserve EERIE while writing EEMWE=1, EEWE=0, then EEWE=1 within 4 cycles */
    uint8_t eecrBase = (uint8_t)(EECR_Reg & (uint8_t)(1U << EEPROM_EERIE_BIT));
    EECR_Reg = (uint8_t)(eecrBase | (uint8_t)(1U << EEPROM_EEMWE_BIT));
    EECR_Reg = (uint8_t)(eecrBase | (uint8_t)(1U << EEPROM_EEMWE_BIT) | (uint8_t)(1U << EEPROM_EEWE_BIT));

    GIE_Restore(sreg);
}

/* =========================================================================
 * Public APIs
 * ========================================================================= */

EEPROM_Status_t mEEPROM_Init(void)
{
    uint8_t sreg = GIE_SaveAndDisable();
    ClearBit(EECR_Reg, EEPROM_EERIE_BIT);
    g_eepromReadyCallback = Null;
    GIE_Restore(sreg);

    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_ReadByte(uint16_t Address, uint8_t *DataPtr)
{
    if ((Address > EEPROM_MAX_ADDRESS) || (DataPtr == Null))
    {
        return EEPROM_Status_Error;
    }

    EEPROM_Status_t status = EEPROM_WaitReady();
    if (status != EEPROM_Status_Ok)
    {
        return status;
    }

    *DataPtr = EEPROM_ReadRaw(Address);
    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_WriteByte(uint16_t Address, uint8_t Data)
{
    if (Address > EEPROM_MAX_ADDRESS)
    {
        return EEPROM_Status_Error;
    }

    EEPROM_Status_t status = EEPROM_WaitReady();
    if (status != EEPROM_Status_Ok)
    {
        return status;
    }

    EEPROM_WriteRaw(Address, Data);
    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_UpdateByte(uint16_t Address, uint8_t Data)
{
    if (Address > EEPROM_MAX_ADDRESS)
    {
        return EEPROM_Status_Error;
    }

    EEPROM_Status_t status = EEPROM_WaitReady();
    if (status != EEPROM_Status_Ok)
    {
        return status;
    }

    if (EEPROM_ReadRaw(Address) == Data)
    {
        return EEPROM_Status_Ok;
    }

    EEPROM_WriteRaw(Address, Data);
    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_ReadBlock(uint16_t StartAddress, void *DestPtr, uint16_t Length)
{
    if ((DestPtr == Null) || (EEPROM_IsRangeValid(StartAddress, Length) == 0U))
    {
        return EEPROM_Status_Error;
    }

    EEPROM_Status_t status = EEPROM_WaitReady();
    if (status != EEPROM_Status_Ok)
    {
        return status;
    }

    uint8_t *pDest = (uint8_t *)DestPtr;
    for (uint16_t i = 0U; i < Length; i++)
    {
        pDest[i] = EEPROM_ReadRaw((uint16_t)(StartAddress + i));
    }

    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_WriteBlock(uint16_t StartAddress, const void *SrcPtr, uint16_t Length)
{
    if ((SrcPtr == Null) || (EEPROM_IsRangeValid(StartAddress, Length) == 0U))
    {
        return EEPROM_Status_Error;
    }

    const uint8_t *pSrc = (const uint8_t *)SrcPtr;
    for (uint16_t i = 0U; i < Length; i++)
    {
        uint16_t addr = (uint16_t)(StartAddress + i);
#if EEPROM_WEAR_LEVELING == Enable
        EEPROM_Status_t status = mEEPROM_UpdateByte(addr, pSrc[i]);
#else
        EEPROM_Status_t status = mEEPROM_WriteByte(addr, pSrc[i]);
#endif
        if (status != EEPROM_Status_Ok)
        {
            return status;
        }
    }

    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_EraseRange(uint16_t StartAddress, uint16_t Length)
{
    if (EEPROM_IsRangeValid(StartAddress, Length) == 0U)
    {
        return EEPROM_Status_Error;
    }

    for (uint16_t i = 0U; i < Length; i++)
    {
        EEPROM_Status_t status = mEEPROM_UpdateByte((uint16_t)(StartAddress + i), EEPROM_ERASED_VALUE);
        if (status != EEPROM_Status_Ok)
        {
            return status;
        }
    }

    return EEPROM_Status_Ok;
}

uint8_t mEEPROM_IsBusy(void)
{
    uint8_t isBusy = 0U;

    if (GetBit(EECR_Reg, EEPROM_EEWE_BIT) != 0U)
    {
        isBusy = 1U;
    }

    return isBusy;
}

uint16_t mEEPROM_GetSizeBytes(void)
{
    return EEPROM_SIZE_BYTES;
}

void mEEPROM_EnableReadyInterrupt(EEPROM_Callback_t CallbackPtr)
{
    uint8_t sreg = GIE_SaveAndDisable();
    g_eepromReadyCallback = CallbackPtr;
    SetBit(EECR_Reg, EEPROM_EERIE_BIT);
    GIE_Restore(sreg);
}

void mEEPROM_DisableReadyInterrupt(void)
{
    uint8_t sreg = GIE_SaveAndDisable();
    ClearBit(EECR_Reg, EEPROM_EERIE_BIT);
    g_eepromReadyCallback = Null;
    GIE_Restore(sreg);
}

/**
 * @brief Interrupt Service Routine for EEPROM Ready (EE_READY_vect).
 */
EEPROM_ISR(EEPROM_READY_VECTOR)
{
    EEPROM_Callback_t callback = g_eepromReadyCallback;
    if (callback != Null)
    {
        callback();
    }
}

#endif /* ModuleEepromEnabled == Enable */
