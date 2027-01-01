# stm32-mcal-drivers

![CI](https://github.com/arikarangr-ux/stm32-mcal-drivers/actions/workflows/ci.yml/badge.svg)

**AUTOSAR MCAL-style UART and ADC drivers for STM32F4**, written so they run on the target *and* can be unit tested on a PC.

The drivers never use hard-coded peripheral addresses. They take register pointers from a configuration structure, the way generated AUTOSAR configs work. On the board, the config points at the real USART2 and ADC1. In the tests, it points at plain structs in RAM, and the test code plays the hardware: setting `TXE`, `RXNE` and `EOC`, and injecting framing or parity errors.

## Drivers

**Uart:** interrupt-driven, non-blocking
- TX and RX ring buffers (power-of-two, single producer / single consumer), so `Uart_Write()` never waits on the hardware
- ISR enables `TXEIE` only while data is pending
- Baud rate register computed from PCLK (16× oversampling), parity with 9-bit words, 1 or 2 stop bits
- Overrun, framing and parity error counters; bytes with framing or parity errors are discarded
- Multi-channel

**Adc:** single conversion with a bounded wait
- Resolution (12/10/8/6-bit) and per-channel sample time (`SMPR1`/`SMPR2`)
- `Adc_ReadChannel()` never waits forever: it polls `EOC` with a timeout and reports `ADC_E_TIMEOUT`
- Raw-to-millivolt conversion for the configured resolution

**Det (Default Error Tracer):** every API checks for an uninitialised driver, null pointers and invalid channels, and reports to `Det_ReportError()` with module, API and error IDs, as in AUTOSAR development error detection.

## Layout

```
include/Stm32f4_Regs.h   Register layouts and bit definitions (RM0090)
include/Reg_Access.h     Register access macros (plain volatile, or test hooks)
include/Uart.h, Adc.h    Driver APIs, service IDs, error codes
src/Uart.c, Adc.c, Det.c Drivers
config/Mcal_Cfg.c        Board config: real base addresses, baud rate, channels
app/main.c               Example: read a potentiometer, print mV over UART
tests/test_drivers.c     58 host checks against fake registers
tests/test_uart_model.c  30 checks against a USART model with read side effects
```

## Build

```sh
make test       # host unit tests (gcc or clang)
make sanitize   # the same tests under ASan and UBSan at -O2
make arm        # cross-compile for Cortex-M4F with arm-none-eabi-gcc
```

```text
   text    data     bss     dec     hex filename
    332       0       4     336     150 build/arm/Adc.o
     88       0       8      96      60 build/arm/Det.o
     48       0       0      48      30 build/arm/Mcal_Cfg.o
    910       0     308    1218     4c2 build/arm/Uart.o
    246       0       0     246      f6 build/arm/main.o
```

CI runs the host tests with GCC and Clang (`-Wall -Wextra -Wpedantic -Wconversion -Werror`), under AddressSanitizer and UBSan at `-O0` and `-O2`, and cross-compiles everything for Cortex-M4F.

## What plain RAM cannot test

RAM registers have no side effects, so they cannot show a wrong error-clear sequence. `tests/test_uart_model.c` builds the same `Uart.c` with `REG_ACCESS_HOOKS`, which routes each register access through a small USART model:

- `ORE`, `FE` and `PE` clear only after SR is read and then DR is read
- an overrun can land between those two reads and must still be counted
- a byte or an interrupt can be placed at an exact register access, including inside `Uart_Write()`

On the target the macros are plain volatile accesses. The model covers ordering at register accesses, not every instruction, and it does not replace a run on the board.

## Example test

```c
static void test_uart_write_is_sent_by_isr_in_order(void)
{
    Uart_Init(&uartCfg);
    Uart_Write(0u, (const uint8 *)"Hello", 5u);
    CHECK((fakeUsart.CR1 & USART_CR1_TXEIE) != 0u);   /* TX interrupt armed */

    for (int i = 0; i < 5; i++) {
        out[i] = (char)hw_drain_one();               /* "hardware" sets TXE, ISR writes DR */
    }
    CHECK(strcmp(out, "Hello") == 0);
    CHECK((fakeUsart.CR1 & USART_CR1_TXEIE) == 0u);   /* switched off when empty */
}
```

## On real hardware

`config/Mcal_Cfg.c` targets an STM32F407 board: USART2 on PA2/PA3 (APB1 = 42 MHz, 115200 8N1) and ADC1 on PA0 plus the internal temperature sensor. Clock tree, GPIO alternate functions, RCC enables and NVIC priorities are board bring-up and stay in your startup or CubeMX code. Point `USART2_IRQHandler` at `Uart_IrqHandler(0)`, as `app/main.c` does.
