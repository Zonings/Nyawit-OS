#include "idt.hpp"

IDTEntry IDT::entries[256];
IDTPtr IDT::ptr;

extern "C" void irq0_stub();
extern "C" void isr_default_stub();

void IDT::set_gate(uint8_t num, uint32_t base, uint16_t sel, uint8_t flags) {
    entries[num].base_low  = base & 0xFFFF;
    entries[num].base_high = (base >> 16) & 0xFFFF;
    entries[num].selector  = sel;
    entries[num].always0   = 0;
    entries[num].flags     = flags;
}

void IDT::pic_remap() {
    // ICW1: Inisialisasi Master & Slave PIC
    outb(0x20, 0x11);
    outb(0xA0, 0x11);

    // ICW2: Remap vektor IRQ0..7 -> 32..39 (0x20), IRQ8..15 -> 40..47 (0x28)
    outb(0x21, 0x20);
    outb(0xA1, 0x28);

    // ICW3: Konfigurasi cascading Master-Slave
    outb(0x21, 0x04);
    outb(0xA1, 0x02);

    // ICW4: Mode 8086
    outb(0x21, 0x01);
    outb(0xA1, 0x01);

    // Unmask hanya IRQ0 (Timer = bit 0 -> 0xFE), pertahankan polling keyboard pada port 0x60
    outb(0x21, 0xFE);
    outb(0xA1, 0xFF);
}

void IDT::pit_init(uint32_t frequency) {
    uint32_t divisor = 1193180 / frequency;
    outb(0x43, 0x36); // Channel 0, lobyte/hibyte, rate generator
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));
}

void IDT::init() {
    ptr.limit = (sizeof(IDTEntry) * 256) - 1;
    ptr.base  = (uint32_t)&entries;

    for (int i = 0; i < 256; i++) {
        set_gate((uint8_t)i, (uint32_t)isr_default_stub, 0x08, 0x8E);
    }

    pic_remap();

    // Pasang handler PIT Timer (IRQ0) pada vektor 32
    set_gate(32, (uint32_t)irq0_stub, 0x08, 0x8E);

    // Jalankan PIT Timer pada 100 Hz (10 ms per tick)
    pit_init(100);

    asm volatile("lidt (%0)" : : "r"(&ptr));
}