# Command-line build, for when SW4STM32 is not at hand.
#
#   make          build/STM32F105.elf, .hex and .bin
#   make flash    write it through an ST-Link on J2 (needs OpenOCD)
#   make clean
#
# It uses the same sources, linker script and compiler options as the SW4STM32
# project. Needs arm-none-eabi-gcc with newlib.

TARGET  := STM32F105
BUILD   := build
PREFIX  ?= arm-none-eabi-
CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

# This path has a space in it, so it is only ever used inside quotes.
PROJECT := SW4STM32/STM32F105 Configuration
USER    := $(PROJECT)/Application/User

HAL     := Drivers/STM32F1xx_HAL_Driver
CMSIS   := Drivers/CMSIS/Device/ST/STM32F1xx
RTOS    := Middlewares/Third_Party/FreeRTOS/Source
USBD    := Middlewares/ST/STM32_USB_Device_Library

SRCS := $(wildcard Src/*.c) \
  $(addprefix $(HAL)/Src/stm32f1xx_, hal.c hal_can.c hal_cortex.c hal_dma.c \
    hal_flash.c hal_flash_ex.c hal_gpio.c hal_gpio_ex.c hal_pcd.c hal_pcd_ex.c \
    hal_pwr.c hal_rcc.c hal_rcc_ex.c hal_tim.c hal_tim_ex.c hal_uart.c ll_usb.c) \
  $(CMSIS)/Source/Templates/system_stm32f1xx.c \
  $(addprefix $(RTOS)/, croutine.c event_groups.c list.c queue.c tasks.c timers.c \
    CMSIS_RTOS/cmsis_os.c portable/GCC/ARM_CM3/port.c portable/MemMang/heap_4.c) \
  $(addprefix $(USBD)/, Core/Src/usbd_core.c Core/Src/usbd_ctlreq.c \
    Core/Src/usbd_ioreq.c Class/CDC/Src/usbd_cdc.c)
USER_SRCS := canhacker.c can_bus.c host_port.c tja1055.c utils.c
STARTUP   := $(CMSIS)/Source/Templates/gcc/startup_stm32f105xc.s

INCLUDES := Inc $(HAL)/Inc $(HAL)/Inc/Legacy Drivers/CMSIS/Include $(CMSIS)/Include \
  $(RTOS)/include $(RTOS)/portable/GCC/ARM_CM3 $(RTOS)/CMSIS_RTOS \
  $(USBD)/Core/Inc $(USBD)/Class/CDC/Inc

MAKEFLAGS += -r

CPU     := -mcpu=cortex-m3 -mthumb -mfloat-abi=soft
DEFS    := -DUSE_HAL_DRIVER -DSTM32F105xC '-D__weak=__attribute__((weak))' \
  '-D__packed=__attribute__((__packed__))'
CFLAGS  := $(CPU) $(DEFS) -Os -g3 -Wall -Wno-pointer-sign -ffunction-sections -fdata-sections \
  -MMD -MP $(addprefix -I,$(INCLUDES)) -I"$(USER)"
LDFLAGS := $(CPU) -T"$(PROJECT)/STM32F105RBTx_FLASH.ld" -specs=nano.specs \
  -specs=nosys.specs -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(TARGET).map

OBJS := $(addprefix $(BUILD)/,$(SRCS:.c=.o) $(addprefix user/,$(USER_SRCS:.c=.o)) startup.o)

all: $(BUILD)/$(TARGET).hex $(BUILD)/$(TARGET).bin
	$(SIZE) $(BUILD)/$(TARGET).elf

$(BUILD)/$(TARGET).elf: $(OBJS)
	$(CC) $^ $(LDFLAGS) -o $@

$(BUILD)/%.hex: $(BUILD)/%.elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD)/%.bin: $(BUILD)/%.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/user/%.o: Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c "$(USER)/$*.c" -o $@

$(BUILD)/startup.o: $(STARTUP)
	@mkdir -p $(dir $@)
	$(CC) $(CPU) -c $< -o $@

$(BUILD)/%.o: %.c Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

flash: $(BUILD)/$(TARGET).elf
	openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
	  -c "program $< verify reset exit"

clean:
	rm -rf $(BUILD)

.PHONY: all flash clean
-include $(OBJS:.o=.d)
