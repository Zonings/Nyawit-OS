#ifndef IDT_HPP
#define IDT_HPP

#include "../drivers/vga.hpp"

struct IDTEntry {
    uint16_t base_low;
    uint16_t selector;
    uint8_t  always0;
    uint8_t  flags;
    uint16_t base_high;
} __attribute__((packed));

struct IDTPtr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

class IDT {
public:
    static void init();
    static void set_gate(uint8_t num, uint32_t base, uint16_t sel, uint8_t flags);

private:
    static IDTEntry entries[256];
    static IDTPtr ptr;
    static void pic_remap();
    static void pit_init(uint32_t frequency);
};

#endif