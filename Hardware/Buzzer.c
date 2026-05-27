#include "Buzzer.h"
#include "Delay.h"


void Buzzer_Init(void)
{
    // 使能GPIOB时钟
    rcu_periph_clock_enable(RCU_GPIOB);
    // 配置PB1为推挽输出，速度50MHz
    gpio_init(GPIOB, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_1);
    // 初始低电平（关闭蜂鸣器）
    gpio_bit_reset(GPIOB, GPIO_PIN_1);

}


void Buzzer_On(void)
{
    for (uint16_t i = 0; i < 3; i++)
    {
        gpio_bit_set(GPIOB, GPIO_PIN_1);
        delay_ms(100);
        gpio_bit_reset(GPIOB, GPIO_PIN_1);
        delay_ms(100);
    }

}




