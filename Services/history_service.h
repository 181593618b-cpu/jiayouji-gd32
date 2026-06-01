#ifndef __HISTORY_SERVICE_H__
#define __HISTORY_SERVICE_H__

#include <stdint.h>
#include "flash_store.h"

extern FuelRecord_t history_db[FLASH_HISTORY_RECORD_NUM];
extern uint32_t db_write_idx;
extern uint32_t db_count;

extern int8_t query_index;
extern uint8_t query_mode;
extern uint8_t show_time_flag;

void Save_Record(double amt, double vol);
void Clear_System_Data(void);

#endif
