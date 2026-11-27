CC       ?= gcc
CFLAGS   ?= -std=c99 -Wall -Wextra -Wpedantic -Werror -Wconversion -O2
INC      := -Iinclude -Iconfig
DRIVERS  := src/Uart.c src/Adc.c src/Det.c
BUILD    := build

ARM_CC     := arm-none-eabi-gcc
ARM_CFLAGS := -std=c99 -mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16 \
              -Os -ffunction-sections -fdata-sections \
              -Wall -Wextra -Wpedantic -Werror -Wconversion

.PHONY: all test arm clean

all: test

$(BUILD):
	mkdir -p $(BUILD)/arm

$(BUILD)/test_drivers: $(DRIVERS) tests/test_drivers.c | $(BUILD)
	$(CC) $(CFLAGS) $(INC) $(DRIVERS) tests/test_drivers.c -o $@

test: $(BUILD)/test_drivers
	./$(BUILD)/test_drivers

# Cross-compile drivers, config and example app for Cortex-M4 and show sizes.
arm: | $(BUILD)
	for f in $(DRIVERS) config/Mcal_Cfg.c app/main.c; do \
	  $(ARM_CC) $(ARM_CFLAGS) $(INC) -c $$f -o $(BUILD)/arm/$$(basename $$f .c).o || exit 1; \
	done
	arm-none-eabi-size $(BUILD)/arm/*.o

clean:
	rm -rf $(BUILD)
