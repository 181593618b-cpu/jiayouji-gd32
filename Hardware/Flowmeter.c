#include "Flowmeter.h"
#include "gd32f30x.h"
#include "FreeRTOS.h"
#include "task.h"

static volatile uint32_t timer_overflow_count = 0;

void Flowmeter_PrepareClocks(void)
{
    rcu_periph_clock_enable(PUMP_RCU_GPIO);
    rcu_periph_clock_enable(PUMP_RCU_TIMER);
}

void Flowmeter_Init(void)
{
    gpio_init(PUMP_GPIO_PORT, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_50MHZ, PUMP_GPIO_PIN);

    timer_deinit(PUMP_TIMER);

    timer_ic_parameter_struct timer_icinitpara;

    timer_icinitpara.icpolarity  = TIMER_IC_POLARITY_RISING;
    timer_icinitpara.icselection = TIMER_IC_SELECTION_DIRECTTI;
    timer_icinitpara.icprescaler = TIMER_IC_PSC_DIV1;
    timer_icinitpara.icfilter    = 0x0F;

    timer_input_capture_config(PUMP_TIMER, TIMER_CH_0, &timer_icinitpara);
    timer_input_trigger_source_select(PUMP_TIMER, TIMER_SMCFG_TRGSEL_CI0FE0);
    timer_slave_mode_select(PUMP_TIMER, TIMER_SLAVE_MODE_EXTERNAL0);
    timer_autoreload_value_config(PUMP_TIMER, 0xFFFF);

    nvic_irq_enable(TIMER0_UP_IRQn, 1, 0);
    timer_interrupt_enable(PUMP_TIMER, TIMER_INT_UP);

    timer_disable(PUMP_TIMER);
}

void Flowmeter_ResetCount(void)
{
    timer_interrupt_disable(PUMP_TIMER, TIMER_INT_UP);

    timer_overflow_count = 0;
    timer_counter_value_config(PUMP_TIMER, 0);
    timer_flag_clear(PUMP_TIMER, TIMER_FLAG_UP);

    timer_interrupt_enable(PUMP_TIMER, TIMER_INT_UP);
}

void Flowmeter_Enable(void)
{
    timer_enable(PUMP_TIMER);
}

void Flowmeter_Disable(void)
{
    timer_disable(PUMP_TIMER);
}

uint64_t Pump_GetCount(void)
{
    uint64_t overflows;
    uint32_t count_val;

    taskENTER_CRITICAL();

    timer_interrupt_disable(PUMP_TIMER, TIMER_INT_UP);

    overflows = timer_overflow_count;
    count_val = timer_counter_read(PUMP_TIMER);

    if (timer_flag_get(PUMP_TIMER, TIMER_FLAG_UP) == SET)
    {
        overflows++;
        count_val = timer_counter_read(PUMP_TIMER);
    }

    timer_interrupt_enable(PUMP_TIMER, TIMER_INT_UP);

    taskEXIT_CRITICAL();

    return (overflows << 16) | count_val;
}

void TIMER0_UP_IRQHandler(void)
{
    if(timer_interrupt_flag_get(PUMP_TIMER, TIMER_INT_FLAG_UP) != RESET) {
        timer_overflow_count++;
        timer_interrupt_flag_clear(PUMP_TIMER, TIMER_INT_FLAG_UP);
    }
}
