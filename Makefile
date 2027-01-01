CC       ?= gcc
CFLAGS   ?= -std=c99 -Wall -Wextra -Wpedantic -Werror -Wconversion -O2
INC      := -Iinclude -Iconfig
DRIVERS  := src/Uart.c src/Adc.c src/Det.c
BUILD    := build

ARM_CC     := arm-none-eabi-gcc
ARM_CFLAGS := -std=c99 -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
              -Os -ffunction-sections -fdata-sections \
              -Wall -Wextra -Wpedantic -Werror -Wconversion

SAN_FLAGS := -std=c99 -Wall -Wextra -g -fsanitize=address,undefined -fno-sanitize-recover=all
SAN_OPT   ?= -O2

.PHONY: all test sanitize arm clean

all: test

$(BUILD):
	mkdir -p $(BUILD)/arm

$(BUILD)/test_drivers: $(DRIVERS) tests/test_drivers.c | $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(DRIVERS) tests/test_drivers.c -o $@

# Same driver source, with register accesses routed to a USART model.
$(BUILD)/test_uart_model: $(DRIVERS) tests/test_uart_model.c | $(BUILD)
	$(CC) $(CFLAGS) -DREG_ACCESS_HOOKS $(INC) src/Uart.c src/Det.c tests/test_uart_model.c -o $@

test: $(BUILD)/test_drivers $(BUILD)/test_uart_model
	./$(BUILD)/test_drivers
	./$(BUILD)/test_uart_model

# Both test programs under AddressSanitizer and UBSan, optimised by default.
sanitize: | $(BUILD)
	$(CC) $(SAN_FLAGS) $(SAN_OPT) $(INC) $(DRIVERS) tests/test_drivers.c -o $(BUILD)/san_drivers
	$(CC) $(SAN_FLAGS) $(SAN_OPT) -DREG_ACCESS_HOOKS $(INC) src/Uart.c src/Det.c tests/test_uart_model.c -o $(BUILD)/san_uart_model
	./$(BUILD)/san_drivers
	./$(BUILD)/san_uart_model

# Cross-compile drivers, config and example app for Cortex-M4 and show sizes.
arm: | $(BUILD)
	for f in $(DRIVERS) config/Mcal_Cfg.c app/main.c; do \
	  $(ARM_CC) $(ARM_CFLAGS) $(INC) -c $$f -o $(BUILD)/arm/$$(basename $$f .c).o || exit 1; \
	done
	arm-none-eabi-size $(BUILD)/arm/*.o

clean:
	rm -rf $(BUILD)
