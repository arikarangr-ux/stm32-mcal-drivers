/**
 * @file main.c
 * @brief Example application: read the potentiometer and print millivolts
 *        over the debug UART every ~100 ms.
 *
 * Clock, GPIO alternate-function and NVIC setup are board-specific and left
 * to the startup code / CubeMX init (see README).
 */
#include "Mcal_Cfg.h"

static void delay(volatile uint32 loops)
{
    while (loops-- > 0u) { }
}

static uint16 format_mv(uint32 mv, uint8 *buf)
{
    const uint8 prefix[] = "POT=";
    uint16 n = 0u;
    for (uint16 i = 0u; prefix[i] != 0u; i++) { buf[n++] = prefix[i]; }

    uint8 digits[10];
    uint16 d = 0u;
    do { digits[d++] = (uint8)('0' + (mv % 10u)); mv /= 10u; } while (mv > 0u);
    while (d > 0u) { buf[n++] = digits[--d]; }

    buf[n++] = 'm'; buf[n++] = 'V'; buf[n++] = '\r'; buf[n++] = '\n';
    return n;
}

void USART2_IRQHandler(void)
{
    Uart_IrqHandler(UART_CH_DEBUG);
}

int main(void)
{
    Uart_Init(&Uart_Config);
    Adc_Init(&Adc_Config);

    for (;;) {
        uint16 raw;
        if (Adc_ReadChannel(ADC_CH_POT, &raw) == E_OK) {
            uint8  line[24];
            uint16 len = format_mv(Adc_RawToMillivolts(raw, 3300u), line);
            (void)Uart_Write(UART_CH_DEBUG, line, len);
        }
        delay(1000000u);
    }
}
