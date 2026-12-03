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
SRC_DIR  = src
BUILD_DIR = build
KERNEL_BIN = $(BUILD_DIR)/nyawit.bin

OBJS = $(BUILD_DIR)/boot.o \
       $(BUILD_DIR)/context_switch.o \
       $(BUILD_DIR)/vga.o \
       $(BUILD_DIR)/keyboard.o \
       $(BUILD_DIR)/gdt.o \
       $(BUILD_DIR)/idt.o \
       $(BUILD_DIR)/memory.o \
       $(BUILD_DIR)/process.o \
       $(BUILD_DIR)/sync.o \
       $(BUILD_DIR)/deadlock.o \
       $(BUILD_DIR)/vfs.o \
       $(BUILD_DIR)/sawit_game.o \
       $(BUILD_DIR)/kernel.o

.PHONY: all run clean

all: $(KERNEL_BIN)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.asm | $(BUILD_DIR)
	$(ASM) $(ASMFLAGS) $< -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(KERNEL_BIN): $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

run: $(KERNEL_BIN)
	$(QEMU) -kernel $(KERNEL_BIN)

clean:
	rm -rf $(BUILD_DIR)