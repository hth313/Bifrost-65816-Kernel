CC      := cc65816
AS      := as65816
LD      := ln65816

CFLAGS  := --code-model=compact --data-model=medium  $(TARGET_OPTIONS) \
           --target=$(TARGET) -DBUILDING_BIFROST_KERNEL -D_CALYPSI_MCP_DEBUGGER \
           -I$(ROOT_DIR)/src/kernel -I$(ROOT_DIR)/src/kernel/fatfs \
           -I$(ROOT_DIR)/src/hal -I$(ROOT_DIR)/src/hal/$(TARGET) -l
ASFLAGS := --code-model=compact --data-model=medium $(TARGET_OPTIONS) --target=$(TARGET) \
           -I$(ROOT_DIR)/include -I$(ROOT_DIR)/src/hal/$(TARGET) -l
LDFLAGS := --output-format=intel-hex --stack-size=0x300 --heap-size=0x200 --target=$(TARGET)

# VPATH resolves shared kernel sources + target-specific HAL sources
VPATH   := $(ROOT_DIR)/src/kernel \
           $(ROOT_DIR)/src/kernel/fatfs \
           $(ROOT_DIR)/src/hal/$(TARGET) \
           $(ROOT_DIR)/src/ms-basic \
	   $(ROOT_DIR)/module/Calypsi-remote-debug/src

FFS_SRCS := ffsystem.c ffunicode.c ff.c toolbox_bdev.c
DEBUGGER_SRCS = agent.c low_level_WDC65816.s c256-uart.c
KERNEL_SRCS := main.c channel.c console.c fsys.c entry.s rtc.c block.c ps2.c \
               boot.c txt_screen.c interrupt.c ring_buffer.c \
               txt_c256.c sdc.c indicators_c256.c \
               $(SDC_SRC) $(FFS_SRCS) $(DEBUGGER_SRCS) \
               entry.s

SHELL_SRCS  := mbasic.s

KERNEL_OBJS := $(addsuffix .o, $(basename $(KERNEL_SRCS)))
SHELL_OBJS  := $(addsuffix .o, $(basename $(SHELL_SRCS)))

.PHONY: all clean

all: kernel_$(TARGET).hex

kernel_$(TARGET).hex: $(KERNEL_OBJS) ${SHELL_OBJS} $(ROOT_DIR)/build/$(TARGET)/$(TARGET).scm
	$(LD) $(LDFLAGS) -o $@ $^ --list-file=kernel_$(TARGET).lst

%.o: %.c
	$(CC) $(CFLAGS) $< -o $@

%.o: %.s
	$(AS) $(ASFLAGS) $< -o $@

clean:
	rm -f *.o *.hex *.lst *.map
