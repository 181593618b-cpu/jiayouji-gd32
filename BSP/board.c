#include "board.h"
#include "gd32f30x.h"

void Board_LED_Init(void)
{
    rcu_periph_clock_enable(RCU_GPIOC);
    gpio_init(GPIOC, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_13);
    gpio_bit_write(GPIOC, GPIO_PIN_13, RESET);
}
