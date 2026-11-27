/**
 * @file Adc.h
 * @brief Single-conversion ADC driver for STM32F4 with a bounded wait.
 */
#ifndef ADC_H
#define ADC_H

#include "Std_Types.h"
#include "Stm32f4_Regs.h"

#define ADC_SID_INIT          0x00u
#define ADC_SID_READ_CHANNEL  0x01u

#define ADC_E_UNINIT          0x0Au
#define ADC_E_PARAM_POINTER   0x14u
#define ADC_E_PARAM_CHANNEL   0x15u
#define ADC_E_TIMEOUT         0x20u

#define ADC_MAX_HW_CHANNEL    18u

typedef enum {
    ADC_RES_12BIT = 0,
    ADC_RES_10BIT = 1,
    ADC_RES_8BIT  = 2,
    ADC_RES_6BIT  = 3
} Adc_ResolutionType;

/** SMPx encoding: 0 = 3 cycles ... 7 = 480 cycles. */
typedef enum {
    ADC_SMP_3   = 0, ADC_SMP_15  = 1, ADC_SMP_28  = 2, ADC_SMP_56  = 3,
    ADC_SMP_84  = 4, ADC_SMP_112 = 5, ADC_SMP_144 = 6, ADC_SMP_480 = 7
} Adc_SampleTimeType;

typedef struct {
    uint8              hwChannel;   /* 0..18 */
    Adc_SampleTimeType sampleTime;
} Adc_ChannelConfigType;

typedef struct {
    ADC_TypeDef                 *regs;
    Adc_ResolutionType           resolution;
    const Adc_ChannelConfigType *channels;
    uint8                        numChannels;
    uint32                       timeoutLoops;  /* polls before giving up */
} Adc_ConfigType;

void           Adc_Init(const Adc_ConfigType *config);
void           Adc_DeInit(void);

/**
 * @brief Convert one logical channel and return the raw result.
 * @return E_OK, or E_NOT_OK on bad arguments or conversion timeout.
 */
Std_ReturnType Adc_ReadChannel(uint8 channel, uint16 *value);

/** Convert a raw reading to millivolts for the configured resolution. */
uint32         Adc_RawToMillivolts(uint16 raw, uint32 vrefMv);

#endif /* ADC_H */
