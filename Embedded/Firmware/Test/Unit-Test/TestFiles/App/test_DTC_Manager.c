/**
 * @file    test_DTC_Manager.c
 * @brief   Host unit tests for DTC_Manager (EEPROM persistence, clear, re-log).
 */

#include <string.h>
#include "unity.h"
#include "App/DTC/DTC_Manager_Interface.h"
#include "Mcal/Eeprom/EEPROM_Interface.h"

/* =========================================================================
 * Fake 4 KB Internal EEPROM Backing Store
 * ========================================================================= */
static uint8_t s_fakeEeprom[4096];

EEPROM_Status_t mEEPROM_Init(void)
{
    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_ReadBlock(uint16_t StartAddress, void *DestPtr, uint16_t Length)
{
    if ((DestPtr == NULL) || ((uint32_t)StartAddress + Length > sizeof(s_fakeEeprom)))
    {
        return EEPROM_Status_Error;
    }
    memcpy(DestPtr, &s_fakeEeprom[StartAddress], Length);
    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_WriteBlock(uint16_t StartAddress, const void *SrcPtr, uint16_t Length)
{
    if ((SrcPtr == NULL) || ((uint32_t)StartAddress + Length > sizeof(s_fakeEeprom)))
    {
        return EEPROM_Status_Error;
    }
    memcpy(&s_fakeEeprom[StartAddress], SrcPtr, Length);
    return EEPROM_Status_Ok;
}

EEPROM_Status_t mEEPROM_UpdateByte(uint16_t Address, uint8_t Data)
{
    if (Address >= sizeof(s_fakeEeprom))
    {
        return EEPROM_Status_Error;
    }
    s_fakeEeprom[Address] = Data;
    return EEPROM_Status_Ok;
}

void setUp(void)
{
    memset(s_fakeEeprom, 0xFF, sizeof(s_fakeEeprom));
    DTC_Init();
}

void tearDown(void)
{
}

void test_DTC_Init_FreshEeprom_FormatsHeaderAndZeroesCount(void)
{
    DTC_Header_t hdr;
    memcpy(&hdr, &s_fakeEeprom[DTC_EEPROM_BASE_ADDR], sizeof(hdr));

    TEST_ASSERT_EQUAL_UINT8(DTC_MAGIC_BYTE, hdr.magic);
    TEST_ASSERT_EQUAL_UINT8(DTC_LAYOUT_VERSION, hdr.version);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(DTC_MAGIC_BYTE ^ DTC_LAYOUT_VERSION), hdr.checksum);
    TEST_ASSERT_EQUAL_UINT8(0U, hdr.dtcCount);
    TEST_ASSERT_EQUAL(DtcNone, DTC_GetActiveCode());
}

void test_DTC_Log_PersistsAcrossRebootUntilCleared(void)
{
    DTC_Log(DtcF001OverTemp, 12U, 920);
    TEST_ASSERT_EQUAL(DtcF001OverTemp, DTC_GetActiveCode());
    TEST_ASSERT_TRUE(DTC_IsStored(DtcF001OverTemp));

    /* Simulate MCU hardware reset (RAM wiped, EEPROM preserved) */
    DTC_Init();

    TEST_ASSERT_EQUAL(DtcF001OverTemp, DTC_GetActiveCode());
    TEST_ASSERT_TRUE(DTC_IsStored(DtcF001OverTemp));
}

void test_DTC_Clear_PersistsClearedStateAcrossReboot(void)
{
    DTC_Log(DtcF001OverTemp, 20U, 930);
    TEST_ASSERT_TRUE(DTC_Clear(DtcF001OverTemp));
    TEST_ASSERT_EQUAL(DtcNone, DTC_GetActiveCode());
    TEST_ASSERT_FALSE(DTC_IsStored(DtcF001OverTemp));

    /* Simulate reboot after clearing */
    DTC_Init();

    TEST_ASSERT_EQUAL(DtcNone, DTC_GetActiveCode());
    TEST_ASSERT_FALSE(DTC_IsStored(DtcF001OverTemp));
}

void test_DTC_Log_SameFaultAfterClear_ReActivatesAndPersists(void)
{
    DTC_Record_t list[DTC_MAX_RECORDS];
    uint8_t count = 0U;

    DTC_Log(DtcF002BatteryFault, 10U, 9500);
    TEST_ASSERT_TRUE(DTC_Clear(DtcF002BatteryFault));

    /* Re-occur in same lifetime */
    DTC_Log(DtcF002BatteryFault, 55U, 17200);

    TEST_ASSERT_EQUAL(DtcF002BatteryFault, DTC_GetActiveCode());
    TEST_ASSERT_TRUE(DTC_IsStored(DtcF002BatteryFault));

    DTC_GetAll(list, &count);
    TEST_ASSERT_EQUAL_UINT8(1U, count);
    TEST_ASSERT_EQUAL_UINT8(2U, list[0].occurrenceCount);

    /* Survives reboot */
    DTC_Init();
    TEST_ASSERT_EQUAL(DtcF002BatteryFault, DTC_GetActiveCode());
}

void test_DTC_Init_CorruptedCodeInEeprom_IsIgnored(void)
{
    DTC_Log(DtcF001OverTemp, 5U, 910);
    /* Corrupt the stored DTC code byte to out-of-range value */
    s_fakeEeprom[DTC_EEPROM_BASE_ADDR + sizeof(DTC_Header_t)] = 99U;

    DTC_Init();

    TEST_ASSERT_EQUAL(DtcNone, DTC_GetActiveCode());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_DTC_Init_FreshEeprom_FormatsHeaderAndZeroesCount);
    RUN_TEST(test_DTC_Log_PersistsAcrossRebootUntilCleared);
    RUN_TEST(test_DTC_Clear_PersistsClearedStateAcrossReboot);
    RUN_TEST(test_DTC_Log_SameFaultAfterClear_ReActivatesAndPersists);
    RUN_TEST(test_DTC_Init_CorruptedCodeInEeprom_IsIgnored);
    return UNITY_END();
}
