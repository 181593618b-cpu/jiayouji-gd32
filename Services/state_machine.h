#ifndef __STATE_MACHINE_H__
#define __STATE_MACHINE_H__

typedef enum {
    STATE_IDLE = 0,
    STATE_PASSWORD,
    STATE_SET_PRICE,
    STATE_PRESET,
    STATE_FUELING,
    STATE_PAUSE,
    STATE_QUERY
} SystemState_t;

extern volatile SystemState_t sys_state;

void vKeyLogicTask(void *pvParameters);

#endif
