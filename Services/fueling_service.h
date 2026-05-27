#ifndef __FUELING_SERVICE_H__
#define __FUELING_SERVICE_H__

#include <stdint.h>

extern volatile double global_unit_price;
extern volatile double current_vol;
extern volatile double current_amt;
extern volatile uint64_t saved_pulses;
extern volatile double target_limit;
extern volatile uint8_t preset_type;

void vFuelMonitorTask(void *pvParameters);

#endif
