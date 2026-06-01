#include "history_service.h"
#include <string.h>

FuelRecord_t history_db[FLASH_HISTORY_RECORD_NUM];
uint32_t db_write_idx = 0;
uint32_t db_count = 0;

int8_t  query_index = 0;
uint8_t query_mode = 0;
uint8_t show_time_flag = 0;

void Save_Record(double amt, double vol)
{
    history_db[db_write_idx].amount = amt;
    history_db[db_write_idx].volume = vol;
    history_db[db_write_idx].hour = 12;
    history_db[db_write_idx].min  = 30 + db_write_idx;

    db_write_idx++;
    if (db_write_idx >= FLASH_HISTORY_RECORD_NUM) db_write_idx = 0;
    if (db_count < FLASH_HISTORY_RECORD_NUM) db_count++;

    Flash_Write_History(db_write_idx, db_count, history_db);
}

void Clear_System_Data(void)
{
    memset(history_db, 0, sizeof(history_db));
    db_write_idx = 0;
    db_count = 0;

    Flash_Write_History(0, 0, history_db);
}
