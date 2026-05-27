#include "fueling_service.h"
#include "state_machine.h"
#include "app_tasks.h"
#include "app_input.h"
#include "FreeRTOS.h"
#include "task.h"
#include "keyboard.h"
#include "Screen.h"
#include "Flowmeter.h"
#include "Pump.h"
#include <math.h>

volatile double global_unit_price = 7.85;
volatile double current_vol = 0.0;
volatile double current_amt = 0.0;
volatile uint64_t saved_pulses = 0;
volatile double target_limit = 0.0;
volatile uint8_t preset_type = 0;

void vFuelMonitorTask(void *pvParameters)
{
    (void) pvParameters;

    for (;;)
    {
        if (sys_state == STATE_FUELING)
        {
            uint64_t current_hw_pulses = Pump_GetCount();
            uint64_t total_pulses = saved_pulses + current_hw_pulses;
            double new_vol = (double)total_pulses / PULSE_PER_LITER;

            int stop_signal = 0;

            if (new_vol >= 9999.99) {
                new_vol = 9999.99;
                stop_signal = 1;
            }
            double new_amt = new_vol * global_unit_price;

            if (target_limit > 0.001) {
                if (preset_type == 0) {
                    if (new_amt >= target_limit) {
                        new_amt = target_limit;
                        if(global_unit_price > 0.001) new_vol = new_amt / global_unit_price;
                        stop_signal = 1;
                    }
                } else {
                    if (new_vol >= target_limit) {
                        new_vol = target_limit;
                        new_amt = new_vol * global_unit_price;
                        stop_signal = 1;
                    }
                }
            }

            if (fabs(new_vol - current_vol) > 0.001 || stop_signal) {
                current_vol = new_vol;
                current_amt = new_amt;
                TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_FUELING);
            }

            if (stop_signal) {
                Pump_Stop();

                KeyID_t auto_stop = KEY_STOP;
                xQueueSend(xKeyQueue, &auto_stop, 0);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
