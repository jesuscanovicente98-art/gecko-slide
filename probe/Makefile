# make GSDK=/path/to/gecko_sdk   (v4.4.1; only its CMSIS and EFR32FG22 device headers are used)
GSDK ?= ../gecko_sdk
CC = arm-none-eabi-gcc
CFLAGS = -mcpu=cortex-m33+nodsp -mthumb -mfloat-abi=soft -Os -g -std=c11 -Wall -Wextra -ffreestanding -ffunction-sections \
  -DEFR32FG22C121F256GM40 -DSL_TRUSTZONE_SECURE \
  -isystem $(GSDK)/platform/CMSIS/Core/Include -isystem $(GSDK)/platform/Device/SiliconLabs/EFR32FG22/Include
probe.elf: main.c probe.c probe.h ram.ld
	$(CC) $(CFLAGS) -nostdlib -Wl,--gc-sections -T ram.ld -o $@ main.c probe.c -lgcc
clean:
	rm -f probe.elf
.PHONY: clean
