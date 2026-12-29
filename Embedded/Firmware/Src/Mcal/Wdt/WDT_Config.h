/**
 * @file      WDT_Config.h
 * @brief     Pre-compile configuration parameters for the Watchdog Timer driver.
 * @version   1.0.0
 * @date      2026-12-09
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#ifndef WDT_CONFIG_H
#define WDT_CONFIG_H

/**
 * @def WDT_DEFAULT_TIMEOUT
 * @brief Default Watchdog timeout applied by mWDT_Init().
 * @note Matches the 2048 ms supervision window configured by System_Init_OS().
 */
#define WDT_DEFAULT_TIMEOUT     WDT_Timeout_2048ms

#endif /* WDT_CONFIG_H */
