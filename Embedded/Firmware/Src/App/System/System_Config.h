/**
 * @file System_Config.h
 * @author salma mohamed (salmafouadothman@gmail.com)
 * @author roua ayman
 * @brief The config file
 * @details The file contain timeout boot and watchdog time out 
 * @version 0.1
 * @date 2026-11-19  
 * @copyright Copyright (c) 2026 GESTELL
 */
#ifndef SYSTEM_CONFIG_H
#define SYSTEM_CONFIG_H
/**
 * @def BOOT_TIMEOUT_MS
 * @brief boot timeout
 */
#define BOOT_TIMEOUT_MS             500U
/**
 * @def WATCHDOG_TIMEOUT_2S
 * @brief watchdog timeout
 */
#define WATCHDOG_TIMEOUT_2S         0x07U

#endif