/**
 * @file test_uart_model.c
 * @brief UART tests against a small USART model instead of plain RAM.
 *
 * Built with REG_ACCESS_HOOKS, so every register access lands in Reg_Read()
 * or Reg_Write() below. The model follows RM0090:
 *   - RXNE clears when DR is read
 *   - ORE, FE and PE clear only when SR is read and then DR is read
 *   - TXE clears when DR is written
 * It can also run an event just before a chosen register access, to place a
 * byte or an interrupt at an exact point in the driver.
 */
#include "Uart.h"
#include "Det.h"
#include "Reg_Access.h"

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

/* ---- USART model -------------------------------------------------------- */

#define ERR_FLAGS (USART_SR_ORE | USART_SR_FE | USART_SR_PE)

typedef enum { ACC_NONE, ACC_SR_READ, ACC_DR_READ, ACC_DR_WRITE, ACC_CR1_READ, ACC_CR1_WRITE } Access;

static USART_TypeDef usart;
static uint8  rdr;            /* receive side of DR  */
static uint32 armedErrors;    /* error flags seen by the last SR read */
static char   sent[64];
static size_t sentLen;

static Access eventAt;        /* run event just before this access, once */
static void (*event)(void);

static const Uart_ChannelConfigType ch[] = {
    {&usart, 42000000u, 115200u, UART_PARITY_NONE, UART_STOP_1},
};
static const Uart_ConfigType cfg = {ch, 1u};

static void fire(Access a)
{
    if (event != NULL && eventAt == a) {
        void (*e)(void) = event;
        event = NULL;
        e();
    }
}

uint32 Reg_Read(const volatile uint32 *reg)
{
    if (reg == &usart.SR) {
        fire(ACC_SR_READ);
        armedErrors = usart.SR & ERR_FLAGS;
        return usart.SR;
    }
    if (reg == &usart.DR) {
        fire(ACC_DR_READ);
        usart.SR &= ~(USART_SR_RXNE | armedErrors);
        armedErrors = 0u;
        return rdr;
    }
    if (reg == &usart.CR1) { fire(ACC_CR1_READ); }
    return *reg;
}

void Reg_Write(volatile uint32 *reg, uint32 value)
{
    if (reg == &usart.DR) {
        fire(ACC_DR_WRITE);
        if (sentLen < sizeof(sent) - 1u) { sent[sentLen++] = (char)value; }
        usart.SR &= ~USART_SR_TXE;
        return;
    }
    if (reg == &usart.CR1) { fire(ACC_CR1_WRITE); }
    *reg = value;
}

/* A byte finishes arriving. If the last one was not read, RM0090 says the
 * new byte is lost, DR keeps the old one and ORE is set. */
static void line_receive(uint8 byte, uint32 errors)
{
    if ((usart.SR & USART_SR_RXNE) != 0u) {
        usart.SR |= USART_SR_ORE;
        return;
    }
    rdr = byte;
    usart.SR |= USART_SR_RXNE | errors;
}

static boolean irq_line(void)
{
    boolean rx = ((usart.CR1 & USART_CR1_RXNEIE) != 0u) &&
                 ((usart.SR & (USART_SR_RXNE | USART_SR_ORE)) != 0u);
    boolean tx = ((usart.CR1 & USART_CR1_TXEIE) != 0u) && ((usart.SR & USART_SR_TXE) != 0u);
    return (rx || tx) ? TRUE : FALSE;
}

/* Serve interrupts the way the NVIC does: re-enter while the line is high.
 * Returns the number of handler calls, or -1 for an interrupt storm. */
static int serve_irqs(void)
{
    int calls = 0;
    while (irq_line() != FALSE) {
        if (++calls > 20) { return -1; }
        Uart_IrqHandler(0u);
    }
    return calls;
}

/* Shift register empties, TXE rises, interrupts run; repeat until idle. */
static int transmit_all(void)
{
    int total = 0;
    for (int i = 0; i < 100; i++) {
        usart.SR |= USART_SR_TXE;
        int n = serve_irqs();
        if (n < 0) { return -1; }
        total += n;
        if ((usart.CR1 & USART_CR1_TXEIE) == 0u) { return total; }
    }
    return -1;
}

static void setup(void)
{
    event = NULL;
    Uart_DeInit();
    memset(&usart, 0, sizeof(usart));
    memset(sent, 0, sizeof(sent));
    rdr = 0u; armedErrors = 0u; sentLen = 0u;
    Det_Reset();
    Uart_Init(&cfg);
}

/* ---- Error-clear sequence ----------------------------------------------- */

static void test_each_error_clears_in_one_interrupt(void)
{
    static const uint32 flags[] = {USART_SR_ORE, USART_SR_FE, USART_SR_PE};
    for (size_t i = 0u; i < 3u; i++) {
        setup();
        line_receive('A', flags[i]);
        CHECK(serve_irqs() == 1);                 /* no interrupt storm */
        CHECK((usart.SR & (ERR_FLAGS | USART_SR_RXNE)) == 0u);
    }
}

static void test_error_is_counted_once(void)
{
    setup();
    line_receive('A', USART_SR_FE);
    (void)serve_irqs();
    line_receive('B', 0u);
    (void)serve_irqs();
    CHECK(Uart_GetErrorCounters(0u).framingErrors == 1u);
    uint8 buf[4];
    CHECK(Uart_Read(0u, buf, 4u) == 1u && buf[0] == 'B');
}

static void test_overrun_keeps_first_byte(void)
{
    setup();
    line_receive('1', 0u);
    line_receive('2', 0u);                        /* too late: lost on the wire */
    CHECK(serve_irqs() == 1);
    uint8 buf[4];
    CHECK(Uart_Read(0u, buf, 4u) == 1u && buf[0] == '1');
    CHECK(Uart_GetErrorCounters(0u).overrunErrors == 1u);
}

static void late_byte(void) { line_receive('2', 0u); }

/* Overrun lands after the ISR read SR but before it reads DR. That DR read
 * must not hide the error: ORE stays set and a second interrupt reports it. */
static void test_overrun_between_sr_and_dr_read(void)
{
    setup();
    line_receive('1', 0u);
    event = late_byte; eventAt = ACC_DR_READ;
    CHECK(serve_irqs() == 2);
    CHECK(Uart_GetErrorCounters(0u).overrunErrors == 1u);
    uint8 buf[4];
    CHECK(Uart_Read(0u, buf, 4u) == 1u && buf[0] == '1');   /* no stale duplicate */
}

/* ---- Interrupt ordering ------------------------------------------------- */

static void test_rx_and_tx_in_one_interrupt(void)
{
    setup();
    (void)Uart_Write(0u, (const uint8 *)"T", 1u);
    usart.SR |= USART_SR_TXE;
    line_receive('R', 0u);
    CHECK(serve_irqs() == 1);
    uint8 buf[4];
    CHECK(Uart_Read(0u, buf, 4u) == 1u && buf[0] == 'R');
    CHECK(strcmp(sent, "T") == 0);
}

static void test_byte_arriving_during_tx_path_is_kept(void)
{
    setup();
    (void)Uart_Write(0u, (const uint8 *)"T", 1u);
    usart.SR |= USART_SR_TXE;
    event = late_byte; eventAt = ACC_DR_WRITE;
    CHECK(serve_irqs() == 2);                     /* second one picks it up */
    uint8 buf[4];
    CHECK(Uart_Read(0u, buf, 4u) == 1u && buf[0] == '2');
    CHECK(strcmp(sent, "T") == 0);
}

static void tx_interrupt(void)
{
    usart.SR |= USART_SR_TXE;
    (void)serve_irqs();
    usart.SR |= USART_SR_TXE;
    (void)serve_irqs();
}

/* Uart_Write() sets TXEIE with a read-modify-write of CR1. Let the ISR drain
 * the ring and clear TXEIE on either side of the read: every byte must go
 * out once, in order, and TXEIE must end up off. */
static void test_isr_preempts_write_around_cr1_update(void)
{
    static const Access points[] = {ACC_CR1_READ, ACC_CR1_WRITE};
    for (size_t i = 0u; i < 2u; i++) {
        setup();
        (void)Uart_Write(0u, (const uint8 *)"a", 1u);   /* TXEIE now on */
        event = tx_interrupt; eventAt = points[i];
        (void)Uart_Write(0u, (const uint8 *)"b", 1u);
        CHECK(event == NULL);                     /* the ISR really ran inside */
        CHECK(transmit_all() >= 0);
        CHECK(strcmp(sent, "ab") == 0);
        CHECK((usart.CR1 & USART_CR1_TXEIE) == 0u);
        CHECK((usart.CR1 & USART_CR1_RXNEIE) != 0u);
    }
}

int main(void)
{
    test_each_error_clears_in_one_interrupt();
    test_error_is_counted_once();
    test_overrun_keeps_first_byte();
    test_overrun_between_sr_and_dr_read();
    test_rx_and_tx_in_one_interrupt();
    test_byte_arriving_during_tx_path_is_kept();
    test_isr_preempts_write_around_cr1_update();

    printf("%d checks, %d failed (USART model)\n", tests_run, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
