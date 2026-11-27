/**
 * @file Adc.c
 * @brief Single-conversion ADC driver for STM32F4 with a bounded wait.
 */
#include "Adc.h"
#include "Det.h"

static const Adc_ConfigType *adc_config = NULL_PTR;

static void Adc_SetSampleTime(ADC_TypeDef *regs, uint8 hwChannel, Adc_SampleTimeType smp)
{
    /* 3 bits per channel: SMPR2 holds ch 0..9, SMPR1 holds ch 10..18. */
    if (hwChannel < 10u) {
        uint32 shift = 3u * hwChannel;
        regs->SMPR2 = (regs->SMPR2 & ~(7u << shift)) | ((uint32)smp << shift);
    } else {
        uint32 shift = 3u * (uint32)(hwChannel - 10u);
        regs->SMPR1 = (regs->SMPR1 & ~(7u << shift)) | ((uint32)smp << shift);
    }
}

void Adc_Init(const Adc_ConfigType *config)
{
    if (config == NULL_PTR || config->regs == NULL_PTR || config->channels == NULL_PTR) {
        Det_ReportError(DET_MODULE_ADC, ADC_SID_INIT, ADC_E_PARAM_POINTER);
        return;
    }
    for (uint8 i = 0u; i < config->numChannels; i++) {
        if (config->channels[i].hwChannel > ADC_MAX_HW_CHANNEL) {
            Det_ReportError(DET_MODULE_ADC, ADC_SID_INIT, ADC_E_PARAM_CHANNEL);
            return;
        }
    }

    ADC_TypeDef *regs = config->regs;

    regs->CR2 = 0u;  /* ADON off while configuring */
    regs->CR1 = (regs->CR1 & ~ADC_CR1_RES_MASK) |
                ((uint32)config->resolution << ADC_CR1_RES_POS);
    regs->SQR1 &= ~ADC_SQR1_L_MASK;  /* one conversion in the sequence */

    for (uint8 i = 0u; i < config->numChannels; i++) {
        Adc_SetSampleTime(regs, config->channels[i].hwChannel,
                          config->channels[i].sampleTime);
    }

    regs->CR2 = ADC_CR2_ADON;  /* right-aligned, single conversion */
    adc_config = config;
}

void Adc_DeInit(void)
{
    if (adc_config != NULL_PTR) {
        adc_config->regs->CR2 = 0u;
    }
    adc_config = NULL_PTR;
}

Std_ReturnType Adc_ReadChannel(uint8 channel, uint16 *value)
{
    if (adc_config == NULL_PTR) {
        Det_ReportError(DET_MODULE_ADC, ADC_SID_READ_CHANNEL, ADC_E_UNINIT);
        return E_NOT_OK;
    }
    if (value == NULL_PTR) {
        Det_ReportError(DET_MODULE_ADC, ADC_SID_READ_CHANNEL, ADC_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (channel >= adc_config->numChannels) {
        Det_ReportError(DET_MODULE_ADC, ADC_SID_READ_CHANNEL, ADC_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }

    ADC_TypeDef *regs = adc_config->regs;

    regs->SQR3 = (regs->SQR3 & ~ADC_SQR3_SQ1_MASK) |
                 (uint32)adc_config->channels[channel].hwChannel;
    regs->CR2 |= ADC_CR2_SWSTART;

    /* Never wait forever on hardware: bounded poll, then report. */
    uint32 loops = adc_config->timeoutLoops;
    while ((regs->SR & ADC_SR_EOC) == 0u) {
        if (loops == 0u) {
            Det_ReportError(DET_MODULE_ADC, ADC_SID_READ_CHANNEL, ADC_E_TIMEOUT);
            return E_NOT_OK;
        }
        loops--;
    }

    *value = (uint16)(regs->DR & 0xFFFFu);  /* reading DR clears EOC */
    return E_OK;
}

uint32 Adc_RawToMillivolts(uint16 raw, uint32 vrefMv)
{
    uint32 bits = 12u;
    if (adc_config != NULL_PTR) {
        bits = 12u - (2u * (uint32)adc_config->resolution);
    }
    uint32 fullScale = (1u << bits) - 1u;
    return ((uint32)raw * vrefMv + (fullScale / 2u)) / fullScale;
}
