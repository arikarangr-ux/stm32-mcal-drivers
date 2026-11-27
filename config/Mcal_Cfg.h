#ifndef MCAL_CFG_H
#define MCAL_CFG_H

#include "Uart.h"
#include "Adc.h"

#define UART_CH_DEBUG      0u

#define ADC_CH_POT         0u
#define ADC_CH_TEMP_SENS   1u

extern const Uart_ConfigType Uart_Config;
extern const Adc_ConfigType  Adc_Config;

#endif /* MCAL_CFG_H */
