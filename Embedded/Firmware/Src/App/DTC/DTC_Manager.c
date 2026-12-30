#include "DTC_Manager_Interface.h"
#include "../../Mcal/Eeprom/EEPROM_Interface.h"

/* Internal SRAM cache and state variables */
static DTC_Record_t dtcCache[DTC_MAX_RECORDS];
static uint8_t dtcCacheCount = 0;
static DtcCode_t currentActiveDTC = DtcNone;

/**
 * @fn void DTC_Init(void)
 * @brief Initializes the DTC Manager, validates eeprom, and loads records into RAM.
 */
void DTC_Init(void)
{
    DTC_Header_t header = {0};
    currentActiveDTC = DtcNone;

    (void)mEEPROM_Init();
    (void)mEEPROM_ReadBlock(DTC_EEPROM_BASE_ADDR, &header, (uint16_t)sizeof(DTC_Header_t));

    /* Verify Magic Byte, Schema Version, and Header Checksum */
    if ((header.magic != DTC_MAGIC_BYTE) ||
        (header.version != DTC_LAYOUT_VERSION) ||
        (header.checksum != (uint8_t)(header.magic ^ header.version)))
    {
        /* Uninitialized or corrupted EEPROM: format cleanly */
        header.magic = DTC_MAGIC_BYTE;
        header.version = DTC_LAYOUT_VERSION;
        header.checksum = (uint8_t)(header.magic ^ header.version);
        header.dtcCount = 0;

        (void)mEEPROM_WriteBlock(DTC_EEPROM_BASE_ADDR, &header, (uint16_t)sizeof(DTC_Header_t));

        /* Clear all record slots in EEPROM */
        DTC_Record_t emptyRecord = {0};
        for (uint8_t i = 0; i < DTC_MAX_RECORDS; i++)
        {
            uint16_t addr = (uint16_t)(DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t) + ((uint16_t)i * sizeof(DTC_Record_t)));
            (void)mEEPROM_WriteBlock(addr, &emptyRecord, (uint16_t)sizeof(DTC_Record_t));
        }

        dtcCacheCount = 0;
    }
    else
    {
        /* Valid storage found: Load records into RAM mirror */
        dtcCacheCount = (header.dtcCount > DTC_MAX_RECORDS) ? DTC_MAX_RECORDS : header.dtcCount;
        uint16_t recordsBaseAddr = (uint16_t)(DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t));

        if (dtcCacheCount > 0U)
        {
            (void)mEEPROM_ReadBlock(recordsBaseAddr, dtcCache, (uint16_t)(dtcCacheCount * sizeof(DTC_Record_t)));
        }

        /* Scan for previously active DTC that survived reboot */
        for (uint8_t i = 0; i < dtcCacheCount; i++)
        {
            if ((dtcCache[i].code > (uint8_t)DtcNone) &&
                (dtcCache[i].code <= (uint8_t)DtcF005Watchdog) &&
                (dtcCache[i].statusFlags & DTC_FLAG_ACTIVE) &&
                !(dtcCache[i].statusFlags & DTC_FLAG_CLEARED))
            {
                currentActiveDTC = (DtcCode_t)dtcCache[i].code;
                break;
            }
        }
    }
}
/**
 * @fn void DTC_Log(DtcCode_t code, uint32_t timestamp_s, int16_t freezeFrame)
 * @brief Logs a fault, deduplicates it, and saves it to eeprom.
 * @param code The fault code (DtcCode_t).
 * @param timestamp_s System uptime when the fault occurred.
 * @param freezeFrame Sensor value at the time of failure.
 */
void DTC_Log(DtcCode_t code, uint32_t timestamp_s, int16_t freezeFrame)
{
    if (code == DtcNone)
    {
        return;
    }

    int8_t foundIndex = -1;

    /* 1. Search for existing entry in RAM cache */
    for (uint8_t i = 0; i < dtcCacheCount; i++)
    {
        if (dtcCache[i].code == (uint8_t)code)
        {
            foundIndex = (int8_t)i;
            break;
        }
    }

    if (foundIndex >= 0)
    {
        /* Deduplicate: update occurrence counter and timestamps */
        if (dtcCache[foundIndex].occurrenceCount < 255U)
        {
            dtcCache[foundIndex].occurrenceCount++;
        }
        dtcCache[foundIndex].lastTimestamp_s = timestamp_s;
        dtcCache[foundIndex].freezeFrameData = freezeFrame;
        dtcCache[foundIndex].statusFlags |= (DTC_FLAG_ACTIVE | DTC_FLAG_MIL_REQ);
        dtcCache[foundIndex].statusFlags &= ~DTC_FLAG_CLEARED;

        /* Write updated record back to EEPROM */
        uint16_t recordAddr = (uint16_t)(DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t) +
                                         ((uint16_t)foundIndex * sizeof(DTC_Record_t)));
        (void)mEEPROM_WriteBlock(recordAddr, &dtcCache[foundIndex], (uint16_t)sizeof(DTC_Record_t));
    }
    else
    {
        /* New DTC: Allocate slot */
        uint8_t targetSlot;
        if (dtcCacheCount < DTC_MAX_RECORDS)
        {
            targetSlot = dtcCacheCount;
            dtcCacheCount++;
        }
        else
        {
            /* FIFO / Eviction: overwrite slot 0 or oldest cleared entry */
            targetSlot = 0;
            for (uint8_t i = 0; i < DTC_MAX_RECORDS; i++)
            {
                if (dtcCache[i].statusFlags & DTC_FLAG_CLEARED)
                {
                    targetSlot = i;
                    break;
                }
            }
        }

        /* Populate record */
        dtcCache[targetSlot].code = (uint8_t)code;
        dtcCache[targetSlot].timestamp_s = timestamp_s;
        dtcCache[targetSlot].lastTimestamp_s = timestamp_s;
        dtcCache[targetSlot].occurrenceCount = 1U;
        dtcCache[targetSlot].severity = (uint8_t)DTC_GetSeverity(code);
        dtcCache[targetSlot].statusFlags = (DTC_FLAG_ACTIVE | DTC_FLAG_MIL_REQ);
        dtcCache[targetSlot].freezeFrameData = freezeFrame;

        /* Commit record to EEPROM */
        uint16_t recordAddr = (uint16_t)(DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t) +
                                         ((uint16_t)targetSlot * sizeof(DTC_Record_t)));
        (void)mEEPROM_WriteBlock(recordAddr, &dtcCache[targetSlot], (uint16_t)sizeof(DTC_Record_t));

        /* Commit updated header count */
        uint16_t countAddr = (uint16_t)(DTC_EEPROM_BASE_ADDR + offsetof(DTC_Header_t, dtcCount));
        (void)mEEPROM_UpdateByte(countAddr, dtcCacheCount);
    }

    currentActiveDTC = code;
}
/**
 * @fn bool DTC_Clear(DtcCode_t code)
 * @brief Clears a specific fault from the active list.
 * @param code The fault code to clear.
 * @return true if found and cleared, false otherwise.
 */
bool DTC_Clear(DtcCode_t code)
{
    bool found = false;

    for (uint8_t i = 0; i < dtcCacheCount; i++)
    {
        if (dtcCache[i].code == (uint8_t)code)
        {
            dtcCache[i].statusFlags &= ~DTC_FLAG_ACTIVE;
            dtcCache[i].statusFlags &= ~DTC_FLAG_MIL_REQ;
            dtcCache[i].statusFlags |= DTC_FLAG_CLEARED;

            uint16_t recordAddr = (uint16_t)(DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t) +
                                             ((uint16_t)i * sizeof(DTC_Record_t)));
            (void)mEEPROM_WriteBlock(recordAddr, &dtcCache[i], (uint16_t)sizeof(DTC_Record_t));

            found = true;
            break;
        }
    }

    if (currentActiveDTC == code)
    {
        /* Re-evaluate active DTC */
        currentActiveDTC = DtcNone;
        for (uint8_t i = 0; i < dtcCacheCount; i++)
        {
            if ((dtcCache[i].statusFlags & DTC_FLAG_ACTIVE) &&
                !(dtcCache[i].statusFlags & DTC_FLAG_CLEARED))
            {
                currentActiveDTC = (DtcCode_t)dtcCache[i].code;
                break;
            }
        }
    }

    return found;
}
/**
 * @fn void DTC_ClearAll(void)
 * @brief Wipes all faults from the EEPROM and RAM cache.
 */
void DTC_ClearAll(void)
{
    DTC_Record_t emptyRecord = {0};

    for (uint8_t i = 0; i < DTC_MAX_RECORDS; i++)
    {
        uint16_t addr = (uint16_t)(DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t) + ((uint16_t)i * sizeof(DTC_Record_t)));
        (void)mEEPROM_WriteBlock(addr, &emptyRecord, (uint16_t)sizeof(DTC_Record_t));
        dtcCache[i] = emptyRecord;
    }

    dtcCacheCount = 0;
    currentActiveDTC = DtcNone;

    /* Reset Header count in EEPROM */
    uint16_t countAddr = (uint16_t)(DTC_EEPROM_BASE_ADDR + offsetof(DTC_Header_t, dtcCount));
    (void)mEEPROM_UpdateByte(countAddr, 0U);
}
/**
 * @fn void DTC_GetAll(DTC_Record_t *outList, uint8_t *outCount)
 * @brief Retrieves all stored fault records.
 * @param outList Pointer to an array to copy records into.
 * @param outCount Pointer to store the number of records copied.
 */
void DTC_GetAll(DTC_Record_t *outList, uint8_t *outCount)
{
    if ((outList != 0) && (outCount != 0))
    {
        *outCount = dtcCacheCount;
        for (uint8_t i = 0; i < dtcCacheCount; i++)
        {
            outList[i] = dtcCache[i];
        }
    }
}
/**
 * @fn uint8_t DTC_GetCount(void)
 * @brief Gets the total number of stored faults.
 * @return Number of faults in the cache.
 */
uint8_t DTC_GetCount(void)
{
    return dtcCacheCount;
}
/**
 * @fn bool DTC_IsStored(DtcCode_t code)
 * @brief Checks if a specific fault exists in the cache.
 * @param code The fault code to check.
 * @return true if stored, false otherwise.
 */
bool DTC_IsStored(DtcCode_t code)
{
    for (uint8_t i = 0; i < dtcCacheCount; i++)
    {
        if ((dtcCache[i].code == (uint8_t)code) &&
            ((dtcCache[i].statusFlags & DTC_FLAG_ACTIVE) != 0U) &&
            ((dtcCache[i].statusFlags & DTC_FLAG_CLEARED) == 0U))
        {
            return true;
        }
    }
    return false;
}
/**
 * @fn DtcCode_t DTC_GetActiveCode(void)
 * @brief Gets the currently highest-priority active fault code.
 * @return The active DtcCode_t, or DtcNone if no fault is active.
 */
DtcCode_t DTC_GetActiveCode(void)
{
    return currentActiveDTC;
}
/**
 * @fn const char* DTC_GetDescription(DtcCode_t code)
 * @brief Gets the human-readable string for a fault code.
 * @param code The fault code.
 * @return Pointer to a constant string description.
 */
const char *DTC_GetDescription(DtcCode_t code)
{
    switch (code)
    {
    case DtcF001OverTemp:
        return "ENG OVER-TEMP >90C";
    case DtcF002BatteryFault:
        return "BATT VOLT OUT-OF-RANGE";
    case DtcF003SensorError:
        return "SENSOR HARNESS DISC";
    case DtcF004CommsTimeout:
        return "COMMS LINK TIMEOUT >10S";
    case DtcF005Watchdog:
        return "WATCHDOG RESET EVENT";
    case DtcNone:
    default:
        return "NO FAULT DETECTED";
    }
}
/**
 * @fn DTC_Severity_t DTC_GetSeverity(DtcCode_t code)
 * @brief Gets the severity level for a fault code.
 * @param code The fault code.
 * @return The DTC_Severity_t level.
 */
DTC_Severity_t DTC_GetSeverity(DtcCode_t code)
{
    switch (code)
    {
    case DtcF001OverTemp:
        return DTC_SEVERITY_CRITICAL;
    case DtcF002BatteryFault:
        return DTC_SEVERITY_CRITICAL;
    case DtcF003SensorError:
        return DTC_SEVERITY_FATAL;
    case DtcF004CommsTimeout:
        return DTC_SEVERITY_WARNING;
    case DtcF005Watchdog:
        return DTC_SEVERITY_FATAL;
    case DtcNone:
    default:
        return DTC_SEVERITY_NONE;
    }
}

/**
 * @fn void DTC_LoadFromEEPROM
 * @brief Manually reloads all DTC records from EEPROM into the RAM cache.
 */
void DTC_LoadFromEEPROM(void)
{
    if (dtcCacheCount > 0U)
    {
        uint16_t recordsBaseAddr = (uint16_t)(DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t));
        (void)mEEPROM_ReadBlock(recordsBaseAddr, dtcCache, (uint16_t)(dtcCacheCount * sizeof(DTC_Record_t)));
    }
}
/**
 * @fn void DTC_SaveToEEPROM
 * @brief Manually saves the entire RAM cache back to the EEPROM.
 */
void DTC_SaveToEEPROM(void)
{
    for (uint8_t i = 0U; i < dtcCacheCount; i++)
    {
        uint16_t recordAddr = (uint16_t)(DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t) + ((uint16_t)i * sizeof(DTC_Record_t)));
        (void)mEEPROM_WriteBlock(recordAddr, &dtcCache[i], (uint16_t)sizeof(DTC_Record_t));
    }
}
