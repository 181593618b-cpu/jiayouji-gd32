#ifndef __EXT_FLASH_STORE_H__
#define __EXT_FLASH_STORE_H__

#include <stdint.h>

#define EXT_FLASH_HISTORY_BASE_ADDR      0x000000U
#define EXT_FLASH_HISTORY_MAX_RECORDS   100U
#define EXT_FLASH_RECORD_EMPTY_ID        0xFFFFFFFFU
#define EXT_FLASH_RECORD_STATUS_NORMAL   0U

typedef enum {
    EXT_FLASH_STORE_OK = 0,
    EXT_FLASH_STORE_ERROR_PARAM,
    EXT_FLASH_STORE_ERROR_INIT,
    EXT_FLASH_STORE_ERROR_FLASH,
    EXT_FLASH_STORE_ERROR_FULL,
    EXT_FLASH_STORE_ERROR_EMPTY,
    EXT_FLASH_STORE_ERROR_MUTEX
} ExtFlashStoreStatus_t;

typedef struct {
    uint32_t record_id;
    uint32_t timestamp;
    uint64_t pulse_count;
    double amount_money;
    double amount_liter;
    double unit_price;
    uint32_t status;
    uint8_t hour;
    uint8_t min;
    uint8_t reserved[2];
} ExtFlashHistoryRecord_t;

ExtFlashStoreStatus_t ExtFlashStore_Init(void);
ExtFlashStoreStatus_t ExtFlashStore_SaveRecord(const ExtFlashHistoryRecord_t *record);
ExtFlashStoreStatus_t ExtFlashStore_ReadRecord(uint32_t index, ExtFlashHistoryRecord_t *record);
ExtFlashStoreStatus_t ExtFlashStore_ReadRecordAtAddress(uint32_t addr, ExtFlashHistoryRecord_t *record);
ExtFlashStoreStatus_t ExtFlashStore_FindLatestRecord(ExtFlashHistoryRecord_t *record);
ExtFlashStoreStatus_t ExtFlashStore_EraseHistory(void);
ExtFlashStoreStatus_t ExtFlashStore_GetLastStatus(void);
uint32_t ExtFlashStore_GetRecordCount(void);
uint8_t ExtFlashStore_IsFull(void);

#endif
