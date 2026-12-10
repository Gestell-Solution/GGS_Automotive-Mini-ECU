/**
 * @file      WDT_Program.c
 * @brief     Implementation of the ATmega128 Watchdog Timer MCAL driver.
 * @details   Implements datasheet-compliant timed WDT enable/disable sequences,
 *            hardware counter refresh (WDR), MCUCSR reset reason capture, and
 *            forced watchdog reset.
 * @version   1.0.1
 * @date      2026-12-10
 * @copyright Copyright (c) 2026 Gestell. All rights reserved.
 */

#include "../../Common/Config.h"
#include "../../Common/Definition.h"
#include "../../Common/MacroFunction.h"
#include "../Atmega128Register.h"
#include "../Gie/GIE_Interface.h"
#include "WDT_Interface.h"
#include "WDT_Private.h"

#if ModuleWdtEnabled == Enable

#ifdef TEST
volatile uint32_t g_wdtTestRefreshCount = 0UL;
#endif

/** @brief Nominal timeout lookup table indexed by WDP2:0 (0..7). */
static const uint16_t g_wdtTimeoutTableMs[WDT_TIMEOUT_TABLE_SIZE] = {
    16U,    /* WDT_Timeout_16ms   */
    32U,    /* WDT_Timeout_32ms   */
    65U,    /* WDT_Timeout_65ms   */
    130U,   /* WDT_Timeout_130ms  */
    260U,   /* WDT_Timeout_260ms  */
    520U,   /* WDT_Timeout_520ms  */
    1000U,  /* WDT_Timeout_1000ms */
    2048U   /* WDT_Timeout_2048ms */
};

/** @brief Cached reset source captured at startup. */
static WDT_ResetSource_t g_lastResetSource = WDT_ResetSource_Unknown;

WDT_Status_t mWDT_Init(void)
{
    return mWDT_Enable(WDT_DEFAULT_TIMEOUT);
}

WDT_Status_t mWDT_Enable(WDT_Timeout_t Timeout)
{
    if ((uint8_t)Timeout > (uint8_t)WDT_Timeout_2048ms)
    {
        return WDT_Status_Error;
    }

    uint8_t sreg = GIE_SaveAndDisable();

    WDT_HW_RESET();

    /* Timed sequence allows updating WDP2:0 safely even if WDE is already set */
    WDTCR_Reg = (uint8_t)((1U << WDT_WDCE_BIT) | (1U << WDT_WDE_BIT));
    WDTCR_Reg = (uint8_t)((1U << WDT_WDE_BIT) | ((uint8_t)Timeout & WDT_PRESCALER_MASK));

    GIE_Restore(sreg);

    return WDT_Status_Ok;
}

void mWDT_Disable(void)
{
    uint8_t sreg = GIE_SaveAndDisable();

    WDT_HW_RESET();

    /* ATmega128 datasheet: WDRF in MCUCSR overrides WDE and must be cleared first */
    ClearBit(MCUCSR_Reg, WDT_WDRF_BIT);

    /* Write logical 1 to WDCE and WDE, then clear WDTCR within 4 clock cycles */
    WDTCR_Reg = (uint8_t)((1U << WDT_WDCE_BIT) | (1U << WDT_WDE_BIT));
    WDTCR_Reg = 0x00U;

    GIE_Restore(sreg);
}

void mWDT_Refresh(void)
{
    WDT_HW_RESET();
}

uint8_t mWDT_IsEnabled(void)
{
    uint8_t isEnabled = 0U;

    if (GetBit(WDTCR_Reg, WDT_WDE_BIT) != 0U)
    {
        isEnabled = 1U;
    }

    return isEnabled;
}

uint16_t mWDT_GetTimeoutMs(void)
{
    if (mWDT_IsEnabled() == 0U)
    {
        return 0U;
    }

    uint8_t idx = (uint8_t)(WDTCR_Reg & WDT_PRESCALER_MASK);
    return g_wdtTimeoutTableMs[idx];
}

WDT_ResetSource_t mWDT_CaptureResetSource(uint8_t ClearFlags)
{
    uint8_t mcucsr = MCUCSR_Reg;

    if (ClearFlags != 0U)
    {
        MCUCSR_Reg = (uint8_t)(mcucsr & (uint8_t)(~WDT_RESET_FLAGS_MASK));
    }

    if ((mcucsr & (uint8_t)(1U << WDT_PORF_BIT)) != 0U)
    {
        g_lastResetSource = WDT_ResetSource_PowerOn;
    }
    else if ((mcucsr & (uint8_t)(1U << WDT_WDRF_BIT)) != 0U)
    {
        g_lastResetSource = WDT_ResetSource_Watchdog;
    }
    else if ((mcucsr & (uint8_t)(1U << WDT_BORF_BIT)) != 0U)
    {
        g_lastResetSource = WDT_ResetSource_BrownOut;
    }
    else if ((mcucsr & (uint8_t)(1U << WDT_EXTRF_BIT)) != 0U)
    {
        g_lastResetSource = WDT_ResetSource_External;
    }
    else if ((mcucsr & (uint8_t)(1U << WDT_JTRF_BIT)) != 0U)
    {
        g_lastResetSource = WDT_ResetSource_Jtag;
    }
    else
    {
        g_lastResetSource = WDT_ResetSource_Unknown;
    }

    return g_lastResetSource;
}

WDT_ResetSource_t mWDT_GetLastResetSource(void)
{
    return g_lastResetSource;
}

void mWDT_ForceReset(void)
{
    GIE_Disable();
    (void)mWDT_Enable(WDT_Timeout_16ms);

#ifndef TEST
    while (1)
    {
        /* Wait for hardware Watchdog reset (~16 ms) */
    }
#endif
}

#endif /* ModuleWdtEnabled == Enable */
