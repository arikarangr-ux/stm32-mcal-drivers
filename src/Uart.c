/**
 * @file Uart.c
 * @brief Interrupt-driven UART driver for STM32F4 USART.
 */
#include "Uart.h"
#include "Det.h"
#include "Reg_Access.h"

#if ((UART_TX_BUFFER_SIZE & (UART_TX_BUFFER_SIZE - 1u)) != 0u) || \
    ((UART_RX_BUFFER_SIZE & (UART_RX_BUFFER_SIZE - 1u)) != 0u)
#error "UART buffer sizes must be powers of two"
#endif

/* The buffers are volatile as well as the indices: a compiler may move an
 * ordinary store past a volatile one, and the ISR must never see a new head
 * before the byte it points at. */
typedef struct {
    volatile uint8  tx[UART_TX_BUFFER_SIZE];
    volatile uint16 txHead;   /* written by Uart_Write  */
    volatile uint16 txTail;   /* written by ISR         */
    volatile uint8  rx[UART_RX_BUFFER_SIZE];
    volatile uint16 rxHead;   /* written by ISR         */
    volatile uint16 rxTail;   /* written by Uart_Read   */
    Uart_ErrorCountersType errors;
} Uart_ChannelStateType;

static const Uart_ConfigType *uart_config = NULL_PTR;
static Uart_ChannelStateType  uart_state[UART_MAX_CHANNELS];

/* ------------------------------------------------------------------------ */

static boolean Uart_CheckChannel(uint8 channel, uint8 apiId)
{
    if (uart_config == NULL_PTR) {
        Det_ReportError(DET_MODULE_UART, apiId, UART_E_UNINIT);
        return FALSE;
    }
    if (channel >= uart_config->numChannels) {
        Det_ReportError(DET_MODULE_UART, apiId, UART_E_PARAM_CHANNEL);
        return FALSE;
    }
    return TRUE;
}

uint32 Uart_CalcBrr(uint32 pclkHz, uint32 baudRate)
{
    /* With 16x oversampling, BRR = fPCLK / baud (mantissa.fraction in
     * 12.4 fixed point), rounded to nearest. */
    return (pclkHz + (baudRate / 2u)) / baudRate;
}

void Uart_Init(const Uart_ConfigType *config)
{
    if (config == NULL_PTR || config->channels == NULL_PTR) {
        Det_ReportError(DET_MODULE_UART, UART_SID_INIT, UART_E_PARAM_POINTER);
        return;
    }
    if (config->numChannels == 0u || config->numChannels > UART_MAX_CHANNELS) {
        Det_ReportError(DET_MODULE_UART, UART_SID_INIT, UART_E_PARAM_CONFIG);
        return;
    }

    for (uint8 ch = 0u; ch < config->numChannels; ch++) {
        const Uart_ChannelConfigType *cfg = &config->channels[ch];
        if (cfg->regs == NULL_PTR || cfg->baudRate == 0u || cfg->pclkHz == 0u) {
            Det_ReportError(DET_MODULE_UART, UART_SID_INIT, UART_E_PARAM_CONFIG);
            return;
        }
    }

    for (uint8 ch = 0u; ch < config->numChannels; ch++) {
        const Uart_ChannelConfigType *cfg  = &config->channels[ch];
        USART_TypeDef                *regs = cfg->regs;
        Uart_ChannelStateType        *st   = &uart_state[ch];

        st->txHead = 0u; st->txTail = 0u;
        st->rxHead = 0u; st->rxTail = 0u;
        st->errors.overrunErrors = 0u;
        st->errors.framingErrors = 0u;
        st->errors.parityErrors  = 0u;
        st->errors.rxDropped     = 0u;

        REG_WRITE(regs->CR1, 0u);  /* disable while configuring */
        REG_WRITE(regs->BRR, Uart_CalcBrr(cfg->pclkHz, cfg->baudRate));
        REG_WRITE(regs->CR2, (REG_READ(regs->CR2) & ~USART_CR2_STOP_MASK) |
                             ((uint32)cfg->stopBits << USART_CR2_STOP_POS));

        uint32 cr1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;
        if (cfg->parity != UART_PARITY_NONE) {
            /* Parity takes the MSB, so use 9-bit words to keep 8 data bits. */
            cr1 |= USART_CR1_PCE | USART_CR1_M;
            if (cfg->parity == UART_PARITY_ODD) {
                cr1 |= (1u << 9); /* PS */
            }
        }
        REG_WRITE(regs->CR1, cr1 | USART_CR1_UE);
    }

    uart_config = config;
}

void Uart_DeInit(void)
{
    if (uart_config != NULL_PTR) {
        for (uint8 ch = 0u; ch < uart_config->numChannels; ch++) {
            REG_WRITE(uart_config->channels[ch].regs->CR1, 0u);
        }
    }
    uart_config = NULL_PTR;
}

uint16 Uart_Write(uint8 channel, const uint8 *data, uint16 length)
{
    if (Uart_CheckChannel(channel, UART_SID_WRITE) == FALSE) {
        return 0u;
    }
    if (data == NULL_PTR) {
        Det_ReportError(DET_MODULE_UART, UART_SID_WRITE, UART_E_PARAM_POINTER);
        return 0u;
    }

    Uart_ChannelStateType *st = &uart_state[channel];
    uint16 written = 0u;

    while (written < length) {
        uint16 next = (uint16)((st->txHead + 1u) & (UART_TX_BUFFER_SIZE - 1u));
        if (next == st->txTail) {
            break; /* buffer full: caller retries with the rest */
        }
        st->tx[st->txHead] = data[written];
        st->txHead = next;
        written++;
    }

    if (written > 0u) {
        /* The ISR feeds DR while TXE is set and the ring is non-empty. */
        USART_TypeDef *regs = uart_config->channels[channel].regs;
        REG_WRITE(regs->CR1, REG_READ(regs->CR1) | USART_CR1_TXEIE);
    }
    return written;
}

uint16 Uart_Read(uint8 channel, uint8 *data, uint16 maxLength)
{
    if (Uart_CheckChannel(channel, UART_SID_READ) == FALSE) {
        return 0u;
    }
    if (data == NULL_PTR) {
        Det_ReportError(DET_MODULE_UART, UART_SID_READ, UART_E_PARAM_POINTER);
        return 0u;
    }

    Uart_ChannelStateType *st = &uart_state[channel];
    uint16 count = 0u;

    while (count < maxLength && st->rxTail != st->rxHead) {
        data[count] = st->rx[st->rxTail];
        st->rxTail  = (uint16)((st->rxTail + 1u) & (UART_RX_BUFFER_SIZE - 1u));
        count++;
    }
    return count;
}

void Uart_IrqHandler(uint8 channel)
{
    if (Uart_CheckChannel(channel, UART_SID_ISR) == FALSE) {
        return;
    }

    USART_TypeDef         *regs = uart_config->channels[channel].regs;
    Uart_ChannelStateType *st   = &uart_state[channel];
    uint32 sr = REG_READ(regs->SR);

    /* RX path. Reading SR then DR also clears ORE/FE/PE on STM32F4. */
    if ((sr & (USART_SR_RXNE | USART_SR_ORE)) != 0u) {
        uint8 byte = (uint8)(REG_READ(regs->DR) & 0xFFu);

        if ((sr & USART_SR_ORE) != 0u) { st->errors.overrunErrors++; }
        if ((sr & USART_SR_FE) != 0u)  { st->errors.framingErrors++; }
        if ((sr & USART_SR_PE) != 0u)  { st->errors.parityErrors++; }

        if ((sr & (USART_SR_FE | USART_SR_PE)) == 0u && (sr & USART_SR_RXNE) != 0u) {
            uint16 next = (uint16)((st->rxHead + 1u) & (UART_RX_BUFFER_SIZE - 1u));
            if (next != st->rxTail) {
                st->rx[st->rxHead] = byte;
                st->rxHead = next;
            } else {
                st->errors.rxDropped++;
            }
        }
    }

    /* TX path. */
    if ((REG_READ(regs->CR1) & USART_CR1_TXEIE) != 0u && (sr & USART_SR_TXE) != 0u) {
        if (st->txTail != st->txHead) {
            REG_WRITE(regs->DR, st->tx[st->txTail]);
            st->txTail = (uint16)((st->txTail + 1u) & (UART_TX_BUFFER_SIZE - 1u));
        }
        if (st->txTail == st->txHead) {
            REG_WRITE(regs->CR1, REG_READ(regs->CR1) & ~USART_CR1_TXEIE); /* nothing left to send */
        }
    }
}

uint16 Uart_TxPending(uint8 channel)
{
    if (Uart_CheckChannel(channel, UART_SID_WRITE) == FALSE) {
        return 0u;
    }
    const Uart_ChannelStateType *st = &uart_state[channel];
    return (uint16)((st->txHead - st->txTail) & (UART_TX_BUFFER_SIZE - 1u));
}

Uart_ErrorCountersType Uart_GetErrorCounters(uint8 channel)
{
    Uart_ErrorCountersType none = {0u, 0u, 0u, 0u};
    if (Uart_CheckChannel(channel, UART_SID_READ) == FALSE) {
        return none;
    }
    return uart_state[channel].errors;
}
