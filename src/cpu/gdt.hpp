#ifndef GDT_HPP
#define GDT_HPP

#include "../drivers/vga.hpp"

struct GDTEntry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_middle;
    uint8_t  access;
    uint8_t  granularity;
    uint8_t  base_high;
} __attribute__((packed));

struct GDTPtr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

class GDT {
public:
    static void init();

private:
    static GDTEntry entries[3];
    static GDTPtr ptr;
    static void set_gate(int num, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran);
};

#endif