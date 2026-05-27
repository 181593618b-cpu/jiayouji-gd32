#ifndef __APP_TASKS_H__
#define __APP_TASKS_H__

#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"

extern SemaphoreHandle_t xTM1721Mutex;
extern QueueHandle_t xKeyQueue;

void led_task(void *pvParameters);
void vKeyScanTask(void *pvParameters);

#endif
