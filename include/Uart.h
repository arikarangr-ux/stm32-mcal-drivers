/**
 * @file Uart.h
 * @brief Interrupt-driven UART driver for STM32F4 USART.
 *
 * Transmit and receive go through ring buffers; the ISR moves bytes between
 * the buffers and the data register, so Uart_Write() never blocks.
 */
#ifndef UART_H
#define UART_H

#include "Std_Types.h"
#include "Stm32f4_Regs.h"

#define UART_TX_BUFFER_SIZE  64u   /* must be a power of two */
#define UART_RX_BUFFER_SIZE  64u   /* must be a power of two */
#define UART_MAX_CHANNELS    2u

/* API service IDs and error codes reported to Det. */
#define UART_SID_INIT        0x00u
#define UART_SID_WRITE       0x01u
#define UART_SID_READ        0x02u
#define UART_SID_ISR         0x03u

#define UART_E_UNINIT        0x01u
#define UART_E_PARAM_POINTER 0x02u
#define UART_E_PARAM_CHANNEL 0x03u
#define UART_E_PARAM_CONFIG  0x04u

typedef enum {
    UART_PARITY_NONE = 0,
    UART_PARITY_EVEN,
    UART_PARITY_ODD
} Uart_ParityType;

typedef enum {
    UART_STOP_1 = 0,
    UART_STOP_2 = 2
} Uart_StopBitsType;

typedef struct {
    USART_TypeDef    *regs;
    uint32            pclkHz;
    uint32            baudRate;
    Uart_ParityType   parity;
    Uart_StopBitsType stopBits;
} Uart_ChannelConfigType;

typedef struct {
    const Uart_ChannelConfigType *channels;
    uint8                         numChannels;
} Uart_ConfigType;

typedef struct {
    uint32 overrunErrors;
    uint32 framingErrors;
    uint32 parityErrors;
    uint32 rxDropped;     /* RX ring buffer full */
} Uart_ErrorCountersType;

void           Uart_Init(const Uart_ConfigType *config);
void           Uart_DeInit(void);

/** Queue up to @p length bytes. Returns how many bytes were accepted. */
uint16         Uart_Write(uint8 channel, const uint8 *data, uint16 length);

/** Copy up to @p maxLength received bytes. Returns how many were copied. */
uint16         Uart_Read(uint8 channel, uint8 *data, uint16 maxLength);

/** Call from USARTx_IRQHandler. */
void           Uart_IrqHandler(uint8 channel);

uint16         Uart_TxPending(uint8 channel);
Uart_ErrorCountersType Uart_GetErrorCounters(uint8 channel);

/** Exposed for testing: BRR value for 16x oversampling. */
uint32         Uart_CalcBrr(uint32 pclkHz, uint32 baudRate);

#endif /* UART_H */
