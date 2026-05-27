#include "keyboard.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#define TM1721_STB_PORT    GPIOA
#define TM1721_STB_PIN     GPIO_PIN_3
#define TM1721_CLK_PORT    GPIOA
#define TM1721_CLK_PIN     GPIO_PIN_4
#define TM1721_DIO_PORT    GPIOA
#define TM1721_DIO_PIN     GPIO_PIN_5

#define BLANK 0x00

uint8_t CONFIRM_FLAG = 0;
uint8_t MODE_FLAG = 1;
uint8_t SETTING_FLAG = 0;

static const uint8_t Smg[11] = {
    0xFA, 0x0A, 0xBC, 0x9E, 0x4E, 0xD6, 0xF6, 0x8A, 0xFE, 0xCE, 0x00
};

static uint8_t displayDigits_local[5] = { BLANK, BLANK, BLANK, BLANK, BLANK };
static uint8_t digitCount_local = 0;

static inline void STB_Out(int a){ if(a) gpio_bit_set(TM1721_STB_PORT, TM1721_STB_PIN); else gpio_bit_reset(TM1721_STB_PORT, TM1721_STB_PIN); }
static inline void CLK_Out(int a){ if(a) gpio_bit_set(TM1721_CLK_PORT, TM1721_CLK_PIN); else gpio_bit_reset(TM1721_CLK_PORT, TM1721_CLK_PIN); }
static inline void DIO_Out(int a){ if(a) gpio_bit_set(TM1721_DIO_PORT, TM1721_DIO_PIN); else gpio_bit_reset(TM1721_DIO_PORT, TM1721_DIO_PIN); }

void tm_delay_us(uint32_t us)
{
    volatile uint32_t n = us * 40ul;
    while(n--) { __NOP(); }
}

void set_dio_input(void)
{
    gpio_init(TM1721_DIO_PORT, GPIO_MODE_IPU, GPIO_OSPEED_50MHZ, TM1721_DIO_PIN);
}

void set_dio_output(void)
{
    gpio_init(TM1721_DIO_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, TM1721_DIO_PIN);
}

void TM1721_Init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    gpio_init(TM1721_DIO_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, TM1721_DIO_PIN);
    gpio_bit_set(TM1721_DIO_PORT, TM1721_DIO_PIN);
    gpio_init(TM1721_STB_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, TM1721_STB_PIN);
    gpio_bit_set(TM1721_STB_PORT, TM1721_STB_PIN);
    gpio_init(TM1721_CLK_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, TM1721_CLK_PIN);
    gpio_bit_set(TM1721_CLK_PORT, TM1721_CLK_PIN);
}

void write_8bit(uint8_t dat)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        CLK_Out(0);
        if (dat & 0x01) DIO_Out(1);
        else DIO_Out(0);
        tm_delay_us(2);
        CLK_Out(1);
        dat >>= 1;
    }
    CLK_Out(0);
    DIO_Out(0);
}

void write_command(uint8_t Cmd)
{
    STB_Out(1);
    tm_delay_us(2);
    STB_Out(0);
    write_8bit(Cmd);
}

void TM1721_ReadKeys_raw(uint8_t keybuf[3])
{
    write_command(0x42);
    DIO_Out(1);
    set_dio_input();

    for (uint8_t j = 0; j < 3; j++)
    {
        keybuf[j] = 0;
        for (uint8_t i = 0; i < 8; i++)
        {
            CLK_Out(0);
            keybuf[j] >>= 1;
            CLK_Out(1);
            if (gpio_input_bit_get(TM1721_DIO_PORT, TM1721_DIO_PIN) == SET)
                keybuf[j] |= 0x80;
            tm_delay_us(2);
        }
        tm_delay_us(2);
    }
    set_dio_output();
    CLK_Out(0);
    DIO_Out(0);
    STB_Out(1);
}

void TM1721_DisplayDigits(const uint8_t buf[5])
{
    extern SemaphoreHandle_t xTM1721Mutex;
    if (xTM1721Mutex) {
        if (xSemaphoreTake(xTM1721Mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
    }

    write_command(0x3F);

    for (uint8_t i = 0; i < 5; i++)
    {
        write_command(0x44);
        write_command(0xC0 + i);
        write_8bit(buf[i]);
        STB_Out(1);
        tm_delay_us(2);
    }

    write_command(0x97);
    STB_Out(1);

    if (xTM1721Mutex) {
        xSemaphoreGive(xTM1721Mutex);
    }
}

uint8_t TM1721_DigitCode(uint8_t digit)
{
    if (digit <= 9) return Smg[digit];
    return Smg[10];
}

void Keyboard_ClearDisplay(void)
{
    for (uint8_t i = 0; i < 5; i++) displayDigits_local[i] = BLANK;
    digitCount_local = 0;
    TM1721_DisplayDigits(displayDigits_local);
}

void Keyboard_AddDigit(uint8_t digit)
{
    uint8_t seg = TM1721_DigitCode(digit);

    if (digitCount_local >= 5) {
        for (uint8_t i = 0; i < 5; i++) displayDigits_local[i] = BLANK;
        digitCount_local = 0;
    }

    displayDigits_local[4] = displayDigits_local[3];
    displayDigits_local[3] = displayDigits_local[2];
    displayDigits_local[2] = displayDigits_local[1];
    displayDigits_local[1] = displayDigits_local[0];
    displayDigits_local[0] = seg;

    digitCount_local++;
    TM1721_DisplayDigits(displayDigits_local);
}

void Keyboard_DisplayAtPos(uint8_t pos, uint8_t digit)
{
    if (pos > 4) return;
    uint8_t seg = TM1721_DigitCode(digit);
    displayDigits_local[pos] = seg;
    TM1721_DisplayDigits(displayDigits_local);
}

void Keyboard_AddDot(void)
{
    displayDigits_local[0] |= 0x01;

    TM1721_DisplayDigits(displayDigits_local);
}
