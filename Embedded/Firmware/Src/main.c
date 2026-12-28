#include "Hal/Actuators/Buzzer/Buzzer_Interface.h"
#include "Mcal/Timer2/TIMER2_interface.h"

#include "App/System/System_Init.h"
#include "OS/Schedular/Scheduler_Interface.h"
#include "App/DTC/DTC_Manager_Interface.h"
int main(void)
{
    System_Init();
    __asm__ __volatile__("sei" ::: "memory");

    while (1)
    {
        Scheduler_Run();
    }
}
