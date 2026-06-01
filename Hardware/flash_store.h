#ifndef __FLASH_STORE_H__
#define __FLASH_STORE_H__

#include <stdint.h>
#include "gd32f30x.h"

#define FLASH_HISTORY_RECORD_NUM    100U

typedef struct {
    uint8_t hour;
    uint8_t min;
    double amount;
    double volume;
} FuelRecord_t;

typedef struct {
    uint32_t write_idx;
    uint32_t count;
    FuelRecord_t records[FLASH_HISTORY_RECORD_NUM];
} FuelStore_t;

typedef enum {
    FLASH_STORE_OK = 0,
    FLASH_STORE_ERROR_PARAM,
    FLASH_STORE_ERROR_INIT,
    FLASH_STORE_ERROR_FLASH,
    FLASH_STORE_ERROR_FULL,
    FLASH_STORE_ERROR_EMPTY,
    FLASH_STORE_ERROR_MUTEX
} FlashStoreStatus_t;

FlashStoreStatus_t Flash_Store_Init(void);
FlashStoreStatus_t Flash_GetLastStatus(void);
uint8_t Flash_History_IsFull(void);
void Flash_Write_History(uint32_t idx, uint32_t cnt, FuelRecord_t *arr);
void Flash_Load_History(uint32_t *idx, uint32_t *cnt, FuelRecord_t *arr);

#endif
