# NSU LabMate firmware - GCC build (arm-none-eabi-gcc)
#
#   make                      build the final firmware  -> build/NSU_LabMate.hex
#   make MAIN=steps/04_rfid_reader/main.c TARGET=step04
#                             build one of the step-by-step snapshots
#   make MAIN=tests/servo_test.c TARGET=servo_test
#                             build a test program
#   make clean
#
# Keil uVision users do not need this file: see firmware/README.md.

TARGET ?= NSU_LabMate
MAIN   ?= Core/Src/main.c
BUILD  ?= build
PREFIX ?= arm-none-eabi-

CC      = $(PREFIX)gcc
OBJCOPY = $(PREFIX)objcopy
SIZE    = $(PREFIX)size

MCU  = -mcpu=cortex-m3 -mthumb
DEFS = -DSTM32F103xB -DUSE_HAL_DRIVER
INCS = -ICore/Inc \
       -IDrivers/STM32F1xx_HAL_Driver/Inc \
       -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy \
       -IDrivers/CMSIS/Device/ST/STM32F1xx/Include \
       -IDrivers/CMSIS/Include

CFLAGS  = $(MCU) $(DEFS) $(INCS) -Os -g -Wall -ffunction-sections -fdata-sections -std=gnu11
LDFLAGS = $(MCU) -TSTM32F103C8Tx_FLASH.ld --specs=nano.specs --specs=nosys.specs \
          -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map -Wl,--no-warn-rwx-segments

APP_SRC = Core/Src/rc522.c Core/Src/ssd1306.c Core/Src/fonts.c \
          Core/Src/stm32f1xx_it.c Core/Src/stm32f1xx_hal_msp.c Core/Src/system_stm32f1xx.c
HAL_SRC = $(filter-out %template.c,$(wildcard Drivers/STM32F1xx_HAL_Driver/Src/*.c))

OBJS = $(BUILD)/$(TARGET)/app_main.o \
       $(addprefix $(BUILD)/$(TARGET)/,$(notdir $(APP_SRC:.c=.o) $(HAL_SRC:.c=.o))) \
       $(BUILD)/$(TARGET)/startup_stm32f103xb.o

vpath %.c $(sort $(dir $(APP_SRC) $(HAL_SRC)))
vpath %.s .

all: $(BUILD)/$(TARGET).hex

$(BUILD)/$(TARGET)/app_main.o: $(MAIN) | $(BUILD)/$(TARGET)
	$(CC) -c $(CFLAGS) $< -o $@

$(BUILD)/$(TARGET)/%.o: %.c | $(BUILD)/$(TARGET)
	$(CC) -c $(CFLAGS) $< -o $@

$(BUILD)/$(TARGET)/%.o: %.s | $(BUILD)/$(TARGET)
	$(CC) -c $(MCU) $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@
	$(SIZE) $@

$(BUILD)/$(TARGET).hex: $(BUILD)/$(TARGET).elf
	$(OBJCOPY) -O ihex $< $@
	@echo "Done: $@"

$(BUILD)/$(TARGET):
	mkdir -p $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
