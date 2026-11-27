/**
 * @file Stm32f4_Regs.h
 * @brief Register layouts for the STM32F4 USART and ADC peripherals
 *        (subset, per RM0090). Kept separate from the drivers so the drivers
 *        can be unit tested on a PC against RAM-backed "registers".
 */
#ifndef STM32F4_REGS_H
#define STM32F4_REGS_H

#include "Std_Types.h"

/* ---- USART ------------------------------------------------------------ */
typedef struct {
    volatile uint32 SR;    /* 0x00 Status          */
    volatile uint32 DR;    /* 0x04 Data            */
    volatile uint32 BRR;   /* 0x08 Baud rate       */
    volatile uint32 CR1;   /* 0x0C Control 1       */
    volatile uint32 CR2;   /* 0x10 Control 2       */
    volatile uint32 CR3;   /* 0x14 Control 3       */
    volatile uint32 GTPR;  /* 0x18 Guard time      */
} USART_TypeDef;

#define USART_SR_PE      (1u << 0)
#define USART_SR_FE      (1u << 1)
#define USART_SR_NF      (1u << 2)
#define USART_SR_ORE     (1u << 3)
#define USART_SR_RXNE    (1u << 5)
#define USART_SR_TC      (1u << 6)
#define USART_SR_TXE     (1u << 7)

#define USART_CR1_RE     (1u << 2)
#define USART_CR1_TE     (1u << 3)
#define USART_CR1_RXNEIE (1u << 5)
#define USART_CR1_TCIE   (1u << 6)
#define USART_CR1_TXEIE  (1u << 7)
#define USART_CR1_PCE    (1u << 10)
#define USART_CR1_M      (1u << 12)
#define USART_CR1_UE     (1u << 13)

#define USART_CR2_STOP_POS  12u
#define USART_CR2_STOP_MASK (3u << USART_CR2_STOP_POS)

/* ---- ADC -------------------------------------------------------------- */
typedef struct {
    volatile uint32 SR;     /* 0x00 Status                    */
    volatile uint32 CR1;    /* 0x04 Control 1                 */
    volatile uint32 CR2;    /* 0x08 Control 2                 */
    volatile uint32 SMPR1;  /* 0x0C Sample time, ch 10..18    */
    volatile uint32 SMPR2;  /* 0x10 Sample time, ch 0..9      */
    volatile uint32 JOFR[4];
    volatile uint32 HTR;
    volatile uint32 LTR;
    volatile uint32 SQR1;   /* 0x2C Regular sequence 1 (length) */
    volatile uint32 SQR2;
    volatile uint32 SQR3;   /* 0x34 Regular sequence 3 (SQ1)    */
    volatile uint32 JSQR;
    volatile uint32 JDR[4];
    volatile uint32 DR;     /* 0x4C Regular data              */
} ADC_TypeDef;

#define ADC_SR_EOC        (1u << 1)
#define ADC_SR_OVR        (1u << 5)

#define ADC_CR1_RES_POS   24u
#define ADC_CR1_RES_MASK  (3u << ADC_CR1_RES_POS)

#define ADC_CR2_ADON      (1u << 0)
#define ADC_CR2_CONT      (1u << 1)
#define ADC_CR2_ALIGN     (1u << 11)
#define ADC_CR2_SWSTART   (1u << 30)

#define ADC_SQR1_L_MASK   (0xFu << 20)
#define ADC_SQR3_SQ1_MASK (0x1Fu)

/* ---- Base addresses (STM32F407) ---------------------------------------- */
#define USART1_BASE  0x40011000u
#define USART2_BASE  0x40004400u
#define USART6_BASE  0x40011400u
#define ADC1_BASE    0x40012000u

#endif /* STM32F4_REGS_H */
