/**
 * @file DTC_Config.h
 * @author Salma Mohamed
 * @author Roua Ayman
 * @brief Config file for DTC
 * @details Contains compile-time constants, EEPROM layout addresses, and magic bytes
 * @version 0.1
 * @date 2026-11-27
 * @copyright Copyright (c) 2026 GESTELL 
 */
#ifndef DTC_CONFIG_H
#define DTC_CONFIG_H
/**
 * @def DTC_MAGIC_BYTE
 * @brief eeprom initializations
 */
#define DTC_MAGIC_BYTE              0xA5U
/**
 * @def DTC_LAYOUT_VERSION
 * @brief Schema Evolution //what is this 
 */
#define DTC_LAYOUT_VERSION          0x01U
/**
 * @def DTC_MAX_RECORDS
 * @brief max number of stored record
 */
#define DTC_MAX_RECORDS             16U
/**
 * @def DTC_RECORD_SIZE
 * @brief a record in 1 byet
 */
#define DTC_RECORD_SIZE             14U
/**
 * @def DTC_EEPROM_BASE_ADDR
 * @brief  starting address
 */
#define DTC_EEPROM_BASE_ADDR        0x0000U


#endif