#ifndef __KEYBOARD_H__
#define __KEYBOARD_H__

#include <stdint.h>
#include "gd32f30x.h"
#include "FreeRTOS.h"
#include "semphr.h"

/* Shared TM1721 bus mutex defined by app_tasks.c. */
extern SemaphoreHandle_t xTM1721Mutex;

extern uint8_t CONFIRM_FLAG;
extern uint8_t MODE_FLAG;
extern uint8_t SETTING_FLAG;

void TM1721_Init(void);
void TM1721_ReadKeys_raw(uint8_t keybuf[3]);
void TM1721_DisplayDigits(const uint8_t buf[5]);
uint8_t TM1721_DigitCode(uint8_t digit);

void Keyboard_ClearDisplay(void);
void Keyboard_AddDigit(uint8_t digit);
void Keyboard_DisplayAtPos(uint8_t pos, uint8_t digit);
void Keyboard_AddDot(void);

void tm_delay_us(uint32_t us);

#endif
