# ============================================================================
# Makefile - FreeRTOS v11.3.0 for Cortex-A76 (AArch64) on QEMU
# ============================================================================

# Toolchain
CROSS_COMPILE ?= aarch64-none-elf-
CC      = $(CROSS_COMPILE)gcc
AS      = $(CROSS_COMPILE)gcc
LD      = $(CROSS_COMPILE)ld
OBJCOPY = $(CROSS_COMPILE)objcopy
OBJDUMP = $(CROSS_COMPILE)objdump

# Project directories
SRC_DIR       = src
KERNEL_DIR    = FreeRTOS-Kernel
KERNEL_SRC    = $(KERNEL_DIR)
PORTABLE_DIR  = $(KERNEL_DIR)/portable
MEM_MANG_DIR  = $(PORTABLE_DIR)/MemMang
GCC_PORT_DIR  = $(PORTABLE_DIR)/GCC/ARM_AARCH64

BUILD_DIR     = build

# Output
TARGET_ELF    = $(BUILD_DIR)/freertos.elf
TARGET_BIN    = $(BUILD_DIR)/freertos.bin
TARGET_LST    = $(BUILD_DIR)/freertos.lst

# ============================================================================
# Compiler Flags
# ============================================================================
ARCH_FLAGS = -mcpu=cortex-a76 -march=armv8.2-a

CFLAGS  = $(ARCH_FLAGS)
CFLAGS += -Wall -Wextra -Wno-unused-parameter
CFLAGS += -O2 -g
CFLAGS += -ffunction-sections -fdata-sections
CFLAGS += -fno-strict-aliasing
CFLAGS += -nostdlib -nostartfiles -ffreestanding
CFLAGS += -I$(SRC_DIR)
CFLAGS += -I$(KERNEL_DIR)/include -I$(GCC_PORT_DIR)
CFLAGS += -DGUEST

ASFLAGS  = $(ARCH_FLAGS)
ASFLAGS += -x assembler-with-cpp
ASFLAGS += -I$(SRC_DIR)
ASFLAGS += -DGUEST

LDFLAGS  = -T link.ld
LDFLAGS += -nostdlib -nostartfiles -ffreestanding
LDFLAGS += -Wl,--gc-sections
LDFLAGS += -lgcc

# ============================================================================
# Source Files
# ============================================================================

# Platform-specific sources (our code)
SRC_C = \
    $(SRC_DIR)/main.c \
    $(SRC_DIR)/gic.c \
    $(SRC_DIR)/uart.c \
    $(SRC_DIR)/generic_timer.c \
    $(SRC_DIR)/lib.c

SRC_ASM = \
    $(SRC_DIR)/startup.S \
    $(SRC_DIR)/probe_handler.S

# FreeRTOS Kernel sources
FREERTOS_C = \
    $(KERNEL_SRC)/tasks.c \
    $(KERNEL_SRC)/queue.c \
    $(KERNEL_SRC)/list.c \
    $(KERNEL_SRC)/timers.c \
    $(KERNEL_SRC)/event_groups.c \
    $(KERNEL_SRC)/stream_buffer.c

# FreeRTOS Portable sources
FREERTOS_PORT_C = \
    $(GCC_PORT_DIR)/port.c \
    $(MEM_MANG_DIR)/heap_4.c

FREERTOS_PORT_ASM = \
    $(GCC_PORT_DIR)/portASM.S

# All sources
ALL_C   = $(SRC_C) $(FREERTOS_C) $(FREERTOS_PORT_C)
ALL_ASM = $(SRC_ASM) $(FREERTOS_PORT_ASM)

# Object files
OBJS = $(addprefix $(BUILD_DIR)/, $(ALL_C:.c=.o))
OBJS += $(addprefix $(BUILD_DIR)/, $(ALL_ASM:.S=.o))

# ============================================================================
# Targets
# ============================================================================

.PHONY: all clean run debug help

all: $(BUILD_DIR) $(TARGET_ELF) $(TARGET_BIN) $(TARGET_LST)
	@echo ""
	@echo "============================================"
	@echo "  Build complete!"
	@echo "  ELF  : $(TARGET_ELF)"
	@echo "  BIN  : $(TARGET_BIN)"
	@echo "============================================"
	@echo ""
	@echo "  Run with:"
	@echo "    make run"
	@echo ""

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)
	mkdir -p $(BUILD_DIR)/$(SRC_DIR)
	mkdir -p $(BUILD_DIR)/$(KERNEL_SRC)
	mkdir -p $(BUILD_DIR)/$(GCC_PORT_DIR)
	mkdir -p $(BUILD_DIR)/$(MEM_MANG_DIR)

# Compile C sources
$(BUILD_DIR)/%.o: %.c
	@echo "  CC    $<"
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# Compile assembly sources
$(BUILD_DIR)/%.o: %.S
	@echo "  AS    $<"
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -c $< -o $@

# Link
$(TARGET_ELF): $(OBJS)
	@echo "  LD    $(TARGET_ELF)"
	$(CC) $(ARCH_FLAGS) -T link.ld -nostdlib -nostartfiles -ffreestanding \
		-Wl,--gc-sections $(OBJS) -lgcc -o $@

# Binary
$(TARGET_BIN): $(TARGET_ELF)
	@echo "  OBJCOPY $(TARGET_BIN)"
	$(OBJCOPY) -O binary $< $@

# Disassembly listing
$(TARGET_LST): $(TARGET_ELF)
	@echo "  OBJDUMP $(TARGET_LST)"
	$(OBJDUMP) -d $< > $@

# ============================================================================
# Run targets
# ============================================================================

run: all
	@echo "Starting QEMU (Cortex-A76, GICv3)..."
	qemu-system-aarch64 \
		-machine virt,gic-version=3,virtualization=true \
		-cpu cortex-a76 \
		-m 512M \
		-nographic \
		-kernel $(TARGET_BIN)

debug: all
	@echo "Starting QEMU with GDB server on port 1234..."
	qemu-system-aarch64 \
		-machine virt,gic-version=3,virtualization=true \
		-cpu cortex-a76 \
		-m 512M \
		-nographic \
		-kernel $(TARGET_BIN) \
		-S -s

# ============================================================================
# Clean
# ============================================================================
clean:
	rm -rf $(BUILD_DIR)

# ============================================================================
# Help
# ============================================================================
help:
	@echo "FreeRTOS v11.3.0 Cortex-A76 (AArch64) Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all      - Build everything (default)"
	@echo "  run      - Build and run in QEMU"
	@echo "  debug    - Build and run QEMU with GDB server (:1234)"
	@echo "  clean    - Remove build artifacts"
	@echo "  help     - Show this help"
	@echo ""
	@echo "Prerequisites:"
	@echo "  - aarch64-none-elf-gcc toolchain"
	@echo "  - qemu-system-aarch64"
	@echo "  - FreeRTOS-Kernel v11.3.0 in ./FreeRTOS-Kernel/"
	@echo ""
	@echo "To download FreeRTOS-Kernel v11.3.0:"
	@echo "  git clone https://github.com/FreeRTOS/FreeRTOS-Kernel.git --branch V11.3.0 --depth 1"
