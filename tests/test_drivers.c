/**
 * @file test_drivers.c
 * @brief Host unit tests: the drivers run against RAM-backed register
 *        structs, and the tests play the role of the hardware.
 */
#include "Uart.h"
#include "Adc.h"
#include "Det.h"

#include <stdio.h>
#include <string.h>

static int tests_run;
static int tests_failed;

#define CHECK(cond)                                                          \
    do {                                                                     \
        tests_run++;                                                         \
        if (!(cond)) {                                                       \
            tests_failed++;                                                  \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                    \
    } while (0)

/* ---- Fake hardware ------------------------------------------------------ */

static USART_TypeDef fakeUsart;
static ADC_TypeDef   fakeAdc;

static Uart_ChannelConfigType uartCh[] = {
    {&fakeUsart, 84000000u, 115200u, UART_PARITY_NONE, UART_STOP_1},
};
static const Uart_ConfigType uartCfg = {uartCh, 1u};

static const Adc_ChannelConfigType adcCh[] = {
    {0u,  ADC_SMP_84},
    {16u, ADC_SMP_480},
};
static Adc_ConfigType adcCfg = {&fakeAdc, ADC_RES_12BIT, adcCh, 2u, 100u};

static void reset_all(void)
{
    Uart_DeInit();
    Adc_DeInit();
    memset(&fakeUsart, 0, sizeof(fakeUsart));
    memset(&fakeAdc, 0, sizeof(fakeAdc));
    Det_Reset();
}

/* Simulate the shift register: TXE set means DR is free; returns the byte
 * the ISR wrote, or -1 if it wrote nothing. */
static int hw_drain_one(void)
{
    fakeUsart.SR = USART_SR_TXE;
    fakeUsart.DR = 0xFFFFu;
    Uart_IrqHandler(0u);
    return (fakeUsart.DR == 0xFFFFu) ? -1 : (int)fakeUsart.DR;
}

static void hw_receive(uint8 byte, uint32 extraFlags)
{
    fakeUsart.SR = USART_SR_RXNE | extraFlags;
    fakeUsart.DR = byte;
    Uart_IrqHandler(0u);
}

/* ---- UART tests --------------------------------------------------------- */

static void test_uart_brr_values(void)
{
    /* RM0090 table: 84 MHz / 115200 -> USARTDIV 45.5625 -> 0x2D9 */
    CHECK(Uart_CalcBrr(84000000u, 115200u) == 0x2D9u);
    /* 42 MHz / 9600 -> 273.4375 -> 0x1117 */
    CHECK(Uart_CalcBrr(42000000u, 9600u) == 0x1117u);
}

static void test_uart_init_configures_registers(void)
{
    reset_all();
    Uart_Init(&uartCfg);
    CHECK(fakeUsart.BRR == 0x2D9u);
    CHECK((fakeUsart.CR1 & USART_CR1_UE) != 0u);
    CHECK((fakeUsart.CR1 & USART_CR1_TE) != 0u);
    CHECK((fakeUsart.CR1 & USART_CR1_RE) != 0u);
    CHECK((fakeUsart.CR1 & USART_CR1_RXNEIE) != 0u);
    CHECK((fakeUsart.CR1 & USART_CR1_PCE) == 0u);
    CHECK(Det_GetErrorCount() == 0u);
}

static void test_uart_even_parity_uses_9bit_words(void)
{
    reset_all();
    /* Static, like a real generated config: the driver keeps the pointer. */
    static Uart_ChannelConfigType ch;
    static Uart_ConfigType cfg;
    ch = uartCh[0];
    ch.parity = UART_PARITY_EVEN;
    cfg.channels = &ch;
    cfg.numChannels = 1u;
    Uart_Init(&cfg);
    CHECK((fakeUsart.CR1 & USART_CR1_PCE) != 0u);
    CHECK((fakeUsart.CR1 & USART_CR1_M) != 0u);
    CHECK((fakeUsart.CR1 & (1u << 9)) == 0u);
}

static void test_uart_write_is_sent_by_isr_in_order(void)
{
    reset_all();
    Uart_Init(&uartCfg);
    const uint8 msg[] = "Hello";
    CHECK(Uart_Write(0u, msg, 5u) == 5u);
    CHECK((fakeUsart.CR1 & USART_CR1_TXEIE) != 0u);
    CHECK(Uart_TxPending(0u) == 5u);

    char out[6] = {0};
    for (int i = 0; i < 5; i++) {
        out[i] = (char)hw_drain_one();
    }
    CHECK(strcmp(out, "Hello") == 0);
    CHECK(Uart_TxPending(0u) == 0u);
    CHECK((fakeUsart.CR1 & USART_CR1_TXEIE) == 0u); /* interrupt switched off */
    CHECK(hw_drain_one() == -1);
}

static void test_uart_write_stops_when_buffer_full(void)
{
    reset_all();
    Uart_Init(&uartCfg);
    uint8 big[100];
    memset(big, 'x', sizeof(big));
    /* Ring buffer keeps one slot free to tell full from empty. */
    CHECK(Uart_Write(0u, big, 100u) == UART_TX_BUFFER_SIZE - 1u);
    hw_drain_one();
    CHECK(Uart_Write(0u, big, 100u) == 1u);
}

static void test_uart_receive_and_read(void)
{
    reset_all();
    Uart_Init(&uartCfg);
    hw_receive('O', 0u);
    hw_receive('K', 0u);
    uint8 buf[8];
    CHECK(Uart_Read(0u, buf, sizeof(buf)) == 2u);
    CHECK(buf[0] == 'O' && buf[1] == 'K');
    CHECK(Uart_Read(0u, buf, sizeof(buf)) == 0u);
}

static void test_uart_rx_errors_counted_and_bad_bytes_dropped(void)
{
    reset_all();
    Uart_Init(&uartCfg);
    hw_receive('A', USART_SR_FE);
    hw_receive('B', USART_SR_PE);
    hw_receive('C', USART_SR_ORE);
    Uart_ErrorCountersType e = Uart_GetErrorCounters(0u);
    CHECK(e.framingErrors == 1u);
    CHECK(e.parityErrors == 1u);
    CHECK(e.overrunErrors == 1u);
    uint8 buf[4];
    /* Only the overrun byte is still valid data. */
    CHECK(Uart_Read(0u, buf, sizeof(buf)) == 1u && buf[0] == 'C');
}

static void test_uart_rx_overflow_counted(void)
{
    reset_all();
    Uart_Init(&uartCfg);
    for (int i = 0; i < 70; i++) {
        hw_receive((uint8)i, 0u);
    }
    CHECK(Uart_GetErrorCounters(0u).rxDropped == 70u - (UART_RX_BUFFER_SIZE - 1u));
}

/* Fill and empty the TX ring from every start index, so each run of bytes
 * crosses the wrap point somewhere different. */
static void test_uart_tx_ring_wraps_at_every_index(void)
{
    reset_all();
    Uart_Init(&uartCfg);
    int mismatches = 0;
    uint8 next = 0u;
    for (uint32 start = 0u; start < UART_TX_BUFFER_SIZE; start++) {
        uint8 block[UART_TX_BUFFER_SIZE];
        for (uint32 i = 0u; i < UART_TX_BUFFER_SIZE; i++) {
            block[i] = (uint8)(next + i);
        }
        /* Exactly full: one slot stays free, so the last byte is refused. */
        if (Uart_Write(0u, block, UART_TX_BUFFER_SIZE) != UART_TX_BUFFER_SIZE - 1u) { mismatches++; }
        if (Uart_TxPending(0u) != UART_TX_BUFFER_SIZE - 1u) { mismatches++; }
        for (uint32 i = 0u; i < UART_TX_BUFFER_SIZE - 1u; i++) {
            if (hw_drain_one() != (int)(uint8)(next + i)) { mismatches++; }
        }
        if (Uart_TxPending(0u) != 0u || hw_drain_one() != -1) { mismatches++; }
        next = (uint8)(next + UART_TX_BUFFER_SIZE - 1u);
    }
    CHECK(mismatches == 0);
}

static void test_uart_rx_ring_wraps_at_every_index(void)
{
    reset_all();
    Uart_Init(&uartCfg);
    int mismatches = 0;
    uint8 next = 0u;
    for (uint32 start = 0u; start < UART_RX_BUFFER_SIZE; start++) {
        uint8 block[UART_RX_BUFFER_SIZE];
        for (uint32 i = 0u; i < UART_RX_BUFFER_SIZE - 1u; i++) {
            hw_receive((uint8)(next + i), 0u);
        }
        if (Uart_Read(0u, block, UART_RX_BUFFER_SIZE) != UART_RX_BUFFER_SIZE - 1u) { mismatches++; }
        for (uint32 i = 0u; i < UART_RX_BUFFER_SIZE - 1u; i++) {
            if (block[i] != (uint8)(next + i)) { mismatches++; }
        }
        if (Uart_Read(0u, block, UART_RX_BUFFER_SIZE) != 0u) { mismatches++; }
        next = (uint8)(next + UART_RX_BUFFER_SIZE - 1u);
    }
    CHECK(mismatches == 0);
    CHECK(Uart_GetErrorCounters(0u).rxDropped == 0u);
}

static void test_uart_det_errors(void)
{
    reset_all();
    uint8 b = 0u;
    CHECK(Uart_Write(0u, &b, 1u) == 0u);
    CHECK(Det_GetLastError().errorId == UART_E_UNINIT);

    Uart_Init(&uartCfg);
    CHECK(Uart_Write(1u, &b, 1u) == 0u);
    CHECK(Det_GetLastError().errorId == UART_E_PARAM_CHANNEL);
    CHECK(Uart_Write(0u, NULL_PTR, 1u) == 0u);
    CHECK(Det_GetLastError().errorId == UART_E_PARAM_POINTER);
    CHECK(Det_GetLastError().moduleId == DET_MODULE_UART);
}

/* ---- ADC tests ---------------------------------------------------------- */

static void test_adc_init_sets_resolution_and_sample_times(void)
{
    reset_all();
    adcCfg.resolution = ADC_RES_10BIT;
    Adc_Init(&adcCfg);
    CHECK(((fakeAdc.CR1 & ADC_CR1_RES_MASK) >> ADC_CR1_RES_POS) == 1u);
    CHECK((fakeAdc.SMPR2 & 7u) == ADC_SMP_84);                 /* ch 0  */
    CHECK(((fakeAdc.SMPR1 >> 18) & 7u) == ADC_SMP_480);        /* ch 16 */
    CHECK((fakeAdc.CR2 & ADC_CR2_ADON) != 0u);
    adcCfg.resolution = ADC_RES_12BIT;
}

static void test_adc_read_selects_channel_and_starts(void)
{
    reset_all();
    Adc_Init(&adcCfg);
    fakeAdc.SR = ADC_SR_EOC;   /* hardware: conversion finished */
    fakeAdc.DR = 2048u;
    uint16 v = 0u;
    CHECK(Adc_ReadChannel(1u, &v) == E_OK);
    CHECK(v == 2048u);
    CHECK((fakeAdc.SQR3 & ADC_SQR3_SQ1_MASK) == 16u);
    CHECK((fakeAdc.CR2 & ADC_CR2_SWSTART) != 0u);
}

static void test_adc_timeout_reported(void)
{
    reset_all();
    Adc_Init(&adcCfg);
    fakeAdc.SR = 0u;           /* EOC never comes */
    uint16 v = 0u;
    CHECK(Adc_ReadChannel(0u, &v) == E_NOT_OK);
    CHECK(Det_GetLastError().errorId == ADC_E_TIMEOUT);
}

static void test_adc_invalid_arguments(void)
{
    reset_all();
    uint16 v;
    CHECK(Adc_ReadChannel(0u, &v) == E_NOT_OK);
    CHECK(Det_GetLastError().errorId == ADC_E_UNINIT);
    Adc_Init(&adcCfg);
    CHECK(Adc_ReadChannel(5u, &v) == E_NOT_OK);
    CHECK(Det_GetLastError().errorId == ADC_E_PARAM_CHANNEL);
    CHECK(Adc_ReadChannel(0u, NULL_PTR) == E_NOT_OK);
    CHECK(Det_GetLastError().errorId == ADC_E_PARAM_POINTER);
}

static void test_adc_raw_to_millivolts(void)
{
    reset_all();
    Adc_Init(&adcCfg);
    CHECK(Adc_RawToMillivolts(0u, 3300u) == 0u);
    CHECK(Adc_RawToMillivolts(4095u, 3300u) == 3300u);
    CHECK(Adc_RawToMillivolts(2048u, 3300u) == 1650u);
}

int main(void)
{
    test_uart_brr_values();
    test_uart_init_configures_registers();
    test_uart_even_parity_uses_9bit_words();
    test_uart_write_is_sent_by_isr_in_order();
    test_uart_write_stops_when_buffer_full();
    test_uart_receive_and_read();
    test_uart_rx_errors_counted_and_bad_bytes_dropped();
    test_uart_rx_overflow_counted();
    test_uart_tx_ring_wraps_at_every_index();
    test_uart_rx_ring_wraps_at_every_index();
    test_uart_det_errors();
    test_adc_init_sets_resolution_and_sample_times();
    test_adc_read_selects_channel_and_starts();
    test_adc_timeout_reported();
    test_adc_invalid_arguments();
    test_adc_raw_to_millivolts();

    printf("%d checks, %d failed\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
