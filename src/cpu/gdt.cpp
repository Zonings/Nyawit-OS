#include "gdt.hpp"

GDTEntry GDT::entries[3];
GDTPtr GDT::ptr;

void GDT::set_gate(int num, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran) {
    entries[num].base_low    = (base & 0xFFFF);
    entries[num].base_middle = (base >> 16) & 0xFF;
    entries[num].base_high   = (base >> 24) & 0xFF;

    entries[num].limit_low   = (limit & 0xFFFF);
    entries[num].granularity = (limit >> 16) & 0x0F;
    entries[num].granularity |= gran & 0xF0;
    entries[num].access      = access;
}

void GDT::init() {
    ptr.limit = (sizeof(GDTEntry) * 3) - 1;
    ptr.base  = (uint32_t)&entries;

    set_gate(0, 0, 0, 0, 0);                // Null Descriptor (0x00)
    set_gate(1, 0, 0xFFFFFFFF, 0x9A, 0xCF); // Kernel Code Segment (0x08)
    set_gate(2, 0, 0xFFFFFFFF, 0x92, 0xCF); // Kernel Data Segment (0x10)

    asm volatile (
        "lgdt (%0)\n\t"
        "mov $0x10, %%ax\n\t"
        "mov %%ax, %%ds\n\t"
        "mov %%ax, %%es\n\t"
        "mov %%ax, %%fs\n\t"
        "mov %%ax, %%gs\n\t"
        "mov %%ax, %%ss\n\t"
        "ljmp $0x08, $1f\n\t"
        "1:\n\t"
        : : "r"(&ptr) : "eax"
    );
}