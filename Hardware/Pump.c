#include "Pump.h"
#include "Flowmeter.h"

static void Motor_Control(uint8_t state)
{
    if(state) gpio_bit_set(MOTOR_PORT, MOTOR_PIN);
    else      gpio_bit_reset(MOTOR_PORT, MOTOR_PIN);
}

void Pump_Init(void)
{
    Flowmeter_PrepareClocks();

    rcu_periph_clock_enable(MOTOR_RCU);
    rcu_periph_clock_enable(RCU_AF);

    gpio_pin_remap_config(GPIO_SWJ_SWDPENABLE_REMAP, ENABLE);

    gpio_init(MOTOR_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, MOTOR_PIN);
    Motor_Control(0);

    Flowmeter_Init();
}

void Pump_Start(void)
{
    Flowmeter_ResetCount();
    Motor_Control(1);
    Flowmeter_Enable();
}

void Pump_Stop(void)
{
    Motor_Control(0);
    Flowmeter_Disable();
}
