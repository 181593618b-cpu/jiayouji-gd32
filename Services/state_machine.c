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
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef struct {
    uint32_t input_buffer;
    uint8_t password_count;
    uint8_t pwd_arr[3];
    uint8_t current_flag;
} StateMachineContext_t;

volatile SystemState_t sys_state = STATE_IDLE;

static void StateMachine_InitContext(StateMachineContext_t *ctx);
static void StateMachine_DispatchKey(StateMachineContext_t *ctx, KeyID_t key);

static void HandleIdleState(StateMachineContext_t *ctx, KeyID_t key);
static void HandlePasswordState(StateMachineContext_t *ctx, KeyID_t key);
static void HandleSetPriceState(StateMachineContext_t *ctx, KeyID_t key);
static void HandlePresetState(StateMachineContext_t *ctx, KeyID_t key);
static void HandleFuelingState(StateMachineContext_t *ctx, KeyID_t key);
static void HandlePauseState(StateMachineContext_t *ctx, KeyID_t key);
static void HandleQueryState(StateMachineContext_t *ctx, KeyID_t key);

static void ResetPasswordInput(StateMachineContext_t *ctx);
static void AppendDigitToInput(StateMachineContext_t *ctx, int digit);
static void AppendDigitToPassword(StateMachineContext_t *ctx, int digit);
static uint8_t PasswordMatches(const StateMachineContext_t *ctx,
                               uint8_t first,
                               uint8_t second,
                               uint8_t third);

static void EnterIdleState(void);
static void EnterPasswordState(StateMachineContext_t *ctx);
static void EnterSetPriceState(StateMachineContext_t *ctx);
static void EnterPresetState(StateMachineContext_t *ctx);
static void EnterQueryState(void);
static void StartFuelingFromIdle(void);
static void StartFuelingFromPreset(StateMachineContext_t *ctx);
static void PauseFueling(void);
static void ResumeFueling(void);
static void StopFuelingAndSave(void);
static void StopPausedFuelingAndSave(void);
static void HandleFuelingRoundTarget(KeyID_t key);
static void ShowLatestQueryRecord(void);
static void UpdateQueryIndex(KeyID_t key);
static void UpdateQueryView(void);

void vKeyLogicTask(void *pvParameters)
{
    (void) pvParameters;
    KeyID_t recv_key;
    StateMachineContext_t ctx;

    StateMachine_InitContext(&ctx);

    TM1729_Init();
    Pump_Init();

    Flash_Load_History(&db_write_idx, &db_count, history_db);

    View_ShowIdle();

    for (;;)
    {
        if (xQueueReceive(xKeyQueue, &recv_key, portMAX_DELAY) == pdTRUE)
        {
            StateMachine_DispatchKey(&ctx, recv_key);
        }
    }
}

static void StateMachine_InitContext(StateMachineContext_t *ctx)
{
    ctx->input_buffer = 0;
    ctx->password_count = 0;
    memset(ctx->pwd_arr, 0, sizeof(ctx->pwd_arr));
    ctx->current_flag = FLAG_NONE;
}

static void StateMachine_DispatchKey(StateMachineContext_t *ctx, KeyID_t key)
{
    switch (sys_state)
    {
        case STATE_IDLE:
            HandleIdleState(ctx, key);
            break;

        case STATE_PASSWORD:
            HandlePasswordState(ctx, key);
            break;

        case STATE_SET_PRICE:
            HandleSetPriceState(ctx, key);
            break;

        case STATE_PRESET:
            HandlePresetState(ctx, key);
            break;

        case STATE_FUELING:
            HandleFuelingState(ctx, key);
            break;

        case STATE_PAUSE:
            HandlePauseState(ctx, key);
            break;

        case STATE_QUERY:
            HandleQueryState(ctx, key);
            break;
    }
}

static void HandleIdleState(StateMachineContext_t *ctx, KeyID_t key)
{
    if (key == KEY_SET) {
        EnterPasswordState(ctx);
    }
    else if (key == KEY_MODE) {
        EnterPresetState(ctx);
    }
    else if (key == KEY_CONFIRM) {
        StartFuelingFromIdle();
    }
    else if (key == KEY_DIGIT_3_LONG) {
        EnterQueryState();
    }
}

static void HandlePasswordState(StateMachineContext_t *ctx, KeyID_t key)
{
    if (key == KEY_CONFIRM) {
        if (PasswordMatches(ctx, 1, 0, 1)) {
            EnterSetPriceState(ctx);
        }
        else if (PasswordMatches(ctx, 6, 0, 4)) {
            Clear_System_Data();

            Keyboard_ClearDisplay();
            TM1729_UpdateView(0.0, 0.0, 0.0, FLAG_NONE);

            vTaskDelay(pdMS_TO_TICKS(1000));

            EnterIdleState();
        }
        else {
            EnterIdleState();
        }

        ctx->password_count = 0;
    }
    else if (key == KEY_CLEAR || key == KEY_SET) {
        EnterIdleState();
    }
    else {
        AppendDigitToPassword(ctx, KeyID_ToDigit(key));
    }
}

static void HandleSetPriceState(StateMachineContext_t *ctx, KeyID_t key)
{
    if (key == KEY_SET) {
        EnterIdleState();
    }
    else if (key == KEY_CONFIRM) {
        if (ctx->input_buffer > 0) {
            global_unit_price = (double)ctx->input_buffer / 100.0;
        }
        EnterIdleState();
    }
    else if (key == KEY_CLEAR) {
        sys_state = STATE_IDLE;
        ctx->input_buffer = 0;
        Keyboard_ClearDisplay();
    }
    else if (key == KEY_DOT) {
        Keyboard_AddDot();
    }
    else {
        AppendDigitToInput(ctx, KeyID_ToDigit(key));
    }
}

static void HandlePresetState(StateMachineContext_t *ctx, KeyID_t key)
{
    if (key == KEY_MODE) {
        ctx->input_buffer = 0;
        Keyboard_ClearDisplay();

        if (preset_type == 0) {
            preset_type = 1;
            ctx->current_flag = FLAG_LITER;
        } else {
            preset_type = 0;
            ctx->current_flag = FLAG_YUAN;
        }
        TM1729_UpdateView(0.0, 0.0, global_unit_price, ctx->current_flag);
    }
    else if (key == KEY_CONFIRM) {
        StartFuelingFromPreset(ctx);
    }
    else if (key == KEY_CLEAR) {
        sys_state = STATE_IDLE;
        target_limit = 0.0;
        View_ShowIdle();
    }
    else {
        AppendDigitToInput(ctx, KeyID_ToDigit(key));
    }
}

static void HandleFuelingState(StateMachineContext_t *ctx, KeyID_t key)
{
    (void) ctx;

    if (key == KEY_CONFIRM) {
        PauseFueling();
    }
    else if (key == KEY_STOP) {
        StopFuelingAndSave();
    }
    else {
        HandleFuelingRoundTarget(key);
    }
}

static void HandlePauseState(StateMachineContext_t *ctx, KeyID_t key)
{
    (void) ctx;

    if (key == KEY_CONFIRM) {
        ResumeFueling();
    }
    else if (key == KEY_STOP) {
        StopPausedFuelingAndSave();
    }
}

static void HandleQueryState(StateMachineContext_t *ctx, KeyID_t key)
{
    (void) ctx;

    if (key == KEY_DIGIT_3) {
        query_mode = 1;
        Keyboard_ClearDisplay();
        Keyboard_AddDigit(1);

        ShowLatestQueryRecord();
    }

    if (query_mode == 1) {
        UpdateQueryIndex(key);
        UpdateQueryView();
    }

    if (key == KEY_CLEAR) {
        sys_state = STATE_IDLE;
        Keyboard_ClearDisplay();
        View_ShowIdle();
    }
}

static void ResetPasswordInput(StateMachineContext_t *ctx)
{
    ctx->password_count = 0;
    memset(ctx->pwd_arr, 0, sizeof(ctx->pwd_arr));
}

static void AppendDigitToInput(StateMachineContext_t *ctx, int digit)
{
    if (digit >= 0) {
        if (ctx->input_buffer < 10000) {
            ctx->input_buffer = ctx->input_buffer * 10 + (uint32_t)digit;
            Keyboard_AddDigit(digit);
        }
    }
}

static void AppendDigitToPassword(StateMachineContext_t *ctx, int digit)
{
    if (digit >= 0) {
        if (ctx->password_count < 3) {
            ctx->pwd_arr[ctx->password_count++] = (uint8_t)digit;
            Keyboard_AddDigit(digit);
        }
    }
}

static uint8_t PasswordMatches(const StateMachineContext_t *ctx,
                               uint8_t first,
                               uint8_t second,
                               uint8_t third)
{
    return (ctx->password_count == 3 &&
            ctx->pwd_arr[0] == first &&
            ctx->pwd_arr[1] == second &&
            ctx->pwd_arr[2] == third);
}

static void EnterIdleState(void)
{
    sys_state = STATE_IDLE;
    View_ShowIdle();
}

static void EnterPasswordState(StateMachineContext_t *ctx)
{
    sys_state = STATE_PASSWORD;
    ctx->input_buffer = 0;
    ResetPasswordInput(ctx);
    Keyboard_ClearDisplay();
    TM1729_UpdateView(0.0, 0.0, global_unit_price, FLAG_SETTING);
}

static void EnterSetPriceState(StateMachineContext_t *ctx)
{
    sys_state = STATE_SET_PRICE;
    ctx->input_buffer = 0;
    Keyboard_ClearDisplay();
    TM1729_UpdateView(0.0, 0.0, global_unit_price, FLAG_SETTING);
}

static void EnterPresetState(StateMachineContext_t *ctx)
{
    sys_state = STATE_PRESET;
    preset_type = 0;
    ctx->input_buffer = 0;

    ctx->current_flag = FLAG_YUAN;
    Keyboard_ClearDisplay();
    TM1729_UpdateView(0.0, 0.0, global_unit_price, ctx->current_flag);
}

static void EnterQueryState(void)
{
    sys_state = STATE_QUERY;
    query_mode = 0;
    query_index = 0;
    show_time_flag = 0;

    Keyboard_ClearDisplay();
    TM1729_UpdateView(0.0, 0.0, 0.0, FLAG_NONE);
}

static void StartFuelingFromIdle(void)
{
    sys_state = STATE_FUELING;
    saved_pulses = 0;
    preset_type = 0;
    target_limit = 0.0;
    current_vol = 0.0;
    current_amt = 0.0;
    Pump_Start();
    TM1729_UpdateView(0.0, 0.0, global_unit_price, FLAG_FUELING);
    Keyboard_ClearDisplay();
}

static void StartFuelingFromPreset(StateMachineContext_t *ctx)
{
    if (ctx->input_buffer > 0) {
        if (preset_type == 0) {
            target_limit = (double)ctx->input_buffer;
        } else {
            target_limit = (double)ctx->input_buffer;
        }
    } else {
        target_limit = 0.0;
    }

    sys_state = STATE_FUELING;
    current_vol = 0.0;
    current_amt = 0.0;
    Pump_Start();
    TM1729_UpdateView(0.0, 0.0, global_unit_price, FLAG_FUELING);
}

static void PauseFueling(void)
{
    saved_pulses += Pump_GetCount();
    Pump_Stop();
    sys_state = STATE_PAUSE;
    TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_NONE);
}

static void ResumeFueling(void)
{
    sys_state = STATE_FUELING;
    Pump_Start();
    TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_FUELING);
}

static void StopFuelingAndSave(void)
{
    Pump_Stop();
    saved_pulses += Pump_GetCount();
    current_vol = (double)saved_pulses / PULSE_PER_LITER;
    current_amt = current_vol * global_unit_price;
    Save_Record(current_amt, current_vol);
    sys_state = STATE_IDLE;
    TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_STOP);
    vTaskDelay(pdMS_TO_TICKS(2000));
    View_ShowIdle();
}

static void StopPausedFuelingAndSave(void)
{
    sys_state = STATE_IDLE;
    Save_Record(current_amt, current_vol);
    TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_STOP);

    vTaskDelay(pdMS_TO_TICKS(2000));
    View_ShowIdle();
}

static void HandleFuelingRoundTarget(KeyID_t key)
{
    double next_target = 0.0;
    uint8_t rounding_triggered = 0;

    if (key == KEY_DIGIT_1) {
        next_target = floor(current_amt) + 1.0;
        preset_type = 0;
        rounding_triggered = 1;
    }
    else if (key == KEY_DIGIT_2) {
        next_target = (floor(current_amt / 10.0) + 1.0) * 10.0;
        preset_type = 0;
        rounding_triggered = 1;
    }
    else if (key == KEY_DOT) {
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

static void ShowLatestQueryRecord(void)
{
    if (db_count > 0) {
        uint32_t real_idx = (db_write_idx + FLASH_HISTORY_RECORD_NUM - 1U -
                             (uint32_t)query_index) % FLASH_HISTORY_RECORD_NUM;
        TM1729_UpdateView(history_db[real_idx].volume,
                          history_db[real_idx].amount,
                          global_unit_price, FLAG_NONE);
    }
}

static void UpdateQueryIndex(KeyID_t key)
{
    if (key == KEY_DIGIT_2) {
        if (db_count > 0U && (uint32_t)query_index < (db_count - 1U)) {
            query_index++;
            show_time_flag = 0;
        }
    }
    else if (key == KEY_DIGIT_8) {
        if (query_index > 0) {
            query_index--;
            show_time_flag = 0;
        }
    }
    else if (key == KEY_DIGIT_6) {
        show_time_flag = !show_time_flag;
    }
}

static void UpdateQueryView(void)
{
    if (db_count > 0) {
        uint32_t real_idx = (db_write_idx + FLASH_HISTORY_RECORD_NUM - 1U -
                             (uint32_t)query_index) % FLASH_HISTORY_RECORD_NUM;

        if (show_time_flag) {
            double hour_display = (double)history_db[real_idx].hour;
            double min_display = (double)history_db[real_idx].min;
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
