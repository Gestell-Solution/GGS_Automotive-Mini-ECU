/**
 * @file System_Init.h
 * @author salma mohamed (salmafouadothman@gmail.com)
 * @author roua ayman
 * @brief The API for the system init
 * @details API and enums for the system init  
 * @version 0.1
 * @date 2026-11-19  
 * @copyright Copyright (c) 2026 GESTELL
 */
#ifndef SYSTEM_INIT_H
#define SYSTEM_INIT_H

#include <stdint.h>
#include <stdbool.h>

#include"System_Config.h"
/**
 * @enum System_ResetReason_t
 * @brief rest reason
 */
typedef enum {
    /**
     * @var RESET_REASON_UNKNOWN
     * @brief reset reason unknown
     */
    RESET_REASON_UNKNOWN        = 0x00U,
    /**
     * @var RESET_REASON_POWER_ON
     * @brief power on reset
     */
    RESET_REASON_POWER_ON       = 0x01U,
    /**
     * @var RESET_REASON_EXTERNAL
     * @brief external reason
     */
    RESET_REASON_EXTERNAL       = 0x02U,
    /**
     * @var RESET_REASON_BROWNOUT
     * @brief brown out reset
     */
    RESET_REASON_BROWNOUT       = 0x04U,
    /**
     * @var RESET_REASON_WATCHDOG
     * @brief watchdog reset
     */
    RESET_REASON_WATCHDOG       = 0x08U,
    /**
     * @var RESET_REASON_JTAG 
     * @brief reset by jtag
     */
    RESET_REASON_JTAG           = 0x10U
} System_ResetReason_t;
/**
 *  @enum System_InitStatus_t
 *  @brief initializations status
 */
typedef enum {
    /**
     * @var SYS_INIT_OK
     * @brief the initializtion is ok
     */
    SYS_INIT_OK                 = 0x00U,
    /**
     * @var SYS_INIT_ERR_MCAL
     * @brief initializations MCAL
     */
    SYS_INIT_ERR_MCAL           = 0x01U,
    /**
     * @var SYS_INIT_ERR_HAL
     * @brief initializations HAL
     */
    SYS_INIT_ERR_HAL            = 0x02U,
    /**
     * @var SYS_INIT_ERR_OS
     * @brief initializations OS
     */
    SYS_INIT_ERR_OS             = 0x03U,
    /**
     * @var SYS_INIT_ERR_APP
     * @brief initializations APP
     */
    SYS_INIT_ERR_APP            = 0x04U,
    /**
     * @var SYS_INIT_ERR_TIMEOUT
     * @brief initializations TIMEOUT
     */
    SYS_INIT_ERR_TIMEOUT        = 0x05U
} System_InitStatus_t;

/**
 * @struct System_BootInfo_t
 * @brief bootinfo
 */
typedef struct {
    /**
     * @var System_ResetReason_t resetReason
     * @brief reset reason
     */
    System_ResetReason_t resetReason;
    /**
     * @var bootDuration_us
     * @brief boot duration in micro second
     */
    uint32_t             bootDuration_us;
    /**
     * @var System_InitStatus_t  initStatus
     * @brief system init
     */
    System_InitStatus_t  initStatus;
    /**
     * @var watchdogArmed
     * @brief watchdog armed true or false.
     */
    bool                 watchdogArmed;
} System_BootInfo_t;

/**
 * @fn System_Init
 * @brief initializting all the layers
 */
void System_Init(void);
/**
 * @fn System_GetResetReason
 * @brief reset reasons
 * @return System_ResetReason_t 
 */
System_ResetReason_t System_GetResetReason(void);
/**
 * @fn System_GetBootInfo
 * @brief system info
 * @return const System_BootInfo_t* 
 */
const System_BootInfo_t* System_GetBootInfo(void);

/**
 * @fn System_Init_MCAL
 * @brief init the mcal layer
 */
void System_Init_MCAL(void);
/**
 * @fn System_Init_HAL
 * @brief init the hal layer
 */
void System_Init_HAL(void);
/**
 * @fn System_Init_OS
 * @brief init the os layer
 */
void System_Init_OS(void);
/**
 * @fn System_Init_APP
 * @brief init the app layer
 */
void System_Init_APP(void);
/**
 * @fn System_PetWatchdog
 * @brief pet the watchdog 
 */
void System_PetWatchdog(void);
/**
 * @fn System_EmergencyHalt
 * @brief emegency halt
 */
void System_EmergencyHalt(System_InitStatus_t errorReason);

#endif /* SYSTEM_INIT_H */