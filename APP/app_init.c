#include "app_init.h"
#include "app_tasks.h"
#include "app_input.h"
#include "state_machine.h"
#include "fueling_service.h"
#include "board.h"
#include "keyboard.h"
#include "FreeRTOS.h"
#include "task.h"

void App_Init(void)
{
    TM1721_Init();
    Board_LED_Init();

    xTM1721Mutex = xSemaphoreCreateMutex();
    xKeyQueue = xQueueCreate(16, sizeof(KeyID_t));

    if (xTM1721Mutex == NULL || xKeyQueue == NULL) { while(1); }

    xTaskCreate(led_task, "LED", 128, NULL, 1, NULL);
    xTaskCreate(vKeyScanTask, "Scan", 256, NULL, 2, NULL);
    xTaskCreate(vKeyLogicTask, "Logic", 1024, NULL, 3 , NULL);
    xTaskCreate(vFuelMonitorTask, "Monitor", 512, NULL, 4, NULL);
}
