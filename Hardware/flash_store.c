#include "flash_store.h"
#include "ext_flash_store.h"
#include "fueling_service.h"
#include "FreeRTOS.h"
#include "task.h"
#include <string.h>

static FlashStoreStatus_t s_last_status = FLASH_STORE_OK;

static FlashStoreStatus_t Flash_MapStatus(ExtFlashStoreStatus_t status);
static void Flash_SetLastStatus(FlashStoreStatus_t status);
static uint32_t Flash_GetLatestIndex(uint32_t idx);

FlashStoreStatus_t Flash_Store_Init(void)
{
    FlashStoreStatus_t status;

    status = Flash_MapStatus(ExtFlashStore_Init());
    Flash_SetLastStatus(status);
    return status;
}

FlashStoreStatus_t Flash_GetLastStatus(void)
{
    FlashStoreStatus_t ext_status = Flash_MapStatus(ExtFlashStore_GetLastStatus());

    if (ext_status != FLASH_STORE_OK) {
        s_last_status = ext_status;
    }

    return s_last_status;
}

uint8_t Flash_History_IsFull(void)
{
    uint8_t is_full = ExtFlashStore_IsFull();
    Flash_SetLastStatus(Flash_MapStatus(ExtFlashStore_GetLastStatus()));
    return is_full;
}

void Flash_Write_History(uint32_t idx, uint32_t cnt, FuelRecord_t *arr)
{
    ExtFlashHistoryRecord_t record;
    ExtFlashStoreStatus_t ext_status;
    uint32_t latest_index;

    if (cnt == 0U) {
        Flash_SetLastStatus(Flash_MapStatus(ExtFlashStore_EraseHistory()));
        return;
    }

    if (arr == NULL) {
        Flash_SetLastStatus(FLASH_STORE_ERROR_PARAM);
        return;
    }

    latest_index = Flash_GetLatestIndex(idx);

    memset(&record, 0, sizeof(record));
    record.record_id = EXT_FLASH_RECORD_EMPTY_ID;
    record.timestamp = (uint32_t)xTaskGetTickCount();
    record.pulse_count = saved_pulses;
    record.amount_money = arr[latest_index].amount;
    record.amount_liter = arr[latest_index].volume;
    record.unit_price = global_unit_price;
    record.status = EXT_FLASH_RECORD_STATUS_NORMAL;
    record.hour = arr[latest_index].hour;
    record.min = arr[latest_index].min;

    ext_status = ExtFlashStore_SaveRecord(&record);
    Flash_SetLastStatus(Flash_MapStatus(ext_status));
}

void Flash_Load_History(uint32_t *idx, uint32_t *cnt, FuelRecord_t *arr)
{
    ExtFlashStoreStatus_t ext_status;
    uint32_t record_count;
    uint32_t i;

    if (idx == NULL || cnt == NULL || arr == NULL) {
        Flash_SetLastStatus(FLASH_STORE_ERROR_PARAM);
        return;
    }

    *idx = 0;
    *cnt = 0;
    memset(arr, 0, sizeof(FuelRecord_t) * FLASH_HISTORY_RECORD_NUM);

    ext_status = ExtFlashStore_Init();
    if (ext_status != EXT_FLASH_STORE_OK) {
        Flash_SetLastStatus(Flash_MapStatus(ext_status));
        return;
    }

    record_count = ExtFlashStore_GetRecordCount();
    if (record_count > FLASH_HISTORY_RECORD_NUM) {
        record_count = FLASH_HISTORY_RECORD_NUM;
    }

    for (i = 0; i < record_count; i++) {
        ExtFlashHistoryRecord_t record;

        ext_status = ExtFlashStore_ReadRecord(i, &record);
        if (ext_status != EXT_FLASH_STORE_OK) {
            Flash_SetLastStatus(Flash_MapStatus(ext_status));
            return;
        }

        arr[i].hour = record.hour;
        arr[i].min = record.min;
        arr[i].amount = record.amount_money;
        arr[i].volume = record.amount_liter;
    }

    *cnt = record_count;
    *idx = (record_count >= FLASH_HISTORY_RECORD_NUM) ? 0U : record_count;
    Flash_SetLastStatus(FLASH_STORE_OK);
}

static FlashStoreStatus_t Flash_MapStatus(ExtFlashStoreStatus_t status)
{
    switch (status) {
        case EXT_FLASH_STORE_OK:
            return FLASH_STORE_OK;
        case EXT_FLASH_STORE_ERROR_PARAM:
            return FLASH_STORE_ERROR_PARAM;
        case EXT_FLASH_STORE_ERROR_INIT:
            return FLASH_STORE_ERROR_INIT;
        case EXT_FLASH_STORE_ERROR_FLASH:
            return FLASH_STORE_ERROR_FLASH;
        case EXT_FLASH_STORE_ERROR_FULL:
            return FLASH_STORE_ERROR_FULL;
        case EXT_FLASH_STORE_ERROR_EMPTY:
            return FLASH_STORE_ERROR_EMPTY;
        case EXT_FLASH_STORE_ERROR_MUTEX:
            return FLASH_STORE_ERROR_MUTEX;
        default:
            return FLASH_STORE_ERROR_FLASH;
    }
}

static void Flash_SetLastStatus(FlashStoreStatus_t status)
{
    s_last_status = status;
}

static uint32_t Flash_GetLatestIndex(uint32_t idx)
{
    if (idx == 0U) {
        return FLASH_HISTORY_RECORD_NUM - 1U;
    }

    return (idx - 1U) % FLASH_HISTORY_RECORD_NUM;
}
