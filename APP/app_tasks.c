#include "app_tasks.h"
#include "app_input.h"
#include "gd32f30x.h"
#include "task.h"
#include "keyboard.h"

SemaphoreHandle_t xTM1721Mutex = NULL;
QueueHandle_t xKeyQueue = NULL;

void led_task(void *pvParameters)
{
    (void)pvParameters;
    for (;;) {
        gpio_bit_write(GPIOC, GPIO_PIN_13, (bit_status)(1 - gpio_input_bit_get(GPIOC, GPIO_PIN_13)));
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void vKeyScanTask(void *pvParameters)
{
    (void) pvParameters;
    uint8_t KEY_raw[3] = {0};
    uint8_t key_prev[3] = {0};

    static uint16_t key3_timer = 0;
    static uint8_t  key3_long_handled = 0;

    for (;;)
    {
        if (xSemaphoreTake(xTM1721Mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            TM1721_ReadKeys_raw(KEY_raw);
            xSemaphoreGive(xTM1721Mutex);
        } else {
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }

        for (uint8_t row = 0; row < 3; row++)
        {
            if (MapScanToKeyID(row, KEY_raw[row]) == KEY_DIGIT_3)
            {
                key3_timer++;

                if (key3_timer >= 200 && key3_long_handled == 0)
                {
                    KeyID_t kid_long = KEY_DIGIT_3_LONG;
                    xQueueSend(xKeyQueue, &kid_long, 0);

                    key3_long_handled = 1;
                }
            }

            if (key_prev[row] != 0x00 && KEY_raw[row] == 0x00)
            {
                KeyID_t kid = MapScanToKeyID(row, key_prev[row]);

                if (kid != KEY_NONE)
                {
                    if (kid == KEY_DIGIT_3)
                    {
                        if (key3_long_handled == 1) {
                            key3_long_handled = 0;
                            key3_timer = 0;
                        }
                        else {
                            xQueueSend(xKeyQueue, &kid, 0);
                            key3_timer = 0;
                        }
                    }
                    else
                    {
                        xQueueSend(xKeyQueue, &kid, 0);
                    }
                }
            }

            key_prev[row] = KEY_raw[row];
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
