/**
 * @file DTC_Manager.h
 * @author Salma Mohamed
 * @author Roua Ayman 
 * @brief  Private internal layout 
 * @details  Defins for active ,clear,pending and falg requre
 * @version 0.1
 * @date 2026-11-27
 * @copyright Copyright (c) 2026
 */
#ifndef DTC_MANAGER_H
#define DTC_MANAGER_H
/**
 * @def DTC_FLAG_ACTIVE
 * @brief Fault condition is currently asserting
 */
#define DTC_FLAG_ACTIVE             (1U << 0)
/**
 * @def DTC_FLAG_CLEARED
 * @brief Fault was cleared by a diagnostic command
 */
#define DTC_FLAG_CLEARED            (1U << 1)
/**
 * @def DTC_FLAG_MIL_REQ
 * @brief Malfunction Indicator Lamp
 */
#define DTC_FLAG_MIL_REQ            (1U << 2)
/**
 * @def DTC_FLAG_PENDING
 * @brief Fault detected but not yet matured
 */
#define DTC_FLAG_PENDING            (1U << 3)

#   endif