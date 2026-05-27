#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include "gd32f30x.h"

#define configCPU_CLOCK_HZ                     (SystemCoreClock)
#define configTICK_RATE_HZ                     ((TickType_t)1000)
#define configUSE_PREEMPTION                   1
#define configUSE_IDLE_HOOK                    0
#define configUSE_TICK_HOOK                    0
#define configMAX_PRIORITIES                   (5)
#define configMINIMAL_STACK_SIZE               ((unsigned short)128)
#define configTOTAL_HEAP_SIZE                  ((size_t)(10 * 1024))
#define configMAX_TASK_NAME_LEN                (16)
#define configUSE_16_BIT_TICKS                 0
#define configIDLE_SHOULD_YIELD                1

/* Mutex & Semaphores */
#define configUSE_MUTEXES                      1
#define configUSE_COUNTING_SEMAPHORES          1
#define configUSE_RECURSIVE_MUTEXES            1

/* Software Timer */
#define configUSE_TIMERS                       1
#define configTIMER_TASK_PRIORITY              (2)
#define configTIMER_QUEUE_LENGTH               10
#define configTIMER_TASK_STACK_DEPTH           (256)

/* Task notifications */
#define configUSE_TASK_NOTIFICATIONS           1

/* Hook functions */
#define configCHECK_FOR_STACK_OVERFLOW         2
#define configUSE_MALLOC_FAILED_HOOK           1

/* Co-routines (not needed) */
#define configUSE_CO_ROUTINES                  0

/* API functions include */
#define INCLUDE_vTaskDelay                     1
#define INCLUDE_vTaskDelete                    1
#define INCLUDE_vTaskSuspend                   1
#define INCLUDE_vTaskDelayUntil                1
#define INCLUDE_xTaskGetCurrentTaskHandle      1
#define INCLUDE_uxTaskPriorityGet              1
#define INCLUDE_vTaskPrioritySet               1

/* Interrupt priority */
#define configKERNEL_INTERRUPT_PRIORITY         255
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    191
#define configLIBRARY_KERNEL_INTERRUPT_PRIORITY 15

#define vPortSVCHandler      SVC_Handler
#define xPortPendSVHandler   PendSV_Handler
#define xPortSysTickHandler  SysTick_Handler


void vAssertCalled(const char *file, int line);

#endif /* FREERTOS_CONFIG_H */
