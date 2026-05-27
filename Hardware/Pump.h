#ifndef __PUMP_H__
#define __PUMP_H__

#include <stdint.h>
#include "gd32f30x.h"

#define MOTOR_RCU        RCU_GPIOB
#define MOTOR_PORT       GPIOB
#define MOTOR_PIN        GPIO_PIN_3

void Pump_Init(void);
void Pump_Start(void);
void Pump_Stop(void);

#endif
