/**
 * @file
 *     test_EXTI.c
 * @brief
 *     Host unit tests for the MCAL EXTI driver (INT4..INT7).
 * @details
 *     Unit under test: EXTI_Program.c (10 public APIs and the INT4..INT7
 *     ISRs). Specification: UT-MCAL-006.
 *     EICRB_Reg, EIMSK_Reg, EIFR_Reg and SREG_Reg are redirected to
 *     g_fakeRegisterBank[] (RegisterMock.h). Until Atmega128Register.h has
 *     its own host-test (#ifdef TEST) branch, the test build must pass
 *     "-include RegisterSeam.h" so that EXTI_Program.c is redirected too.
 *     The ISRs are called directly as INT4_vector() .. INT7_vector()
 *     (ISR seam in EXTI_Private.h).
 *     Test doubles: GIE_Disable() is a link-time fake that counts critical
 *     sections and clears the SREG I-bit like the real driver; each line
 *     has its own callback spy.
 *     The driver keeps its static state between tests, so every test that
 *     reads an event flag, registers a callback or fires an ISR starts its
 *     Arrange with mEXTI_Init().
 * @version
 *     1.0.0
 * @author
 *     Developer: Yasseen Ahmed EL-Sayed <yasseen.ahmed2005@gmail.com>
 * @date
 *     2026-11-30
 * @copyright
 *     Copyright (c) 2026 Gestell. All rights reserved.
 */

/* ============================== Test List ============================= */
/*  EICRB bits 7..0: ISC71 ISC70 ISC61 ISC60 ISC51 ISC50 ISC41 ISC40
 *  EIMSK / EIFR bits 7..4: INT7..INT4 / INTF7..INTF4
 *  Sense field ISCn1:ISCn0: 00b low level, 10b falling, 11b rising, 01b reserved
 *  Invalid lines are tested at both edges of the valid range: 3 and 8.
 *
 *  mEXTI_Init
 *  [x] TC-EXTI-001  Unmasks INT4..INT7 only (EIMSK 0x00 -> 0xF0)           (AC-8)
 *  [x] TC-EXTI-019  Applies EXTI_Config.h: all falling (EICRB 0xAA)        (AC-8)
 *  [x] TC-EXTI-003  Flushes EIFR with 0xF0 (write 1 to clear)              (AC-8)
 *  [x] TC-EXTI-002  Clears stale Ignition and Reset event flags            (AC-8)
 *  mEXTI_EnableLine
 *  [x] TC-EXTI-004  INT4: sets EIMSK bit 4 (0x00 -> 0x10)                  (AC-8)
 *  [x] TC-EXTI-005  INT5 with INT4 enabled: keeps INT4 (0x10 -> 0x30)      (AC-8)
 *  [x] TC-EXTI-021  INT5: writes 1 only to INTF5 (EIFR 0xF0 -> 0x20)       (AC-8)
 *  [x] TC-EXTI-007  Line 3: EIMSK and EIFR untouched                       (AC-5)
 *  [x] TC-EXTI-022  Line 8: EIMSK and EIFR untouched                       (AC-5)
 *  mEXTI_DisableLine
 *  [x] TC-EXTI-006  INT4: clears bit 4 only (EIMSK 0xF0 -> 0xE0)           (AC-8)
 *  [x] TC-EXTI-008  Line 3: EIMSK 0xFF untouched                           (AC-5)
 *  [x] TC-EXTI-023  Line 8: EIMSK 0xFF untouched                           (AC-5)
 *  mEXTI_SetSenseControl
 *  [x] TC-EXTI-009  INT4 falling: EICRB[1:0] = 10b (0x00 -> 0x02)          (AC-8)
 *  [x] TC-EXTI-010  INT5 falling: EICRB[3:2] = 10b (0x00 -> 0x08)          (AC-8)
 *  [x] TC-EXTI-024  INT6 rising: EICRB[5:4] = 11b (0x00 -> 0x30)           (AC-8)
 *  [x] TC-EXTI-025  INT7 low level: clears only [7:6] (0xFF -> 0x3F)       (AC-4)
 *  [x] TC-EXTI-011  INT5 falling keeps the INT4 bits (0x03 -> 0x0B)        (AC-4)
 *  [x] TC-EXTI-027  Enabled line stays enabled (EIMSK 0xF0 -> 0xF0)        (AC-8)
 *  [x] TC-EXTI-028  Disabled line stays disabled (EIMSK 0xD0 -> 0xD0)      (AC-8)
 *  [x] TC-EXTI-029  INT5: writes 1 only to INTF5 (EIFR 0xF0 -> 0x20)       (AC-8)
 *  [x] TC-EXTI-026  Reserved mode 01b: EICRB, EIMSK, EIFR untouched        (AC-8)
 *  [x] TC-EXTI-012  Line 3: EICRB, EIMSK, EIFR untouched                   (AC-5)
 *  [x] TC-EXTI-045  Line 8: EICRB, EIMSK, EIFR untouched                   (AC-5)
 *  mEXTI_ClearPendingFlag
 *  [x] TC-EXTI-030  INT5: EIFR 0xF0 -> 0x20 ('=' not '|=')                 (AC-8)
 *  [x] TC-EXTI-031  Line 3: EIFR untouched                                 (AC-5)
 *  [x] TC-EXTI-046  Line 8: EIFR untouched                                 (AC-5)
 *  Event flags: ISRs, Get / Clear
 *  [x] TC-EXTI-013  INT4 ISR latches the Ignition flag only                (AC-2)
 *  [x] TC-EXTI-017  INT6 ISR (Proteus button) latches the Ignition flag    (AC-2)
 *  [x] TC-EXTI-015  INT5 ISR latches the Reset flag only                   (AC-2)
 *  [x] TC-EXTI-032  INT7 ISR latches the Reset flag only                   (AC-2)
 *  [x] TC-EXTI-033  Reading the Ignition flag does not clear it            (AC-3)
 *  [x] TC-EXTI-014  ClearIgnitionFlag clears the latched flag              (AC-3)
 *  [x] TC-EXTI-034  ClearIgnitionFlag keeps the Reset flag latched         (AC-3)
 *  [x] TC-EXTI-016  ClearResetFlag clears the latched flag                 (AC-3)
 *  [x] TC-EXTI-043  ClearResetFlag keeps the Ignition flag latched         (AC-3)
 *  Callbacks: mEXTI_SetCallback and ISR dispatch
 *  [x] TC-EXTI-018  INT4 ISR calls only the INT4 callback, once            (AC-6)
 *  [x] TC-EXTI-044  INT5 ISR calls only the INT5 callback, once            (AC-6)
 *  [x] TC-EXTI-035  INT6 ISR calls only the INT6 callback, once            (AC-6)
 *  [x] TC-EXTI-036  INT7 ISR calls only the INT7 callback, once            (AC-6)
 *  [x] TC-EXTI-042  Second INT4 fire: callback count 2                     (AC-6)
 *  [x] TC-EXTI-037  Callback set to Null: not called, flag still latched   (AC-6)
 *  [x] TC-EXTI-020  Init removes a registered callback                     (AC-8)
 *  [x] TC-EXTI-039  I = 1: one critical section, SREG back to 0x80         (AC-8)
 *  [x] TC-EXTI-040  I = 0: SREG stays 0x00 (interrupts not enabled)        (AC-8)
 *  [x] TC-EXTI-047  Line 3: no critical section, SREG untouched            (AC-5)
 *  [x] TC-EXTI-038  Line 8: no critical section, SREG untouched            (AC-5)
 *
 *  AC-1 (all tests pass) and AC-7 (strict AAA) apply to every test.
 *  AC-8 (added to UT-MCAL-006): every public API and ISR has at least one
 *  test; line coverage >= 90 %, function coverage 100 %.
 *  TC-EXTI-041 (INT5 ISR without callback) is dropped: it had the same
 *  Arrange, Act and Assert as TC-EXTI-015.
 *  Not provable on the host (Proteus bring-up): that EIMSK is masked while
 *  EICRB changes (order of writes), and what the silicon does with a '1'
 *  written to EIFR.
 */

/* ============================== Includes ============================== */
#include "unity.h"
#include "RegisterMock.h"
#include "Definition.h"          /* Null */
#include "Atmega128Register.h"   /* EICRB, EIMSK, EIFR, SREG, redirected into the fake bank */
#include "EXTI_Interface.h"
#include "EXTI_Private.h"        /* EXTI_Line_t, EXTI_SenseControl_t, INT4_vector .. INT7_vector */
#include "GIE_Interface.h"       /* Lets the compiler check the GIE_Disable() fake */

/* ========================== ISR Entry Points ========================== */
/* Called directly to simulate the interrupt firing (ISR seam) */
void INT4_vector(void);   /* __vector_5: PE4, Ignition (spec)          */
void INT5_vector(void);   /* __vector_6: PE5, Fault Reset (spec)       */
void INT6_vector(void);   /* __vector_7: PE6, Ignition (Proteus)       */
void INT7_vector(void);   /* __vector_8: PE7, Fault Reset (alternate)  */

/* =========================== Test Doubles ============================= */
static uint8_t g_gieDisableCount   = 0U;   /* Spy: critical-section entries */
static uint8_t g_int4CallbackCount = 0U;   /* Spy: INT4 callback executions */
static uint8_t g_int5CallbackCount = 0U;   /* Spy: INT5 callback executions */
static uint8_t g_int6CallbackCount = 0U;   /* Spy: INT6 callback executions */
static uint8_t g_int7CallbackCount = 0U;   /* Spy: INT7 callback executions */

/* Link-time fake: replaces GIE_Program.c, clears the I-bit like the real driver */
void GIE_Disable(void)
{
    g_gieDisableCount++;
    SREG_Reg &= (uint8_t)(~GIE_IBitMask);
}

static void Spy_Int4Callback(void) { g_int4CallbackCount++; }
static void Spy_Int5Callback(void) { g_int5CallbackCount++; }
static void Spy_Int6Callback(void) { g_int6CallbackCount++; }
static void Spy_Int7Callback(void) { g_int7CallbackCount++; }

/* ========================= Fixture: setUp/tearDown ==================== */
void setUp(void)
{
    RegMock_Reset();          /* Every register = 0x00 (datasheet reset value) */
    g_gieDisableCount   = 0U;
    g_int4CallbackCount = 0U;
    g_int5CallbackCount = 0U;
    g_int6CallbackCount = 0U;
    g_int7CallbackCount = 0U;
}

void tearDown(void)
{
}

/* ============================= mEXTI_Init ============================= */
/* TC-EXTI-001 | AC-8 */
void test_mEXTI_Init_AllLinesMasked_UnmasksInt4ToInt7Only(void)
{
    /* Arrange */
    EIMSK_Reg = 0x00U;

    /* Act */
    mEXTI_Init();

    /* Assert: INT0..INT3 (bits 3..0) are not touched */
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIMSK_Reg);
}

/* TC-EXTI-019 | AC-8 */
void test_mEXTI_Init_DefaultConfig_SetsAllLinesFallingEdge(void)
{
    /* Arrange: every line on low level (00b) */
    EICRB_Reg = 0x00U;

    /* Act */
    mEXTI_Init();

    /* Assert: ISCn1:ISCn0 = 10b for INT4..INT7, as set in EXTI_Config.h */
    TEST_ASSERT_EQUAL_HEX8(0xAAU, EICRB_Reg);
}

/* TC-EXTI-003 | AC-8 */
void test_mEXTI_Init_StaleHardwareFlags_WritesOneToIntf4ToIntf7(void)
{
    /* Arrange: INTF4 and INTF5 pending */
    EIFR_Reg = 0x30U;

    /* Act */
    mEXTI_Init();

    /* Assert: write 1 to clear INTF4..INTF7 */
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIFR_Reg);
}

/* TC-EXTI-002 | AC-8 */
void test_mEXTI_Init_StaleEventsLatched_ClearsBothEventFlags(void)
{
    /* Arrange: Ignition and Reset events latched before the re-init */
    mEXTI_Init();
    INT4_vector();
    INT5_vector();

    /* Act */
    mEXTI_Init();

    /* Assert */
    TEST_ASSERT_FALSE(mEXTI_GetIgnitionFlag());
    TEST_ASSERT_FALSE(mEXTI_GetResetFlag());
}

/* ========================== mEXTI_EnableLine ========================== */
/* TC-EXTI-004 | AC-8 */
void test_mEXTI_EnableLine_Int4_SetsEimskBit4(void)
{
    /* Arrange */
    EIMSK_Reg = 0x00U;

    /* Act */
    mEXTI_EnableLine((uint8_t)EXTI_Line_INT4);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0x10U, EIMSK_Reg);
}

/* TC-EXTI-005 | AC-8 */
void test_mEXTI_EnableLine_Int5WithInt4Enabled_KeepsInt4Enabled(void)
{
    /* Arrange: INT4 enabled */
    EIMSK_Reg = 0x10U;

    /* Act */
    mEXTI_EnableLine((uint8_t)EXTI_Line_INT5);

    /* Assert: INT4 and INT5 enabled */
    TEST_ASSERT_EQUAL_HEX8(0x30U, EIMSK_Reg);
}

/* TC-EXTI-021 | AC-8 */
void test_mEXTI_EnableLine_Int5_WritesOneOnlyToIntf5(void)
{
    /* Arrange: INTF4..INTF7 pending */
    EIFR_Reg = 0xF0U;

    /* Act */
    mEXTI_EnableLine((uint8_t)EXTI_Line_INT5);

    /* Assert: '=' was used, not '|=' (the other pending flags are kept) */
    TEST_ASSERT_EQUAL_HEX8(0x20U, EIFR_Reg);
}

/* TC-EXTI-007 | AC-5 */
void test_mEXTI_EnableLine_Line3BelowRange_LeavesRegistersUntouched(void)
{
    /* Arrange */
    EIMSK_Reg = 0x00U;
    EIFR_Reg  = 0xF0U;

    /* Act */
    mEXTI_EnableLine(3U);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0x00U, EIMSK_Reg);
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIFR_Reg);
}

/* TC-EXTI-022 | AC-5 */
void test_mEXTI_EnableLine_Line8AboveRange_LeavesRegistersUntouched(void)
{
    /* Arrange: a write of (uint8_t)(1U << 8) = 0x00 shows only on a non-zero EIFR */
    EIMSK_Reg = 0x00U;
    EIFR_Reg  = 0xF0U;

    /* Act */
    mEXTI_EnableLine(8U);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0x00U, EIMSK_Reg);
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIFR_Reg);
}

/* ========================= mEXTI_DisableLine ========================== */
/* TC-EXTI-006 | AC-8 */
void test_mEXTI_DisableLine_Int4_ClearsOnlyEimskBit4(void)
{
    /* Arrange: INT4..INT7 enabled */
    EIMSK_Reg = 0xF0U;

    /* Act */
    mEXTI_DisableLine((uint8_t)EXTI_Line_INT4);

    /* Assert: INT5..INT7 stay enabled */
    TEST_ASSERT_EQUAL_HEX8(0xE0U, EIMSK_Reg);
}

/* TC-EXTI-008 | AC-5 */
void test_mEXTI_DisableLine_Line3BelowRange_LeavesEimskUntouched(void)
{
    /* Arrange: every bit set, so a wrong clear of any bit shows */
    EIMSK_Reg = 0xFFU;

    /* Act */
    mEXTI_DisableLine(3U);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0xFFU, EIMSK_Reg);
}

/* TC-EXTI-023 | AC-5 | Contract only: bit 8 does not exist in the 8-bit EIMSK */
void test_mEXTI_DisableLine_Line8AboveRange_LeavesEimskUntouched(void)
{
    /* Arrange */
    EIMSK_Reg = 0xFFU;

    /* Act */
    mEXTI_DisableLine(8U);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0xFFU, EIMSK_Reg);
}

/* ======================== mEXTI_SetSenseControl ======================= */
/* TC-EXTI-009 | AC-8 */
void test_mEXTI_SetSenseControl_Int4FallingEdge_WritesIsc4xAs10b(void)
{
    /* Arrange */
    EICRB_Reg = 0x00U;

    /* Act */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT4, (uint8_t)EXTI_Sense_FallingEdge);

    /* Assert: ISC41:ISC40 (bits 1:0) = 10b */
    TEST_ASSERT_EQUAL_HEX8(0x02U, EICRB_Reg);
}

/* TC-EXTI-010 | AC-8 */
void test_mEXTI_SetSenseControl_Int5FallingEdge_WritesIsc5xAs10b(void)
{
    /* Arrange */
    EICRB_Reg = 0x00U;

    /* Act */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT5, (uint8_t)EXTI_Sense_FallingEdge);

    /* Assert: ISC51:ISC50 (bits 3:2) = 10b */
    TEST_ASSERT_EQUAL_HEX8(0x08U, EICRB_Reg);
}

/* TC-EXTI-024 | AC-8 */
void test_mEXTI_SetSenseControl_Int6RisingEdge_WritesIsc6xAs11b(void)
{
    /* Arrange */
    EICRB_Reg = 0x00U;

    /* Act */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT6, (uint8_t)EXTI_Sense_RisingEdge);

    /* Assert: ISC61:ISC60 (bits 5:4) = 11b */
    TEST_ASSERT_EQUAL_HEX8(0x30U, EICRB_Reg);
}

/* TC-EXTI-025 | AC-4 */
void test_mEXTI_SetSenseControl_Int7LowLevel_ClearsOnlyIsc7xBits(void)
{
    /* Arrange: every sense bit set */
    EICRB_Reg = 0xFFU;

    /* Act */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT7, (uint8_t)EXTI_Sense_LowLevel);

    /* Assert: ISC71:ISC70 (bits 7:6) = 00b, INT4..INT6 bits kept */
    TEST_ASSERT_EQUAL_HEX8(0x3FU, EICRB_Reg);
}

/* TC-EXTI-011 | AC-4 */
void test_mEXTI_SetSenseControl_Int5FallingEdge_KeepsInt4SenseBits(void)
{
    /* Arrange: INT4 on rising edge (11b) */
    EICRB_Reg = 0x03U;

    /* Act */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT5, (uint8_t)EXTI_Sense_FallingEdge);

    /* Assert: INT4 = 11b kept, INT5 = 10b */
    TEST_ASSERT_EQUAL_HEX8(0x0BU, EICRB_Reg);
}

/* TC-EXTI-027 | AC-8 */
void test_mEXTI_SetSenseControl_LineEnabled_KeepsLineEnabled(void)
{
    /* Arrange: INT4..INT7 enabled */
    EIMSK_Reg = 0xF0U;

    /* Act */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT5, (uint8_t)EXTI_Sense_FallingEdge);

    /* Assert: INT5 unmasked again after the change */
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIMSK_Reg);
}

/* TC-EXTI-028 | AC-8 */
void test_mEXTI_SetSenseControl_LineDisabled_KeepsLineDisabled(void)
{
    /* Arrange: INT5 disabled, INT4, INT6 and INT7 enabled */
    EIMSK_Reg = 0xD0U;

    /* Act */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT5, (uint8_t)EXTI_Sense_FallingEdge);

    /* Assert: INT5 not enabled by the change */
    TEST_ASSERT_EQUAL_HEX8(0xD0U, EIMSK_Reg);
}

/* TC-EXTI-029 | AC-8 */
void test_mEXTI_SetSenseControl_Int5_WritesOneOnlyToIntf5(void)
{
    /* Arrange: INTF4..INTF7 pending */
    EIFR_Reg = 0xF0U;

    /* Act */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT5, (uint8_t)EXTI_Sense_FallingEdge);

    /* Assert: only the flag the change may have set is cleared */
    TEST_ASSERT_EQUAL_HEX8(0x20U, EIFR_Reg);
}

/* TC-EXTI-026 | AC-8 */
void test_mEXTI_SetSenseControl_ReservedMode01b_LeavesRegistersUntouched(void)
{
    /* Arrange */
    EICRB_Reg = 0xAAU;
    EIMSK_Reg = 0xF0U;
    EIFR_Reg  = 0xF0U;

    /* Act: 0x01 is Reserved in the datasheet */
    mEXTI_SetSenseControl((uint8_t)EXTI_Line_INT4, 0x01U);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0xAAU, EICRB_Reg);
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIMSK_Reg);
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIFR_Reg);
}

/* TC-EXTI-012 | AC-5 */
void test_mEXTI_SetSenseControl_Line3BelowRange_LeavesRegistersUntouched(void)
{
    /* Arrange */
    EICRB_Reg = 0x55U;
    EIMSK_Reg = 0xF0U;
    EIFR_Reg  = 0xF0U;

    /* Act */
    mEXTI_SetSenseControl(3U, (uint8_t)EXTI_Sense_FallingEdge);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0x55U, EICRB_Reg);
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIMSK_Reg);
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIFR_Reg);
}

/* TC-EXTI-045 | AC-5 */
void test_mEXTI_SetSenseControl_Line8AboveRange_LeavesRegistersUntouched(void)
{
    /* Arrange */
    EICRB_Reg = 0x55U;
    EIMSK_Reg = 0xF0U;
    EIFR_Reg  = 0xF0U;

    /* Act */
    mEXTI_SetSenseControl(8U, (uint8_t)EXTI_Sense_FallingEdge);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0x55U, EICRB_Reg);
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIMSK_Reg);
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIFR_Reg);
}

/* ======================= mEXTI_ClearPendingFlag ======================= */
/* TC-EXTI-030 | AC-8 */
void test_mEXTI_ClearPendingFlag_Int5_WritesOneOnlyToIntf5(void)
{
    /* Arrange: INTF4..INTF7 pending */
    EIFR_Reg = 0xF0U;

    /* Act */
    mEXTI_ClearPendingFlag((uint8_t)EXTI_Line_INT5);

    /* Assert: '=' was used, not '|=' (which would clear every pending flag) */
    TEST_ASSERT_EQUAL_HEX8(0x20U, EIFR_Reg);
}

/* TC-EXTI-031 | AC-5 */
void test_mEXTI_ClearPendingFlag_Line3BelowRange_LeavesEifrUntouched(void)
{
    /* Arrange */
    EIFR_Reg = 0xF0U;

    /* Act */
    mEXTI_ClearPendingFlag(3U);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIFR_Reg);
}

/* TC-EXTI-046 | AC-5 */
void test_mEXTI_ClearPendingFlag_Line8AboveRange_LeavesEifrUntouched(void)
{
    /* Arrange: a write of (uint8_t)(1U << 8) = 0x00 shows only on a non-zero EIFR */
    EIFR_Reg = 0xF0U;

    /* Act */
    mEXTI_ClearPendingFlag(8U);

    /* Assert */
    TEST_ASSERT_EQUAL_HEX8(0xF0U, EIFR_Reg);
}

/* ==================== Event Flags: ISRs, Get / Clear ================== */
/* TC-EXTI-013 | AC-2 */
void test_Int4Isr_WhenFired_LatchesOnlyIgnitionFlag(void)
{
    /* Arrange */
    mEXTI_Init();

    /* Act */
    INT4_vector();

    /* Assert */
    TEST_ASSERT_TRUE(mEXTI_GetIgnitionFlag());
    TEST_ASSERT_FALSE(mEXTI_GetResetFlag());
}

/* TC-EXTI-017 | AC-2 */
void test_Int6Isr_WhenFired_LatchesOnlyIgnitionFlag(void)
{
    /* Arrange */
    mEXTI_Init();

    /* Act: Ignition push-button on PE6 in the Proteus schematic */
    INT6_vector();

    /* Assert */
    TEST_ASSERT_TRUE(mEXTI_GetIgnitionFlag());
    TEST_ASSERT_FALSE(mEXTI_GetResetFlag());
}

/* TC-EXTI-015 | AC-2 */
void test_Int5Isr_WhenFired_LatchesOnlyResetFlag(void)
{
    /* Arrange */
    mEXTI_Init();

    /* Act */
    INT5_vector();

    /* Assert */
    TEST_ASSERT_TRUE(mEXTI_GetResetFlag());
    TEST_ASSERT_FALSE(mEXTI_GetIgnitionFlag());
}

/* TC-EXTI-032 | AC-2 */
void test_Int7Isr_WhenFired_LatchesOnlyResetFlag(void)
{
    /* Arrange */
    mEXTI_Init();

    /* Act */
    INT7_vector();

    /* Assert */
    TEST_ASSERT_TRUE(mEXTI_GetResetFlag());
    TEST_ASSERT_FALSE(mEXTI_GetIgnitionFlag());
}

/* TC-EXTI-033 | AC-3 */
void test_mEXTI_GetIgnitionFlag_ReadTwice_StaysLatched(void)
{
    /* Arrange: event latched and already read once */
    bool isPending = false;
    mEXTI_Init();
    INT4_vector();
    (void)mEXTI_GetIgnitionFlag();

    /* Act: second read */
    isPending = mEXTI_GetIgnitionFlag();

    /* Assert: no clear on read */
    TEST_ASSERT_TRUE(isPending);
}

/* TC-EXTI-014 | AC-3 */
void test_mEXTI_ClearIgnitionFlag_FlagLatched_ClearsIt(void)
{
    /* Arrange */
    mEXTI_Init();
    INT4_vector();

    /* Act */
    mEXTI_ClearIgnitionFlag();

    /* Assert */
    TEST_ASSERT_FALSE(mEXTI_GetIgnitionFlag());
}

/* TC-EXTI-034 | AC-3 */
void test_mEXTI_ClearIgnitionFlag_BothFlagsLatched_KeepsResetFlag(void)
{
    /* Arrange */
    mEXTI_Init();
    INT4_vector();
    INT5_vector();

    /* Act */
    mEXTI_ClearIgnitionFlag();

    /* Assert */
    TEST_ASSERT_TRUE(mEXTI_GetResetFlag());
}

/* TC-EXTI-016 | AC-3 */
void test_mEXTI_ClearResetFlag_FlagLatched_ClearsIt(void)
{
    /* Arrange */
    mEXTI_Init();
    INT5_vector();

    /* Act */
    mEXTI_ClearResetFlag();

    /* Assert */
    TEST_ASSERT_FALSE(mEXTI_GetResetFlag());
}

/* TC-EXTI-043 | AC-3 */
void test_mEXTI_ClearResetFlag_BothFlagsLatched_KeepsIgnitionFlag(void)
{
    /* Arrange */
    mEXTI_Init();
    INT4_vector();
    INT5_vector();

    /* Act */
    mEXTI_ClearResetFlag();

    /* Assert */
    TEST_ASSERT_TRUE(mEXTI_GetIgnitionFlag());
}

/* ============== Callbacks: mEXTI_SetCallback, ISR Dispatch ============ */
/* TC-EXTI-018 | AC-6 */
void test_Int4Isr_AllCallbacksRegistered_CallsOnlyInt4CallbackOnce(void)
{
    /* Arrange */
    mEXTI_Init();
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT5, Spy_Int5Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT6, Spy_Int6Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT7, Spy_Int7Callback);

    /* Act */
    INT4_vector();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(1U, g_int4CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int5CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int6CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int7CallbackCount);
}

/* TC-EXTI-044 | AC-6 */
void test_Int5Isr_AllCallbacksRegistered_CallsOnlyInt5CallbackOnce(void)
{
    /* Arrange */
    mEXTI_Init();
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT5, Spy_Int5Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT6, Spy_Int6Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT7, Spy_Int7Callback);

    /* Act */
    INT5_vector();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(0U, g_int4CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(1U, g_int5CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int6CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int7CallbackCount);
}

/* TC-EXTI-035 | AC-6 */
void test_Int6Isr_AllCallbacksRegistered_CallsOnlyInt6CallbackOnce(void)
{
    /* Arrange */
    mEXTI_Init();
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT5, Spy_Int5Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT6, Spy_Int6Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT7, Spy_Int7Callback);

    /* Act */
    INT6_vector();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(0U, g_int4CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int5CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(1U, g_int6CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int7CallbackCount);
}

/* TC-EXTI-036 | AC-6 */
void test_Int7Isr_AllCallbacksRegistered_CallsOnlyInt7CallbackOnce(void)
{
    /* Arrange */
    mEXTI_Init();
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT5, Spy_Int5Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT6, Spy_Int6Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT7, Spy_Int7Callback);

    /* Act */
    INT7_vector();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(0U, g_int4CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int5CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(0U, g_int6CallbackCount);
    TEST_ASSERT_EQUAL_UINT8(1U, g_int7CallbackCount);
}

/* TC-EXTI-042 | AC-6 */
void test_Int4Isr_FiredTwice_CallsCallbackTwice(void)
{
    /* Arrange: callback registered, first interrupt already served */
    mEXTI_Init();
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);
    INT4_vector();

    /* Act: second interrupt */
    INT4_vector();

    /* Assert: the callback stays registered */
    TEST_ASSERT_EQUAL_UINT8(2U, g_int4CallbackCount);
}

/* TC-EXTI-037 | AC-6 */
void test_Int4Isr_CallbackSetToNull_LatchesFlagWithoutCall(void)
{
    /* Arrange: callback registered, then removed */
    mEXTI_Init();
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Null);

    /* Act */
    INT4_vector();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(0U, g_int4CallbackCount);
    TEST_ASSERT_TRUE(mEXTI_GetIgnitionFlag());
}

/* TC-EXTI-020 | AC-8 */
void test_Int4Isr_FiredAfterReInit_DoesNotCallRemovedCallback(void)
{
    /* Arrange: callback registered, then the driver is initialized again */
    mEXTI_Init();
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);
    mEXTI_Init();

    /* Act */
    INT4_vector();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(0U, g_int4CallbackCount);
}

/* TC-EXTI-039 | AC-8 */
void test_mEXTI_SetCallback_InterruptsEnabled_RestoresSregAfterOneCriticalSection(void)
{
    /* Arrange */
    mEXTI_Init();
    SREG_Reg = 0x80U;

    /* Act */
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);

    /* Assert: the GIE fake cleared I, the driver restored it */
    TEST_ASSERT_EQUAL_UINT8(1U, g_gieDisableCount);
    TEST_ASSERT_EQUAL_HEX8(0x80U, SREG_Reg);
}

/* TC-EXTI-040 | AC-8 */
void test_mEXTI_SetCallback_InterruptsDisabled_KeepsInterruptsDisabled(void)
{
    /* Arrange: called from inside a critical section */
    mEXTI_Init();
    SREG_Reg = 0x00U;

    /* Act */
    mEXTI_SetCallback((uint8_t)EXTI_Line_INT4, Spy_Int4Callback);

    /* Assert: I is not forced to 1 on exit */
    TEST_ASSERT_EQUAL_HEX8(0x00U, SREG_Reg);
}

/* TC-EXTI-047 | AC-5 */
void test_mEXTI_SetCallback_Line3BelowRange_EntersNoCriticalSection(void)
{
    /* Arrange */
    mEXTI_Init();
    SREG_Reg = 0x80U;

    /* Act */
    mEXTI_SetCallback(3U, Spy_Int4Callback);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(0U, g_gieDisableCount);
    TEST_ASSERT_EQUAL_HEX8(0x80U, SREG_Reg);
}

/* TC-EXTI-038 | AC-5 */
void test_mEXTI_SetCallback_Line8AboveRange_EntersNoCriticalSection(void)
{
    /* Arrange */
    mEXTI_Init();
    SREG_Reg = 0x80U;

    /* Act */
    mEXTI_SetCallback(8U, Spy_Int4Callback);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(0U, g_gieDisableCount);
    TEST_ASSERT_EQUAL_HEX8(0x80U, SREG_Reg);
}

/* ============================ Test Runner ============================= */
int main(void)
{
    UNITY_BEGIN();

    /* mEXTI_Init */
    RUN_TEST(test_mEXTI_Init_AllLinesMasked_UnmasksInt4ToInt7Only);
    RUN_TEST(test_mEXTI_Init_DefaultConfig_SetsAllLinesFallingEdge);
    RUN_TEST(test_mEXTI_Init_StaleHardwareFlags_WritesOneToIntf4ToIntf7);
    RUN_TEST(test_mEXTI_Init_StaleEventsLatched_ClearsBothEventFlags);

    /* mEXTI_EnableLine */
    RUN_TEST(test_mEXTI_EnableLine_Int4_SetsEimskBit4);
    RUN_TEST(test_mEXTI_EnableLine_Int5WithInt4Enabled_KeepsInt4Enabled);
    RUN_TEST(test_mEXTI_EnableLine_Int5_WritesOneOnlyToIntf5);
    RUN_TEST(test_mEXTI_EnableLine_Line3BelowRange_LeavesRegistersUntouched);
    RUN_TEST(test_mEXTI_EnableLine_Line8AboveRange_LeavesRegistersUntouched);

    /* mEXTI_DisableLine */
    RUN_TEST(test_mEXTI_DisableLine_Int4_ClearsOnlyEimskBit4);
    RUN_TEST(test_mEXTI_DisableLine_Line3BelowRange_LeavesEimskUntouched);
    RUN_TEST(test_mEXTI_DisableLine_Line8AboveRange_LeavesEimskUntouched);

    /* mEXTI_SetSenseControl */
    RUN_TEST(test_mEXTI_SetSenseControl_Int4FallingEdge_WritesIsc4xAs10b);
    RUN_TEST(test_mEXTI_SetSenseControl_Int5FallingEdge_WritesIsc5xAs10b);
    RUN_TEST(test_mEXTI_SetSenseControl_Int6RisingEdge_WritesIsc6xAs11b);
    RUN_TEST(test_mEXTI_SetSenseControl_Int7LowLevel_ClearsOnlyIsc7xBits);
    RUN_TEST(test_mEXTI_SetSenseControl_Int5FallingEdge_KeepsInt4SenseBits);
    RUN_TEST(test_mEXTI_SetSenseControl_LineEnabled_KeepsLineEnabled);
    RUN_TEST(test_mEXTI_SetSenseControl_LineDisabled_KeepsLineDisabled);
    RUN_TEST(test_mEXTI_SetSenseControl_Int5_WritesOneOnlyToIntf5);
    RUN_TEST(test_mEXTI_SetSenseControl_ReservedMode01b_LeavesRegistersUntouched);
    RUN_TEST(test_mEXTI_SetSenseControl_Line3BelowRange_LeavesRegistersUntouched);
    RUN_TEST(test_mEXTI_SetSenseControl_Line8AboveRange_LeavesRegistersUntouched);

    /* mEXTI_ClearPendingFlag */
    RUN_TEST(test_mEXTI_ClearPendingFlag_Int5_WritesOneOnlyToIntf5);
    RUN_TEST(test_mEXTI_ClearPendingFlag_Line3BelowRange_LeavesEifrUntouched);
    RUN_TEST(test_mEXTI_ClearPendingFlag_Line8AboveRange_LeavesEifrUntouched);

    /* Event flags: ISRs, Get / Clear */
    RUN_TEST(test_Int4Isr_WhenFired_LatchesOnlyIgnitionFlag);
    RUN_TEST(test_Int6Isr_WhenFired_LatchesOnlyIgnitionFlag);
    RUN_TEST(test_Int5Isr_WhenFired_LatchesOnlyResetFlag);
    RUN_TEST(test_Int7Isr_WhenFired_LatchesOnlyResetFlag);
    RUN_TEST(test_mEXTI_GetIgnitionFlag_ReadTwice_StaysLatched);
    RUN_TEST(test_mEXTI_ClearIgnitionFlag_FlagLatched_ClearsIt);
    RUN_TEST(test_mEXTI_ClearIgnitionFlag_BothFlagsLatched_KeepsResetFlag);
    RUN_TEST(test_mEXTI_ClearResetFlag_FlagLatched_ClearsIt);
    RUN_TEST(test_mEXTI_ClearResetFlag_BothFlagsLatched_KeepsIgnitionFlag);

    /* Callbacks: mEXTI_SetCallback, ISR dispatch */
    RUN_TEST(test_Int4Isr_AllCallbacksRegistered_CallsOnlyInt4CallbackOnce);
    RUN_TEST(test_Int5Isr_AllCallbacksRegistered_CallsOnlyInt5CallbackOnce);
    RUN_TEST(test_Int6Isr_AllCallbacksRegistered_CallsOnlyInt6CallbackOnce);
    RUN_TEST(test_Int7Isr_AllCallbacksRegistered_CallsOnlyInt7CallbackOnce);
    RUN_TEST(test_Int4Isr_FiredTwice_CallsCallbackTwice);
    RUN_TEST(test_Int4Isr_CallbackSetToNull_LatchesFlagWithoutCall);
    RUN_TEST(test_Int4Isr_FiredAfterReInit_DoesNotCallRemovedCallback);
    RUN_TEST(test_mEXTI_SetCallback_InterruptsEnabled_RestoresSregAfterOneCriticalSection);
    RUN_TEST(test_mEXTI_SetCallback_InterruptsDisabled_KeepsInterruptsDisabled);
    RUN_TEST(test_mEXTI_SetCallback_Line3BelowRange_EntersNoCriticalSection);
    RUN_TEST(test_mEXTI_SetCallback_Line8AboveRange_EntersNoCriticalSection);

    return UNITY_END();
}
