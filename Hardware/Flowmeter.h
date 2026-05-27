#ifndef __FLOWMETER_H__
#define __FLOWMETER_H__

#include <stdint.h>
#include "gd32f30x.h"

#define PULSE_PER_LITER  150000.0f

#define PUMP_TIMER       TIMER0
#define PUMP_RCU_TIMER   RCU_TIMER0
#define PUMP_RCU_GPIO    RCU_GPIOA
#define PUMP_GPIO_PORT   GPIOA
#define PUMP_GPIO_PIN    GPIO_PIN_8

void Flowmeter_PrepareClocks(void);
void Flowmeter_Init(void);
void Flowmeter_ResetCount(void);
void Flowmeter_Enable(void);
void Flowmeter_Disable(void);
uint64_t Pump_GetCount(void);

#endif
