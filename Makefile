# Konfigurasi Toolchain
ASM      = nasm
CXX      = g++
LD       = ld
QEMU     = qemu-system-i386

# Flags Kompilasi & Linking (x86 32-bit Freestanding)
ASMFLAGS = -f elf32
CXXFLAGS = -m32 -ffreestanding -fno-pie -fno-rtti -fno-exceptions -nostdlib -Wall -Wextra -O2
LDFLAGS  = -m elf_i386 -T linker.ld -nostdlib

# Direktori dan Target Berkas
SRC_DIR    = src
BUILD_DIR  = build
KERNEL_BIN = $(BUILD_DIR)/nyawit.bin

OBJS = $(BUILD_DIR)/boot/boot.o \
       $(BUILD_DIR)/boot/context_switch.o \
       $(BUILD_DIR)/drivers/vga.o \
       $(BUILD_DIR)/drivers/keyboard.o \
       $(BUILD_DIR)/cpu/gdt.o \
       $(BUILD_DIR)/cpu/idt.o \
       $(BUILD_DIR)/kernel/memory.o \
       $(BUILD_DIR)/kernel/process.o \
       $(BUILD_DIR)/kernel/sync.o \
       $(BUILD_DIR)/kernel/deadlock.o \
       $(BUILD_DIR)/fs/vfs.o \
       $(BUILD_DIR)/apps/sawit_game.o \
       $(BUILD_DIR)/kernel/kernel.o

.PHONY: all run clean

all: $(KERNEL_BIN)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.asm
	@mkdir -p $(dir $@)
	$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(KERNEL_BIN): $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

run: $(KERNEL_BIN)
	$(QEMU) -kernel $(KERNEL_BIN)

clean:
	rm -rf $(BUILD_DIR)