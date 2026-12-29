/**
 * @file System.Init.c
 * @author salma mohamed (salmafouadothman@gmail.com)
 * @author roua ayman
 * @brief The implemintation for the system init
 * @details We run every layer and system we have here like mcal ,hal,app, os
 * @version 0.1
 * @date 2026-11-19
 * @copyright Copyright (c) 2026 GESTELL
 */
#include "System_Init.h"
#include "../../Mcal/Dio/DIO_Interface.h"
#include "../../Mcal/Adc/ADC_Interface.h"
#include "../../Mcal/Timer0/Timer0_Interface.h"
#include "../../Mcal/Timer2/TIMER2_interface.h"
#include "../../Mcal/Usart0/Usart0_Interface.h"
#include "../../Mcal/Exti/EXTI_Interface.h"
#include "../../Mcal/Gie/GIE_Interface.h"
#include "../../Mcal/Eeprom/EEPROM_Interface.h"
#include "../../Mcal/Wdt/WDT_Interface.h"
#include "../../Hal/Actuators/Buzzer/Buzzer_Interface.h"
#include "../../Hal/Actuators/Fan/FAN_Interface.h"
#include "../../Hal/Actuators/Led/LED_Interface.h"
#include "../../Hal/Lcd/Lcd_Interface.h"
#include "../../Hal/Sensors/Batt/BATT_Interface.h"
#include "../../Hal/Sensors/LM35/LM35_Interface.h"
#include "../FSM/STATE_Off/State_OFF.h"
#include "../FSM/CORE/FSM_Interface.h"
#include "../DTC/DTC_Manager_Interface.h"
#include "../UI/LCD_Cockpit.h"
#include "../../OS/Schedular/Scheduler_Interface.h"
#include "../../OS/RingBuffer/RingBuffer_Interface.h"
#include "../../OS/EventFlags/EventFlags_Interface.h"
#include "../Fault/Fault_Batt.h"
#include "../Fault/Fault_Sensor.h"
#include "../Fault/Fault_Temp.h"

/**
 * @brief boot info
 */
static System_BootInfo_t systemBootInfo = {
    .resetReason = RESET_REASON_UNKNOWN,
    .bootDuration_us = 0U,
    .initStatus = SYS_INIT_OK,
    .watchdogArmed = false};
/**
 * @brief Periodic 10ms actuator driver update task (non-blocking LED blinking & Buzzer beeping).
 */
static void System_ActuatorsTask_10ms(void)
{
    hLED_UpdatePeriodic(10U);
    hBUZZER_UpdatePeriodic(10U);
}

/**
 * @fn System_EvaluateResetSource
 * @brief Captures reset reason from MCAL WDT and clears hardware reset flags.
 */
static void System_EvaluateResetSource(void)
{
    WDT_ResetSource_t source = mWDT_CaptureResetSource(1U);

    switch (source)
    {
    case WDT_ResetSource_PowerOn:
        systemBootInfo.resetReason = RESET_REASON_POWER_ON;
        break;
    case WDT_ResetSource_Watchdog:
        systemBootInfo.resetReason = RESET_REASON_WATCHDOG;
        /* Critical: Disable WDT early to prevent reset cycling */
        mWDT_Disable();
        break;
    case WDT_ResetSource_BrownOut:
        systemBootInfo.resetReason = RESET_REASON_BROWNOUT;
        break;
    case WDT_ResetSource_External:
        systemBootInfo.resetReason = RESET_REASON_EXTERNAL;
        break;
    case WDT_ResetSource_Jtag:
        systemBootInfo.resetReason = RESET_REASON_JTAG;
        break;
    default:
        systemBootInfo.resetReason = RESET_REASON_UNKNOWN;
        break;
    }
}
/**
 * @fn System_Init_MCAL
 * @brief init the mcal layer
 */
void System_Init_MCAL(void)
{
    /* 1. DIO Driver: Configure Pin Directions & Default Logic Levels */
    /* GROUP B*/
    mDIO_InitPin(GroupB, Pin4, DIO_Output); // fan  // why not using The Hal Layer ????
    mDIO_WritePin(GroupB, Pin4, Dio_Low);
    /* GROUP C (Proteus Schematic: RS=PC0, E=PC1, RW=GND, D4..D7=PC2..PC5, PC7=RS485/Mode) */
    mDIO_InitPin(GroupC, Pin0, DIO_Output); // LCD RS
    mDIO_InitPin(GroupC, Pin1, DIO_Output); // LCD E (RW tied to GND in HW)
    mDIO_WritePin(GroupC, Pin1, Dio_Low);
    mDIO_InitPin(GroupC, Pin2, DIO_Output); // LCD D4
    mDIO_InitPin(GroupC, Pin3, DIO_Output); // LCD D5
    mDIO_InitPin(GroupC, Pin4, DIO_Output); // LCD D6
    mDIO_InitPin(GroupC, Pin5, DIO_Output); // LCD D7
    /* Keep MAX485 ~RE=1 (High-Z RO) so RS485 transceiver does not contend with HC-05 on PE0 */
    mDIO_InitPin(GroupC, Pin7, DIO_Output);
    mDIO_WritePin(GroupC, Pin7, Dio_High);
    /* GROUP D*/
    mDIO_InitPin(GroupD, Pin2, DIO_Input);  // wifi rx
    mDIO_InitPin(GroupD, Pin3, DIO_Output); // wifi tx
    mDIO_InitPin(GroupD, Pin4, DIO_Output); // heart beat led
    mDIO_InitPin(GroupD, Pin5, DIO_Output); // engin states led
    mDIO_InitPin(GroupD, Pin6, DIO_Output); // warning led
    mDIO_InitPin(GroupD, Pin7, DIO_Output); // buzzer
    mDIO_WritePin(GroupD, Pin7, Dio_Low);   // buzzer
    /* GROUP E*/
    mDIO_InitPin(GroupE, Pin0, DIO_Input);  // BLUETOOTH RX
    mDIO_InitPin(GroupE, Pin1, DIO_Output); // BLUETOOTH TX
    mDIO_InitPin(GroupE, Pin4, DIO_Input);  // Motor Encoder Feedback ChA (reserved)
    mDIO_InitPin(GroupE, Pin5, DIO_Input);  // Motor Encoder Feedback ChB (reserved)
    mDIO_InitPin(GroupE, Pin6, DIO_Input);  // IGNITION BUTTON (INT6, external 10k pull-up)
    mDIO_InitPin(GroupE, Pin7, DIO_Input);  // FAULT RESET BUTTON (INT7, external 10k pull-up)
    /* GROUP F*/
    mDIO_InitPin(GroupF, Pin0, DIO_Input); // LM35
    mDIO_InitPin(GroupF, Pin1, DIO_Input); // BATTERY

    /* 2. Analog-to-Digital Converter:
     *    - Reference: AVCC with external capacitor on AREF pin (ADMUX bit 6)
     *    - Prescaler: Division factor 128 -> 16 MHz / 128 = 125 kHz ADC Clock
     *    - Enable ADC module (ADCSRA bit 7)
     */
    mADC_Init();

    /* 3. Timer0: Radiator Fan PWM Controller:
     *    - Fast PWM Mode (WGM01:WGM00 = 1:1)
     *    - Non-inverting compare output on OC0 / PB4 (COM01:COM00 = 1:0)
     *    - Prescaler: Clock / 64 (CS02:CS00 = 0:1:1) -> 976.5 Hz PWM frequency
     *    - Initial Duty Cycle: 0 (Fan Stopped)
     */
    mTimer0_Init_FastPWM();

    /* 4. Timer2: Operating System SysTick Heartbeat:
     *    - CTC Mode (Clear Timer on Compare Match)
     *    - Prescaler: Clock / 1024
     *    - OCR2 Value: 155 -> Target Tick: (156 * 1024) / 16,000,000 = 9.984 ms (~10 ms)
     *    - Enable Output Compare Match Interrupt (TIMSK bit OCIE2)
     */
    mTimer2_Init_CTC_10ms();

    /* 5. USART0: Bluetooth HC-05 Interface:
     *    - Baud Rate: 9600 bps (UBRR0 = 103 at 16 MHz)
     *    - Frame Format: 8 Data bits, No Parity, 1 Stop bit (8N1)
     *    - Enable Transmitter, Receiver, and RX Complete Interrupt (RXCIE0)
     */
    mUSART0_Init();

    /* 6. USART1: Wi-Fi ESP-01 Interface:
     *    - Baud Rate: 115200 bps (UBRR1 = 8 at 16 MHz, U2X1 = 1)
     *    - Frame Format: 8N1
     *    - Enable Transmitter, Receiver, and RX Complete Interrupt (RXCIE1)
     */

#if 0
    mUSART1_Init();
#endif
    /* 7. External Interrupt Controller (EXTI):
     *    - INT6 (PE6 - Ignition Pushbutton): Falling-Edge Trigger
     *    - INT7 (PE7 - Fault Reset Pushbutton): Falling-Edge Trigger
     *    - Mask INT4/INT5 (PE4/PE5) so motor encoder feedback pulses do not trigger button ISRs
     */
    mEXTI_Init();
    mEXTI_DisableLine((uint8_t)EXTI_Line_INT4);
    mEXTI_DisableLine((uint8_t)EXTI_Line_INT5);

    /* 8. Internal EEPROM:
     *    - Ensure EERIE interrupt is disabled and driver state is initialized
     */
    (void)mEEPROM_Init();
}

/**
 * @fn System_Init_HAL
 * @brief init the hal layer
 */
void System_Init_HAL(void)
{
    /* 1. Actuators Subsystem:
     *    - Ensure Radiator Fan is OFF (OCR0 = 0)
     *    - Ensure Piezoceramic Warning Buzzer is SILENT
     *    - Set Power Status LED (PD4) ON
     *    - Set Warning LED (PD5) OFF
     */
    hBUZZER_Init();
    hFAN_Init();
    hLED_Init();
    hLED_SetState(LED_POWER_GREEN, LED_STATE_ON);
    hLED_SetState(LED_WARNING_YELLOW, LED_STATE_OFF);

    /* 2. HD44780 20x4 Character LCD:
     *    - Apply 40 ms hardware power-on delay
     *    - Send 4-bit bus synchronization sequence (0x03, 0x03, 0x03, 0x02)
     *    - Configure 2-line mode, 5x8 font (0x28)
     *    - Display ON, Cursor OFF, Blink OFF (0x0C)
     *    - Clear display and reset DDRAM address
     */
    hLCD_Init();

/* 3. Upload Custom Automotive Glyphs to CGRAM:
 *    - Icon 0: Degree Symbol (°)
 *    - Icon 1: Battery Outline
 *    - Icon 2: Radiator Fan Propeller
 *    - Icon 3: Bluetooth Logo
 *    - Icon 4: Wi-Fi Signal Bars
 */
#if 0
    hLCD_LoadCustomGlyphs();
#endif

    /* 4. Sensors Subsystem:
     *    - Perform dummy conversions on ADC0 (Temp) and ADC1 (Batt)
     *    - Establish initial analog baselines
     *    - Verify sensor disconnection thresholds
     */
    hLM35_Init();

    hBATT_Init();

/* 5. Communication Bridges:
 *    - Bind USART0 interrupt buffers to Bluetooth RingBuffer
 *    - Bind USART1 interrupt buffers to Wi-Fi RingBuffer
 */
#if 0
    hBT_Init();
    hWiFi_Init();
#endif
}

/**
 * @fn System_Init_OS
 * @brief init the os layer
 */
void System_Init_OS(void)
{

/* 1. Initialize Ring Buffers */
#if 0
    RingBuf_Init();
#endif
    /* 2. Clear Event Flags Queue */
    Event_Init();

    /* 3. Initialize SysTick Cooperative Scheduler */
    Scheduler_Init();

    /* 4. Register Cyclic Tasks ( Function ( Task ) , Period_ms, offset in ms , Task Name) */
    /** @todo V2 CMD_PARSER */
    // Scheduler_AddTask(TASK_ID_CMD_PARSER,    10U,   1U,"cmd praser");
    Scheduler_AddTask(System_ActuatorsTask_10ms, 10U, 0U, "Actuators");
    Scheduler_AddTask(Fault_Sensor_Task, 20U, 1U, "SENSOR Monitor");
    Scheduler_AddTask(Fault_BatteryTask, 20U, 2U, "BATT Monitor");
    Scheduler_AddTask(Fault_TempTask, 20U, 2U, "TEMP Monitor");
    Scheduler_AddTask(FSM_SampleTask, 50U, 3U, "FSM Sample");
    Scheduler_AddTask(FSM_Run, 20U, 3U, "FSM RUN");
    Scheduler_AddTask(LCD_Cockpit_RenderTask_200ms, 200U, 4U, "lcd refresh");
    Scheduler_AddTask(System_PetWatchdog, 1500U, 5U, "pet watchdog");
    /** @todo V2 TELEMETRY */
    // Scheduler_AddTask(TASK_ID_TELEMETRY,    500U,  5U,"telementry");

    /* 5. Configure & Arm Hardware Watchdog Timer (Timeout = 2048 ms) */
    if (mWDT_Enable((WDT_Timeout_t)WATCHDOG_TIMEOUT_2S) == WDT_Status_Ok)
    {
        systemBootInfo.watchdogArmed = true;
    }
    else
    {
        systemBootInfo.watchdogArmed = false;
    }
}

/**
 * @fn System_Init_APP
 * @brief init the app layer
 */
void System_Init_APP(void)
{
    /* 1. Diagnostic Trouble Code Manager:
     *    - Read EEPROM header at 0x0000
     *    - If magic != 0xA5, format cleanly
     *    - Load stored records into SRAM cache
     */
    DTC_Init();

    /* 2. Anomaly Check: If reboot was caused by Watchdog, record DTC_F005 */
    if (systemBootInfo.resetReason == RESET_REASON_WATCHDOG)
    {
        DTC_Log(DtcF005Watchdog, 0U, (int16_t)systemBootInfo.resetReason);
    }

    /* 3. Cockpit UI Renderer:
     *    - Clear display buffer
     *    - Render Boot Splash Screen
     */
    LCD_Cockpit_Init();

/* 4. Telemetry Manager:
 *    - Reset transmission buffers
 */
#if 0
    Telemetry_Init();
#endif
    /* 5. Finite State Machine Core:
     *    - Initialize state variable to STATE_OFF
     *    - Set ignition event listeners
     */
    FSM_Init();
    State_OFF_OnEntry();
    Fault_Batt_Init();
    Fault_Temp_Init();
    Fault_Sensor_Init();
}

/**
 * @fn System_Init
 * @brief initializting all the layers
 */
void System_Init(void)
{

    /* Phase 0: Reset source analysis */
    System_EvaluateResetSource();

    /* Phase 1: Microcontroller Abstraction Layer */
    System_Init_MCAL();

    /* Phase 2: Hardware Abstraction Layer */
    System_Init_HAL();

    /* Phase 3: Operating System Services */
    System_Init_OS();

    /* Phase 4: Application Core Logic */
    System_Init_APP();

    systemBootInfo.initStatus = SYS_INIT_OK;
}

/**
 * @fn System_GetResetReason
 * @brief Returns the captured MCU reset reason.
 */
System_ResetReason_t System_GetResetReason(void)
{
    return systemBootInfo.resetReason;
}

/**
 * @fn System_GetBootInfo
 * @brief Returns read-only pointer to boot diagnostics structure.
 */
const System_BootInfo_t *System_GetBootInfo(void)
{
    return &systemBootInfo;
}

/**
 * @fn System_EmergencyHalt
 * @brief emegency halt
 */
void System_EmergencyHalt(System_InitStatus_t errorReason)
{
    /* 1. Disable global interrupts */
    GIE_Disable();

    /* 2. Force all actuators into safe de-energized state */
    mTimer0_SetDutyCycle(0U); /* Cut fan PWM */
    mDIO_WritePin(GroupB, Pin4, 0U);
    mDIO_WritePin(GroupD, Pin7, 0U); /* Buzzer OFF */

    /* 3. Assert Warning LED solid */
    mDIO_WritePin(GroupD, Pin6, 1U); /* LED_WARNING ON */
    mDIO_WritePin(GroupD, Pin4, 0U); /* LED_PWR OFF */

    /* 4. Update system status */
    systemBootInfo.initStatus = errorReason;

    /* 5. Infinite hang to force hardware Watchdog reboot */
    if (!systemBootInfo.watchdogArmed)
    {
        (void)mWDT_Enable(WDT_Timeout_2048ms);
    }
    while (1)
    {
        /* Do nothing; WDT will fire within 2048 ms */
    }
}

/**
 * @fn System_PetWatchdog
 * @brief pet the watchdog
 * @note if you are going to use system init active this so the watchdog doesnt rest
 */
void System_PetWatchdog(void)
{
    mWDT_Refresh();
}
