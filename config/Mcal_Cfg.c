/**
 * @file Mcal_Cfg.c
 * @brief Board configuration for an STM32F407 Discovery-style board:
 *        USART2 (PA2/PA3) at 115200 8N1 on APB1 = 42 MHz, and ADC1 reading
 *        a potentiometer on PA0 (IN0) plus the internal temperature sensor (IN16).
 *
 * This is the only file that knows real base addresses; the drivers take
 * register pointers from here, which is what lets the tests swap in
 * RAM-backed registers.
 */
#include "Mcal_Cfg.h"

static const Uart_ChannelConfigType uartChannels[] = {
    {
        .regs     = (USART_TypeDef *)USART2_BASE,
        .pclkHz   = 42000000u,
        .baudRate = 115200u,
        .parity   = UART_PARITY_NONE,
        .stopBits = UART_STOP_1,
    },
};

const Uart_ConfigType Uart_Config = {
    .channels    = uartChannels,
    .numChannels = (uint8)(sizeof(uartChannels) / sizeof(uartChannels[0])),
};

static const Adc_ChannelConfigType adcChannels[] = {
    [ADC_CH_POT]       = {.hwChannel = 0u,  .sampleTime = ADC_SMP_84},
    [ADC_CH_TEMP_SENS] = {.hwChannel = 16u, .sampleTime = ADC_SMP_480},  /* >= 10 us */
};

const Adc_ConfigType Adc_Config = {
    .regs         = (ADC_TypeDef *)ADC1_BASE,
    .resolution   = ADC_RES_12BIT,
    .channels     = adcChannels,
    .numChannels  = (uint8)(sizeof(adcChannels) / sizeof(adcChannels[0])),
    .timeoutLoops = 10000u,
};
