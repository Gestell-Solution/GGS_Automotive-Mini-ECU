#include"APP/System/System_Init.h"
#include"OS/Schedular/Scheduler_Interface.h"

int main(void)
{
   /* Step 1: Execute deterministic multi-stage system initialization */
    System_Init();

    /* Step 2: Enable Global Interrupts (Set I-bit in SREG) */
    __asm__ __volatile__ ("sei" ::: "memory");

    /* Step 3: Enter the cooperative scheduler dispatch loop (Never returns) */
    Scheduler_Run();

    /* Fallback: Safety trap if scheduler loop ever terminates */
    while (1) {
        /* Emergency halt: lock CPU and allow Watchdog to reboot */
    }

    return 0;
}

