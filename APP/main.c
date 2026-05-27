#include "FreeRTOS.h"
#include "task.h"
#include "app_init.h"

int main(void)
{
    App_Init();

    vTaskStartScheduler();

    while(1);
}
