#include "state_machine.h"
#include "fueling_service.h"
#include "history_service.h"
#include "display_service.h"
#include "app_tasks.h"
#include "app_input.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "keyboard.h"
#include "Screen.h"
#include "Flowmeter.h"
#include "Pump.h"
#include <string.h>
#include <math.h>

volatile SystemState_t sys_state = STATE_IDLE;

void vKeyLogicTask(void *pvParameters)
{
    (void) pvParameters;
    KeyID_t recv_key;

    uint32_t input_buffer = 0;
    uint8_t  password_count = 0;
    uint8_t  pwd_arr[3] = {0};
    uint8_t  current_flag = FLAG_NONE;

    TM1729_Init();
    Pump_Init();

    Flash_Load_History(&db_write_idx, &db_count, history_db);

    View_ShowIdle();

    for (;;)
    {
        if (xQueueReceive(xKeyQueue, &recv_key, portMAX_DELAY) == pdTRUE)
        {
            switch (sys_state)
            {
                case STATE_IDLE:
                    if (recv_key == KEY_SET) {
                        sys_state = STATE_PASSWORD;
                        input_buffer = 0;
                        password_count = 0;
                        memset(pwd_arr, 0, sizeof(pwd_arr));
                        Keyboard_ClearDisplay();
                        TM1729_UpdateView(0.0, 0.0, global_unit_price, FLAG_SETTING);
                    }
                    else if (recv_key == KEY_MODE) {
                        sys_state = STATE_PRESET;
                        preset_type = 0;
                        input_buffer = 0;

                        current_flag = FLAG_YUAN;
                        Keyboard_ClearDisplay();
                        TM1729_UpdateView(0.0, 0.0, global_unit_price, current_flag);
                    }
                    else if (recv_key == KEY_CONFIRM) {
                        sys_state = STATE_FUELING;
                        saved_pulses = 0;
                        preset_type = 0;
                        target_limit = 0.0;
                        current_vol = 0.0; current_amt = 0.0;
                        Pump_Start();
                        TM1729_UpdateView(0.0, 0.0, global_unit_price, FLAG_FUELING);
                        Keyboard_ClearDisplay();
                    }
                    else if (recv_key == KEY_DIGIT_3_LONG) {
                        sys_state = STATE_QUERY;
                        query_mode = 0;
                        query_index = 0;
                        show_time_flag = 0;

                        Keyboard_ClearDisplay();
                        TM1729_UpdateView(0.0, 0.0, 0.0, FLAG_NONE);
                    }
                    break;

                case STATE_PASSWORD:
                    if (recv_key == KEY_CONFIRM) {
                        if (password_count == 3 && pwd_arr[0]==1 && pwd_arr[1]==0 && pwd_arr[2]==1) {
                            sys_state = STATE_SET_PRICE;
                            input_buffer = 0;
                            Keyboard_ClearDisplay();
                            TM1729_UpdateView(0.0, 0.0, global_unit_price, FLAG_SETTING);
                        }
                        else if (password_count == 3 && pwd_arr[0]==6 && pwd_arr[1]==0 && pwd_arr[2]==4) {
                            Clear_System_Data();

                            Keyboard_ClearDisplay();
                            TM1729_UpdateView(0.0, 0.0, 0.0, FLAG_NONE);

                            vTaskDelay(pdMS_TO_TICKS(1000));

                            sys_state = STATE_IDLE;
                            View_ShowIdle();
                        }
                        else {
                            sys_state = STATE_IDLE;
                            View_ShowIdle();
                        }
                        password_count = 0;
                    }
                    else if (recv_key == KEY_CLEAR || recv_key == KEY_SET) {
                        sys_state = STATE_IDLE;
                        View_ShowIdle();
                    }
                    else {
                        int digit = KeyID_ToDigit(recv_key);
                        if (digit >= 0) {
                            if (password_count < 3) {
                                pwd_arr[password_count++] = digit;
                                Keyboard_AddDigit(digit);
                            }
                        }
                    }
                    break;

                case STATE_SET_PRICE:
                    if (recv_key == KEY_SET) {
                        sys_state = STATE_IDLE;
                        View_ShowIdle();
                    }
                    else if (recv_key == KEY_CONFIRM) {
                        if (input_buffer > 0) {
                            global_unit_price = (double)input_buffer / 100.0;
                        }
                        sys_state = STATE_IDLE;
                        View_ShowIdle();
                    }
                    else if (recv_key == KEY_CLEAR) {
                        sys_state = STATE_IDLE;
                        input_buffer = 0;
                        Keyboard_ClearDisplay();
                    }
                    else if (recv_key == KEY_DOT) {
                        Keyboard_AddDot();
                    }
                    else {
                        int digit = KeyID_ToDigit(recv_key);
                        if (digit >= 0) {
                            if (input_buffer < 10000) {
                                input_buffer = input_buffer * 10 + digit;
                                Keyboard_AddDigit(digit);
                            }
                        }
                    }
                    break;

                case STATE_PRESET:
                    if (recv_key == KEY_MODE) {
                        input_buffer = 0;
                        Keyboard_ClearDisplay();

                        if (preset_type == 0) {
                            preset_type = 1;
                            current_flag = FLAG_LITER;
                        } else {
                            preset_type = 0;
                            current_flag = FLAG_YUAN;
                        }
                        TM1729_UpdateView(0.0, 0.0, global_unit_price, current_flag);
                    }
                    else if (recv_key == KEY_CONFIRM) {
                        if (input_buffer > 0) {
                            if (preset_type == 0) {
                                target_limit = (double)input_buffer;
                            } else {
                                target_limit = (double)input_buffer;
                            }
                        } else {
                            target_limit = 0.0;
                        }

                        sys_state = STATE_FUELING;
                        current_vol = 0.0; current_amt = 0.0;
                        Pump_Start();
                        TM1729_UpdateView(0.0, 0.0, global_unit_price, FLAG_FUELING);
                    }
                    else if (recv_key == KEY_CLEAR) {
                        sys_state = STATE_IDLE;
                        target_limit = 0.0;
                        View_ShowIdle();
                    }
                    else {
                        int digit = KeyID_ToDigit(recv_key);
                        if (digit >= 0) {
                            if (input_buffer < 10000) {
                                input_buffer = input_buffer * 10 + digit;
                                Keyboard_AddDigit(digit);
                            }
                        }
                    }
                    break;

                case STATE_FUELING:
                    if (recv_key == KEY_CONFIRM) {
                        saved_pulses += Pump_GetCount();
                        Pump_Stop();
                        sys_state = STATE_PAUSE;
                        TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_NONE);
                    }
                    else if (recv_key == KEY_STOP) {
                        Pump_Stop();
                        saved_pulses += Pump_GetCount();
                        current_vol = (double)saved_pulses / PULSE_PER_LITER;
                        current_amt = current_vol * global_unit_price;
                        Save_Record(current_amt,current_vol);
                        sys_state = STATE_IDLE;
                        TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_STOP);
                        vTaskDelay(pdMS_TO_TICKS(2000));
                        View_ShowIdle();
                    }
                    else {
                        double next_target = 0.0;
                        uint8_t rounding_triggered = 0;

                        if (recv_key == KEY_DIGIT_1) {
                            next_target = floor(current_amt) + 1.0;
                            preset_type = 0;
                            rounding_triggered = 1;
                        }
                        else if (recv_key == KEY_DIGIT_2) {
                            next_target = (floor(current_amt / 10.0) + 1.0) * 10.0;
                            preset_type = 0;
                            rounding_triggered = 1;
                        }
                        else if (recv_key == KEY_DOT) {
                            next_target = floor(current_vol) + 1.0;
                            preset_type = 1;
                            rounding_triggered = 1;
                        }

                        if (rounding_triggered) {
                            double current_compare = (preset_type == 0) ? current_amt : current_vol;
                            if (next_target > current_compare) {
                                target_limit = next_target;
                            }
                        }
                    }
                    break;

                case STATE_PAUSE:
                    if (recv_key == KEY_CONFIRM) {
                        sys_state = STATE_FUELING;
                        Pump_Start();
                        TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_FUELING);
                    }
                    else if (recv_key == KEY_STOP) {
                        sys_state = STATE_IDLE;
                        Save_Record(current_amt, current_vol);
                        TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_STOP);

                        vTaskDelay(pdMS_TO_TICKS(2000));
                        View_ShowIdle();
                    }
                    break;

                case STATE_QUERY:
                    if (recv_key == KEY_DIGIT_3) {
                        query_mode = 1;
                        Keyboard_ClearDisplay();
                        Keyboard_AddDigit(1);

                        if (db_count > 0) {
                            int real_idx = (db_write_idx - 1 - query_index + 10) % 10;
                            TM1729_UpdateView(history_db[real_idx].volume,
                                              history_db[real_idx].amount,
                                              global_unit_price, FLAG_NONE);
                        }
                    }

                    if (query_mode == 1) {
                        if (recv_key == KEY_DIGIT_2) {
                            if (query_index < db_count - 1) {
                                query_index++;
                                show_time_flag = 0;
                            }
                        }
                        else if (recv_key == KEY_DIGIT_8) {
                            if (query_index > 0) {
                                query_index--;
                                show_time_flag = 0;
                            }
                        }
                        else if (recv_key == KEY_DIGIT_6) {
                            show_time_flag = !show_time_flag;
                        }

                        if (db_count > 0) {
                            int real_idx = (db_write_idx - 1 - query_index + 10) % 10;

                            if (show_time_flag) {
                                double hour_display = (double)history_db[real_idx].hour;
                                double min_display  = (double)history_db[real_idx].min;
                                TM1729_UpdateView(hour_display, min_display, 0.0, FLAG_NONE);
                            } else {
                                TM1729_UpdateView(history_db[real_idx].volume,
                                                  history_db[real_idx].amount,
                                                  global_unit_price, FLAG_NONE);
                            }
                        } else {
                            TM1729_UpdateView(0.0, 0.0, 0.0, FLAG_NONE);
                        }
                    }

                    if (recv_key == KEY_CLEAR) {
                        sys_state = STATE_IDLE;
                        Keyboard_ClearDisplay();
                        View_ShowIdle();
                    }
                    break;
            }
        }
    }
}
