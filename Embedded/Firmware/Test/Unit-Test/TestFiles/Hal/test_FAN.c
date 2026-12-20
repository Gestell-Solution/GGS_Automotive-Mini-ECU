/**
 * @file
 *     test_FAN.c
 * @brief
 *     Host unit tests for the HAL cooling fan PWM driver (PB4 / OC0).
 * @details
 *     Unit under test: FAN_Program.c (8 public APIs). Specification:
 *     UT-HAL-004. The module existed before these tests, so they are
 *     characterization tests (CODING_STANDARD Part 4 section 12).
 *     Test doubles: mTimer0_Init_FastPWM(), mTimer0_SetDutyPercentage() and
 *     mTimer0_SetDutyCycle() are link-time fakes defined in this file
 *     (Timer0_Program.c is not linked). They record the last duty command
 *     sent toward PB4. The driver touches no register, so no register seam
 *     and no RegMock_Reset() are needed.
 *     The driver keeps its static state between tests and has no reset API,
 *     so every test that needs a known state starts its Arrange with
 *     hFAN_Init() and ends it with Spy_Timer0Reset(), so the Assert only
 *     sees what the Act sent.
 *     Deviations from the UT-HAL-004 specification:
 *     - The UT-HAL-001 harness (fake_hal_common.h, fake_mcal_timer0.h,
 *       g_timer0Spy, FakeTimer0_Reset) does not exist, and fakes of a
 *       specific module are not allowed in support or Mocks, so the Timer0
 *       spy is defined in this file.
 *     - TC-FAN-001 starts from a 0xFF sentinel, so its assert proves that
 *       hFAN_Init() really sent 0 %.
 *     - TC-FAN-003 uses 101 (first invalid value) instead of 120, and
 *       TC-FAN-015 adds 255 (type maximum).
 *     - TC-FAN-010 is split into TC-FAN-010, TC-FAN-035 and TC-FAN-036.
 *     - TC-FAN-009 has no assert in its Arrange; the FAILSAFE latch is
 *       proven by TC-FAN-008.
 *     - Test names follow test_API_Scenario_ExpectedBehaviour instead of
 *       test_Fan_Scenario.
 *     - AC-1 covers the 36 tests below instead of 10.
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
/*  Spy: kind and value of the last duty command sent to Timer0
 *       PCT  = mTimer0_SetDutyPercentage(), value in %
 *       RAW  = mTimer0_SetDutyCycle(), value is the OCR0 count
 *       NONE = no duty command since Spy_Timer0Reset()
 *  Transfer function: <= 40.0 C -> 0 %, 40.0 .. 90.0 C linear (truncated),
 *  >= 90.0 C or NaN -> 100 %. x10 API: (temp_x10 - 400) / 5 (truncated).
 *
 *  hFAN_Init
 *  [x] TC-FAN-001  Timer0 init once, last cmd PCT 0, speed 0, mode AUTO    (AC-5)
 *  [x] TC-FAN-011  After manual 75 %: speed 0, mode AUTO, last cmd PCT 0   (AC-5)
 *  [x] TC-FAN-012  In FAILSAFE: releases to AUTO, speed 0, last cmd PCT 0  (AC-2)
 *  hFAN_SetSpeed
 *  [x] TC-FAN-002  75: EOk, cmd PCT 75, speed 75, MANUAL                   (AC-5)
 *  [x] TC-FAN-013  0: EOk, cmd PCT 0, speed 0, MANUAL                      (AC-3)
 *  [x] TC-FAN-014  100: EOk, cmd PCT 100 (upper valid limit, no clamp)     (AC-3)
 *  [x] TC-FAN-003  101: ENotOk, clamped, cmd PCT 100, speed 100            (AC-3)
 *  [x] TC-FAN-015  255: ENotOk, clamped, cmd PCT 100, speed 100            (AC-3)
 *  [x] TC-FAN-016  In FAILSAFE, 50: leaves FAILSAFE -> MANUAL, speed 50    (AC-2)
 *  hFAN_SetSpeedFromTemp (each test also checks cmd PCT with that value)
 *  [x] TC-FAN-017  -40.0 C -> 0 %                                          (AC-3)
 *  [x] TC-FAN-004  35.0 C -> 0 %                                           (AC-3)
 *  [x] TC-FAN-018  40.0 C exactly -> 0 %                                   (AC-3)
 *  [x] TC-FAN-019  41.0 C -> 2 %                                           (AC-3)
 *  [x] TC-FAN-005  65.0 C -> 50 %                                          (AC-3)
 *  [x] TC-FAN-020  80.0 C -> 80 %                                          (AC-3)
 *  [x] TC-FAN-021  89.9 C -> 99 %                                          (AC-3)
 *  [x] TC-FAN-022  90.0 C exactly -> 100 %                                 (AC-3)
 *  [x] TC-FAN-006  92.0 C -> 100 %                                         (AC-3)
 *  [x] TC-FAN-023  NaN -> 100 % (safe side)                                (AC-3)
 *  [x] TC-FAN-024  In MANUAL, 65.0 C: mode returns to AUTO                 (AC-5)
 *  [x] TC-FAN-009  In FAILSAFE, 25.0 C: speed 100, FAILSAFE, cmd NONE      (AC-2)
 *  [x] TC-FAN-025  66.5 C -> within 1 % of 53 (finding F1)                 (AC-3)
 *  hFAN_SetSpeedFromTemp_x10 (each test also checks cmd PCT with that value)
 *  [x] TC-FAN-007  650 -> 50 %                                             (AC-3)
 *  [x] TC-FAN-026  400 exactly -> 0 %                                      (AC-3)
 *  [x] TC-FAN-027  401 -> 0 % (truncation)                                 (AC-3)
 *  [x] TC-FAN-028  405 -> 1 %                                              (AC-3)
 *  [x] TC-FAN-029  899 -> 99 %                                             (AC-3)
 *  [x] TC-FAN-030  900 exactly -> 100 %                                    (AC-3)
 *  [x] TC-FAN-031  INT16_MIN -> 0 %                                        (AC-3)
 *  [x] TC-FAN-032  INT16_MAX -> 100 %                                      (AC-3)
 *  [x] TC-FAN-033  In FAILSAFE, 300: speed 100, FAILSAFE, cmd NONE         (AC-2)
 *  [x] TC-FAN-034  665 -> 53 % exactly                                     (AC-3)
 *  hFAN_ForceMax
 *  [x] TC-FAN-008  From AUTO: speed 100, FAILSAFE, cmd RAW 255             (AC-2)
 *  hFAN_Stop
 *  [x] TC-FAN-010  In MANUAL 75 %: speed 0, cmd PCT 0, mode stays MANUAL   (AC-5)
 *  [x] TC-FAN-035  In FAILSAFE: speed 0, cmd PCT 0, mode stays FAILSAFE    (AC-2)
 *  [x] TC-FAN-036  Characterization: ForceMax + Stop, then 95.0 C: fan
 *                  stays at 0 %, FAILSAFE, cmd NONE (finding F2)           (AC-2)
 *
 *  AC-1 (all tests pass) and AC-4 (strict AAA) apply to every test.
 *  AC-5 (added to UT-HAL-004): every public API has at least one test;
 *  FAN_Program.c 100 % functions, line coverage >= 80 % (HAL gate).
 *  hFAN_GetSpeed() and hFAN_GetMode() are covered by the asserts above.
 *  Not provable on the host (Proteus bring-up): the PB4 waveform and the
 *  US-012 AC-5 timing of hFAN_ForceMax().
 */

/* ============================== Includes ============================== */
#include "unity.h"
#include <math.h>                 /* NAN */
#include "Definition.h"           /* Std_ReturnType, EOk, ENotOk */
#include "FAN_Interface.h"        /* hFAN_ APIs, FanMode_t */
#include "Timer0_Interface.h"     /* Lets the compiler check the Timer0 fakes */

/* ========================== ISR Entry Points ========================== */
/* None: the FAN driver defines no interrupt service routine. */

/* =========================== Test Doubles ============================= */
/**
 * @enum Spy_Timer0Cmd_t
 * @brief Kind of the last duty command the driver sent to Timer0.
 */
typedef enum
{
    T0_CMD_NONE     = 0U,   /**< No duty command since Spy_Timer0Reset()   */
    T0_CMD_DUTY_PCT = 1U,   /**< mTimer0_SetDutyPercentage(): value in %   */
    T0_CMD_DUTY_RAW = 2U    /**< mTimer0_SetDutyCycle(): OCR0 count        */
} Spy_Timer0Cmd_t;

/* Spy value after reset: never a valid percentage (0..100) */
#define SPY_VALUE_SENTINEL  (0xFFU)

static uint8_t         g_t0InitCount = 0U;                   /* Spy: mTimer0_Init_FastPWM() calls */
static Spy_Timer0Cmd_t g_t0LastCmd   = T0_CMD_NONE;          /* Spy: kind of the last duty command */
static uint8_t         g_t0LastValue = SPY_VALUE_SENTINEL;   /* Spy: its argument, % or OCR0 count */

/* Link-time fakes: replace Timer0_Program.c (same names and signatures) */
void mTimer0_Init_FastPWM(void)
{
    g_t0InitCount++;
}

void mTimer0_SetDutyPercentage(uint8_t DutyPercent)
{
    g_t0LastCmd   = T0_CMD_DUTY_PCT;
    g_t0LastValue = DutyPercent;
}

void mTimer0_SetDutyCycle(uint8_t DutyValue)
{
    g_t0LastCmd   = T0_CMD_DUTY_RAW;
    g_t0LastValue = DutyValue;
}

/* Clears the spy: no init call, no duty command, value = sentinel */
static void Spy_Timer0Reset(void)
{
    g_t0InitCount = 0U;
    g_t0LastCmd   = T0_CMD_NONE;
    g_t0LastValue = SPY_VALUE_SENTINEL;
}

/* Shared Assert: the driver reports ExpectedPct and sent the same value to
 * Timer0 as a percentage command. Each message names the failing check. */
static void Assert_DutyApplied(uint8_t ExpectedPct)
{
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(ExpectedPct, hFAN_GetSpeed(), "reported speed");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE((uint8_t)T0_CMD_DUTY_PCT, (uint8_t)g_t0LastCmd, "Timer0 command kind");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(ExpectedPct, g_t0LastValue, "Timer0 duty percent");
}

/* ========================= Fixture: setUp/tearDown ==================== */
void setUp(void)
{
    Spy_Timer0Reset();        /* No Timer0 call recorded yet */
}

void tearDown(void)
{
}

/* ============================== hFAN_Init ============================= */
/* TC-FAN-001 | AC-5 */
void test_hFAN_Init_Called_InitsTimer0OnceAndStopsFanInAutoMode(void)
{
    /* Arrange: spy reset in setUp(), last value = sentinel 0xFF */

    /* Act */
    hFAN_Init();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(1U, g_t0InitCount);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_AUTO, (uint8_t)hFAN_GetMode());
    Assert_DutyApplied(0U);
}

/* TC-FAN-011 | AC-5 */
void test_hFAN_Init_AfterManualSpeed75_ResetsToZeroPercentAuto(void)
{
    /* Arrange */
    hFAN_Init();
    (void)hFAN_SetSpeed(75U);
    Spy_Timer0Reset();

    /* Act */
    hFAN_Init();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_AUTO, (uint8_t)hFAN_GetMode());
    Assert_DutyApplied(0U);
}

/* TC-FAN-012 | AC-2 */
void test_hFAN_Init_InFailsafe_ReleasesToAutoAtZeroPercent(void)
{
    /* Arrange */
    hFAN_Init();
    hFAN_ForceMax();
    Spy_Timer0Reset();

    /* Act */
    hFAN_Init();

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_AUTO, (uint8_t)hFAN_GetMode());
    Assert_DutyApplied(0U);
}

/* ============================ hFAN_SetSpeed =========================== */
/* TC-FAN-002 | AC-5 */
void test_hFAN_SetSpeed_75Percent_AppliesManualDuty(void)
{
    /* Arrange */
    Std_ReturnType status = ENotOk;
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act */
    status = hFAN_SetSpeed(75U);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(EOk, status);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_MANUAL, (uint8_t)hFAN_GetMode());
    Assert_DutyApplied(75U);
}

/* TC-FAN-013 | AC-3 */
void test_hFAN_SetSpeed_ZeroPercent_AppliesManualStop(void)
{
    /* Arrange */
    Std_ReturnType status = ENotOk;
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act */
    status = hFAN_SetSpeed(0U);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(EOk, status);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_MANUAL, (uint8_t)hFAN_GetMode());
    Assert_DutyApplied(0U);
}

/* TC-FAN-014 | AC-3 */
void test_hFAN_SetSpeed_100Percent_AppliesWithoutClamp(void)
{
    /* Arrange */
    Std_ReturnType status = ENotOk;
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act */
    status = hFAN_SetSpeed(100U);

    /* Assert: upper valid limit, not reported as clamped */
    TEST_ASSERT_EQUAL_UINT8(EOk, status);
    Assert_DutyApplied(100U);
}

/* TC-FAN-003 | AC-3 */
void test_hFAN_SetSpeed_101Percent_ClampsTo100AndReturnsNotOk(void)
{
    /* Arrange */
    Std_ReturnType status = EOk;
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: first invalid value */
    status = hFAN_SetSpeed(101U);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(ENotOk, status);
    Assert_DutyApplied(100U);
}

/* TC-FAN-015 | AC-3 */
void test_hFAN_SetSpeed_255Percent_ClampsTo100AndReturnsNotOk(void)
{
    /* Arrange */
    Std_ReturnType status = EOk;
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: uint8_t maximum */
    status = hFAN_SetSpeed(255U);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(ENotOk, status);
    Assert_DutyApplied(100U);
}

/* TC-FAN-016 | AC-2 | Manual command leaves FAILSAFE (US-012 section 4.2) */
void test_hFAN_SetSpeed_InFailsafe_LeavesFailsafeForManual(void)
{
    /* Arrange */
    Std_ReturnType status = ENotOk;
    hFAN_Init();
    hFAN_ForceMax();
    Spy_Timer0Reset();

    /* Act */
    status = hFAN_SetSpeed(50U);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(EOk, status);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_MANUAL, (uint8_t)hFAN_GetMode());
    Assert_DutyApplied(50U);
}

/* ======================== hFAN_SetSpeedFromTemp ======================= */
/* TC-FAN-017 | AC-3 */
void test_hFAN_SetSpeedFromTemp_Minus40C_SetsZeroPercent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act */
    hFAN_SetSpeedFromTemp(-40.0f);

    /* Assert */
    Assert_DutyApplied(0U);
}

/* TC-FAN-004 | AC-3 */
void test_hFAN_SetSpeedFromTemp_ColdEngine35C_SetsZeroPercent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act */
    hFAN_SetSpeedFromTemp(35.0f);

    /* Assert */
    Assert_DutyApplied(0U);
}

/* TC-FAN-018 | AC-3 */
void test_hFAN_SetSpeedFromTemp_Exactly40C_SetsZeroPercent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: lower threshold EngineTempMin */
    hFAN_SetSpeedFromTemp(40.0f);

    /* Assert */
    Assert_DutyApplied(0U);
}

/* TC-FAN-019 | AC-3 */
void test_hFAN_SetSpeedFromTemp_41C_SetsTwoPercent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: (41 - 40) / 50 x 100 = 2 % */
    hFAN_SetSpeedFromTemp(41.0f);

    /* Assert */
    Assert_DutyApplied(2U);
}

/* TC-FAN-005 | AC-3 */
void test_hFAN_SetSpeedFromTemp_Midpoint65C_Sets50Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: (65 - 40) / 50 x 100 = 50 % */
    hFAN_SetSpeedFromTemp(65.0f);

    /* Assert */
    Assert_DutyApplied(50U);
}

/* TC-FAN-020 | AC-3 */
void test_hFAN_SetSpeedFromTemp_80C_Sets80Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: (80 - 40) / 50 x 100 = 80 % */
    hFAN_SetSpeedFromTemp(80.0f);

    /* Assert */
    Assert_DutyApplied(80U);
}

/* TC-FAN-021 | AC-3 */
void test_hFAN_SetSpeedFromTemp_89p9C_Sets99Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: just below the upper threshold, 99.8 % truncated */
    hFAN_SetSpeedFromTemp(89.9f);

    /* Assert */
    Assert_DutyApplied(99U);
}

/* TC-FAN-022 | AC-3 */
void test_hFAN_SetSpeedFromTemp_Exactly90C_Sets100Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: upper threshold EngineTempMax */
    hFAN_SetSpeedFromTemp(90.0f);

    /* Assert */
    Assert_DutyApplied(100U);
}

/* TC-FAN-006 | AC-3 */
void test_hFAN_SetSpeedFromTemp_Overheat92C_Sets100Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act */
    hFAN_SetSpeedFromTemp(92.0f);

    /* Assert */
    Assert_DutyApplied(100U);
}

/* TC-FAN-023 | AC-3 */
void test_hFAN_SetSpeedFromTemp_NaN_Sets100PercentSafeSide(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: invalid reading, every comparison with NaN is false */
    hFAN_SetSpeedFromTemp(NAN);

    /* Assert */
    Assert_DutyApplied(100U);
}

/* TC-FAN-024 | AC-5 */
void test_hFAN_SetSpeedFromTemp_InManualMode_ReturnsToAutoMode(void)
{
    /* Arrange */
    hFAN_Init();
    (void)hFAN_SetSpeed(75U);
    Spy_Timer0Reset();

    /* Act */
    hFAN_SetSpeedFromTemp(65.0f);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_AUTO, (uint8_t)hFAN_GetMode());
    Assert_DutyApplied(50U);
}

/* TC-FAN-009 | AC-2 */
void test_hFAN_SetSpeedFromTemp_InFailsafe_IgnoresColdReading(void)
{
    /* Arrange */
    hFAN_Init();
    hFAN_ForceMax();
    Spy_Timer0Reset();

    /* Act: a cold reading must not throttle the fan down */
    hFAN_SetSpeedFromTemp(25.0f);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(100U, hFAN_GetSpeed());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_FAILSAFE, (uint8_t)hFAN_GetMode());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)T0_CMD_NONE, (uint8_t)g_t0LastCmd);
}

/* TC-FAN-025 | AC-3 | AC-3 allows +-1 %. The float path gives 52 here
 * (0.53f x 100 is 52.99.. and is truncated) while the x10 API gives 53
 * (TC-FAN-034): see finding F1. Exact 52 is not asserted on purpose. */
void test_hFAN_SetSpeedFromTemp_66p5C_Within1PercentOf53(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: (66.5 - 40) / 50 x 100 = 53 % */
    hFAN_SetSpeedFromTemp(66.5f);

    /* Assert: the value sent to Timer0 is the reported speed */
    TEST_ASSERT_UINT8_WITHIN(1U, 53U, hFAN_GetSpeed());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)T0_CMD_DUTY_PCT, (uint8_t)g_t0LastCmd);
    TEST_ASSERT_EQUAL_UINT8(hFAN_GetSpeed(), g_t0LastValue);
}

/* ====================== hFAN_SetSpeedFromTemp_x10 ===================== */
/* TC-FAN-007 | AC-3 */
void test_hFAN_SetSpeedFromTemp_x10_650_Sets50Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: 65.0 C, (650 - 400) / 5 = 50 % */
    hFAN_SetSpeedFromTemp_x10(650);

    /* Assert */
    Assert_DutyApplied(50U);
}

/* TC-FAN-026 | AC-3 */
void test_hFAN_SetSpeedFromTemp_x10_Exactly400_SetsZeroPercent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: lower threshold 40.0 C */
    hFAN_SetSpeedFromTemp_x10(400);

    /* Assert */
    Assert_DutyApplied(0U);
}

/* TC-FAN-027 | AC-3 */
void test_hFAN_SetSpeedFromTemp_x10_401_TruncatesToZeroPercent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: first value inside the modulation zone, 1 / 5 = 0 */
    hFAN_SetSpeedFromTemp_x10(401);

    /* Assert */
    Assert_DutyApplied(0U);
}

/* TC-FAN-028 | AC-3 */
void test_hFAN_SetSpeedFromTemp_x10_405_SetsOnePercent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: first value that gives 1 %, 5 / 5 = 1 */
    hFAN_SetSpeedFromTemp_x10(405);

    /* Assert */
    Assert_DutyApplied(1U);
}

/* TC-FAN-029 | AC-3 */
void test_hFAN_SetSpeedFromTemp_x10_899_Sets99Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: last value inside the modulation zone, 499 / 5 = 99 */
    hFAN_SetSpeedFromTemp_x10(899);

    /* Assert */
    Assert_DutyApplied(99U);
}

/* TC-FAN-030 | AC-3 */
void test_hFAN_SetSpeedFromTemp_x10_Exactly900_Sets100Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: upper threshold 90.0 C */
    hFAN_SetSpeedFromTemp_x10(900);

    /* Assert */
    Assert_DutyApplied(100U);
}

/* TC-FAN-031 | AC-3 */
void test_hFAN_SetSpeedFromTemp_x10_Int16Min_SetsZeroPercent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: type minimum, no overflow in (temp_x10 - 400) */
    hFAN_SetSpeedFromTemp_x10(INT16_MIN);

    /* Assert */
    Assert_DutyApplied(0U);
}

/* TC-FAN-032 | AC-3 */
void test_hFAN_SetSpeedFromTemp_x10_Int16Max_Sets100Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: type maximum */
    hFAN_SetSpeedFromTemp_x10(INT16_MAX);

    /* Assert */
    Assert_DutyApplied(100U);
}

/* TC-FAN-033 | AC-2 */
void test_hFAN_SetSpeedFromTemp_x10_InFailsafe_IgnoresColdReading(void)
{
    /* Arrange */
    hFAN_Init();
    hFAN_ForceMax();
    Spy_Timer0Reset();

    /* Act: 30.0 C must not throttle the fan down */
    hFAN_SetSpeedFromTemp_x10(300);

    /* Assert */
    TEST_ASSERT_EQUAL_UINT8(100U, hFAN_GetSpeed());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_FAILSAFE, (uint8_t)hFAN_GetMode());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)T0_CMD_NONE, (uint8_t)g_t0LastCmd);
}

/* TC-FAN-034 | AC-3 | Same temperature as TC-FAN-025 (finding F1) */
void test_hFAN_SetSpeedFromTemp_x10_665_SetsExactly53Percent(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act: 66.5 C, (665 - 400) / 5 = 53 % */
    hFAN_SetSpeedFromTemp_x10(665);

    /* Assert */
    Assert_DutyApplied(53U);
}

/* ============================ hFAN_ForceMax =========================== */
/* TC-FAN-008 | AC-2 | RAW 255 instead of PCT 100 (US-012 AC-5 timing) */
void test_hFAN_ForceMax_FromAuto_LatchesFailsafeAtFullDuty(void)
{
    /* Arrange */
    hFAN_Init();
    Spy_Timer0Reset();

    /* Act */
    hFAN_ForceMax();

    /* Assert: 255 equals the sentinel, so the RAW kind proves the call */
    TEST_ASSERT_EQUAL_UINT8(100U, hFAN_GetSpeed());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_FAILSAFE, (uint8_t)hFAN_GetMode());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)T0_CMD_DUTY_RAW, (uint8_t)g_t0LastCmd);
    TEST_ASSERT_EQUAL_UINT8(255U, g_t0LastValue);
}

/* ============================== hFAN_Stop ============================= */
/* TC-FAN-010 | AC-5 */
void test_hFAN_Stop_InManual75_StopsFanAndKeepsManualMode(void)
{
    /* Arrange */
    hFAN_Init();
    (void)hFAN_SetSpeed(75U);
    Spy_Timer0Reset();

    /* Act */
    hFAN_Stop();

    /* Assert */
    Assert_DutyApplied(0U);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_MANUAL, (uint8_t)hFAN_GetMode());
}

/* TC-FAN-035 | AC-2 | Mode not changed (US-012 section 4.6) */
void test_hFAN_Stop_InFailsafe_StopsFanAndKeepsFailsafeMode(void)
{
    /* Arrange */
    hFAN_Init();
    hFAN_ForceMax();
    Spy_Timer0Reset();

    /* Act */
    hFAN_Stop();

    /* Assert */
    Assert_DutyApplied(0U);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_FAILSAFE, (uint8_t)hFAN_GetMode());
}

/* TC-FAN-036 | AC-2 | Characterization of current behaviour, see finding F2.
 * State_SAFE_MODE_OnExit() calls hFAN_Stop() to return the fan from
 * failsafe to normal mode, but FAN_Interface.h documents that hFAN_Stop()
 * keeps FAN_MODE_FAILSAFE. This test records what the driver does today;
 * update it if the FSM owner and the FAN owner change that contract. */
void test_hFAN_Stop_CharacterizationAfterForceMax_OverheatAt95CDoesNotRestartFan(void)
{
    /* Arrange: failsafe latched, then the fan stopped */
    hFAN_Init();
    hFAN_ForceMax();
    hFAN_Stop();
    Spy_Timer0Reset();

    /* Act: overheat reading */
    hFAN_SetSpeedFromTemp(95.0f);

    /* Assert: still blocked by FAILSAFE, fan stays off */
    TEST_ASSERT_EQUAL_UINT8(0U, hFAN_GetSpeed());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)FAN_MODE_FAILSAFE, (uint8_t)hFAN_GetMode());
    TEST_ASSERT_EQUAL_UINT8((uint8_t)T0_CMD_NONE, (uint8_t)g_t0LastCmd);
}

/* ============================ Test Runner ============================= */
int main(void)
{
    UNITY_BEGIN();

    /* hFAN_Init */
    RUN_TEST(test_hFAN_Init_Called_InitsTimer0OnceAndStopsFanInAutoMode);
    RUN_TEST(test_hFAN_Init_AfterManualSpeed75_ResetsToZeroPercentAuto);
    RUN_TEST(test_hFAN_Init_InFailsafe_ReleasesToAutoAtZeroPercent);

    /* hFAN_SetSpeed */
    RUN_TEST(test_hFAN_SetSpeed_75Percent_AppliesManualDuty);
    RUN_TEST(test_hFAN_SetSpeed_ZeroPercent_AppliesManualStop);
    RUN_TEST(test_hFAN_SetSpeed_100Percent_AppliesWithoutClamp);
    RUN_TEST(test_hFAN_SetSpeed_101Percent_ClampsTo100AndReturnsNotOk);
    RUN_TEST(test_hFAN_SetSpeed_255Percent_ClampsTo100AndReturnsNotOk);
    RUN_TEST(test_hFAN_SetSpeed_InFailsafe_LeavesFailsafeForManual);

    /* hFAN_SetSpeedFromTemp */
    RUN_TEST(test_hFAN_SetSpeedFromTemp_Minus40C_SetsZeroPercent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_ColdEngine35C_SetsZeroPercent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_Exactly40C_SetsZeroPercent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_41C_SetsTwoPercent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_Midpoint65C_Sets50Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_80C_Sets80Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_89p9C_Sets99Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_Exactly90C_Sets100Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_Overheat92C_Sets100Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_NaN_Sets100PercentSafeSide);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_InManualMode_ReturnsToAutoMode);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_InFailsafe_IgnoresColdReading);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_66p5C_Within1PercentOf53);

    /* hFAN_SetSpeedFromTemp_x10 */
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_650_Sets50Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_Exactly400_SetsZeroPercent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_401_TruncatesToZeroPercent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_405_SetsOnePercent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_899_Sets99Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_Exactly900_Sets100Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_Int16Min_SetsZeroPercent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_Int16Max_Sets100Percent);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_InFailsafe_IgnoresColdReading);
    RUN_TEST(test_hFAN_SetSpeedFromTemp_x10_665_SetsExactly53Percent);

    /* hFAN_ForceMax */
    RUN_TEST(test_hFAN_ForceMax_FromAuto_LatchesFailsafeAtFullDuty);

    /* hFAN_Stop */
    RUN_TEST(test_hFAN_Stop_InManual75_StopsFanAndKeepsManualMode);
    RUN_TEST(test_hFAN_Stop_InFailsafe_StopsFanAndKeepsFailsafeMode);
    RUN_TEST(test_hFAN_Stop_CharacterizationAfterForceMax_OverheatAt95CDoesNotRestartFan);

    return UNITY_END();
}
