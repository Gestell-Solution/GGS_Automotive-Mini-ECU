#ifndef DTC_MANAGER_INTERFACE_H
#define DTC_MANAGER_INTERFACE_H

#include <stdint.h>
#include <stdbool.h>

#include"../../Common/Definition.h"
#include"DTC_Config.h"
#include"DTC_Manager.h"
#include"../../Mcal/Atmega128Register.h"
#include <stddef.h>

/**
 *  @enum DTC_Severity_t
 *  @brief fault severity level
 */
typedef enum {
    /**
     * @var DTC_SEVERITY_NONE
     * @brief no severity
     */
    DTC_SEVERITY_NONE           = 0x00U,
    /**
     * @var DTC_SEVERITY_WARNING
     * @brief warning
     */
    DTC_SEVERITY_WARNING        = 0x01U,
    /**
     * @var DTC_SEVERITY_CRITICAL
     * @brief critical
     */
    DTC_SEVERITY_CRITICAL       = 0x02U,
    /**
     * @var DTC_SEVERITY_FATAL
     * @brief fatal
     */
    DTC_SEVERITY_FATAL          = 0x03U
} DTC_Severity_t;

/**
 * @struct DTC_Record_t 
 * @brief fault record in eeprom
 * @return typedef struct 
 */
typedef struct __attribute__((packed)) {
    /**
     * @var code
     * @brief standard DTC identifier
     */
    uint8_t  code;
    /**
     * @var timestamp_s
     * @brief System uptime timestamp
     */
    uint32_t timestamp_s;
    /**
     * @var lastTimestamp_s
     * @brief System uptime timestamp of the most recent reoccurrence
     */
    uint32_t lastTimestamp_s;
    /**
     * @var occurrenceCount
     * @brief Saturation counter tracking how many times the fault triggered 
     */
    uint8_t  occurrenceCount;
    /**
     * @var severity
     * @brief DTC_Severity_t
     */
    uint8_t  severity;
    /**
     * @var statusFlags
     * @brief flages from manger file
     */
    uint8_t  statusFlags;
    /**
     * @var freezeFrameData
     * @brief captured at the precise moment of failure
     */
    int16_t  freezeFrameData;
} DTC_Record_t;

/**
 * @struct DTC_Header_t
 * @brief stored at the eeprom can be found in config file
 * @return typedef struct 
 */
typedef struct __attribute__((packed)) {
    /**
     * @var magic
     * @brief Magic byte
     */
    uint8_t magic;
    /**
     * @var version
     * @brief Layout version
     */
    uint8_t version;
    /**
     * @var checksum
     * @brief xor of magic & version
     */
    uint8_t checksum;
    /**
     * @var dtcCount
     * @brief number of active dtc record
     */
    uint8_t dtcCount;
} DTC_Header_t;

/**
 * @fn void DTC_Init(void)
 * @brief Initializes the DTC Manager, validates eeprom, and loads records into RAM.
 */
void DTC_Init(void);
/**
 * @fn void DTC_Log(DtcCode_t code, uint32_t timestamp_s, int16_t freezeFrame)
 * @brief Logs a fault, deduplicates it, and saves it to eeprom.
 * @param code The fault code (DtcCode_t).
 * @param timestamp_s System uptime when the fault occurred.
 * @param freezeFrame Sensor value at the time of failure.
 */
void DTC_Log(DtcCode_t code, uint32_t timestamp_s, int16_t freezeFrame);
/**
 * @fn bool DTC_Clear(DtcCode_t code)
 * @brief Clears a specific fault from the active list.
 * @param code The fault code to clear.
 * @return true if found and cleared, false otherwise.
 */
bool DTC_Clear(DtcCode_t code);
/**
 * @fn void DTC_ClearAll(void)
 * @brief Wipes all faults from the EEPROM and RAM cache.
 */
void DTC_ClearAll(void);
/**
 * @fn void DTC_GetAll(DTC_Record_t *outList, uint8_t *outCount)
 * @brief Retrieves all stored fault records.
 * @param outList Pointer to an array to copy records into.
 * @param outCount Pointer to store the number of records copied.
 */
void DTC_GetAll(DTC_Record_t *outList, uint8_t *outCount);
/**
 * @fn uint8_t DTC_GetCount(void)
 * @brief Gets the total number of stored faults.
 * @return Number of faults in the cache.
 */
uint8_t DTC_GetCount(void);
/**
 * @fn bool DTC_IsStored(DtcCode_t code)
 * @brief Checks if a specific fault exists in the cache.
 * @param code The fault code to check.
 * @return true if stored, false otherwise.
 */
bool DTC_IsStored(DtcCode_t code);
/**
 * @fn DtcCode_t DTC_GetActiveCode(void)
 * @brief Gets the currently highest-priority active fault code.
 * @return The active DtcCode_t, or DtcNone if no fault is active.
 */
DtcCode_t DTC_GetActiveCode(void);
/**
 * @fn const char* DTC_GetDescription(DtcCode_t code)
 * @brief Gets the human-readable string for a fault code.
 * @param code The fault code.
 * @return Pointer to a constant string description.
 */
const char* DTC_GetDescription(DtcCode_t code);
/**
 * @fn DTC_Severity_t DTC_GetSeverity(DtcCode_t code)
 * @brief Gets the severity level for a fault code.
 * @param code The fault code.
 * @return The DTC_Severity_t level.
 */
DTC_Severity_t DTC_GetSeverity(DtcCode_t code);
/**
 * @fn void DTC_LoadFromEEPROM
 * @brief Manually reloads all DTC records from EEPROM into the RAM cache.
 */
void DTC_LoadFromEEPROM(void);
/**
 * @fn void DTC_SaveToEEPROM
 * @brief Manually saves the entire RAM cache back to the EEPROM.
 */
void DTC_SaveToEEPROM(void);
/**
 * @fn void DTC_DumpAll
 * @brief Prints all stored DTCs to a debug interface (e.g., UART).
 */
void DTC_DumpAll(void);
/**
 * @fn uint8_t EEPROM_ReadByte(uint16_t address)
 * @brief Reads a single byte from the ATmega128 EEPROM.
 * @param address The 16-bit EEPROM address.
 * @return The byte read from EEPROM.
 */
uint8_t EEPROM_ReadByte(uint16_t address);
/**
 * @fn void EEPROM_WriteByte(uint16_t address, uint8_t data)
 * @brief Writes a single byte to the ATmega128 EEPROM.
 * @param address The 16-bit EEPROM address.
 * @param data The byte to write.
 */
void EEPROM_WriteByte(uint16_t address, uint8_t data);
/**
 * @fn void EEPROM_ReadBlock(uint16_t address, void *dest, uint16_t length)
 * @brief Reads a block of data from EEPROM into a RAM buffer.
 * @param address The starting EEPROM address.
 * @param dest Pointer to the destination RAM array.
 * @param length Number of bytes to read.
 */
void EEPROM_ReadBlock(uint16_t address, void *dest, uint16_t length);
/**
 * @fn void EEPROM_WriteBlock(uint16_t address, const void *src, uint16_t length)
 * @brief Writes a block of data from RAM into EEPROM.
 * @param address The starting EEPROM address.
 * @param src Pointer to the source RAM array.
 * @param length Number of bytes to write.
 */
void EEPROM_WriteBlock(uint16_t address, const void *src, uint16_t length);

#endif /* DTC_MANAGER_INTERFACE_H */
