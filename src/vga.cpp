#include "vga.hpp"

uint16_t* VGADriver::buffer = (uint16_t*)0xB8000;
size_t VGADriver::row = 0;
size_t VGADriver::col = 0;
uint8_t VGADriver::color = 0x0F;

uint8_t VGADriver::make_color(uint8_t fg, uint8_t bg) {
    return fg | (bg << 4);
}

uint16_t VGADriver::make_vga_entry(char c, uint8_t color) {
    uint16_t c16 = c;
    uint16_t color16 = color;
    return c16 | (color16 << 8);
}

void VGADriver::init() {
    color = make_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    clear();
}

void VGADriver::set_color(uint8_t fg, uint8_t bg) {
    color = make_color(fg, bg);
}

void VGADriver::clear() {
    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    for (size_t y = 0; y < HEIGHT; y++) {
        for (size_t x = 0; x < WIDTH; x++) {
            const size_t index = y * WIDTH + x;
            buffer[index] = make_vga_entry(' ', color);
        }
    }
    row = 0;
    col = 0;
    update_cursor();

    if (eflags & 0x200) asm volatile("sti");
}

void VGADriver::scroll() {
    if (row < HEIGHT) return;

    // Geser seluruh baris ke atas sebanyak 1 baris
    for (size_t y = 0; y < HEIGHT - 1; y++) {
        for (size_t x = 0; x < WIDTH; x++) {
            buffer[y * WIDTH + x] = buffer[(y + 1) * WIDTH + x];
        }
    }

    // Kosongkan baris paling bawah
    for (size_t x = 0; x < WIDTH; x++) {
        buffer[(HEIGHT - 1) * WIDTH + x] = make_vga_entry(' ', color);
    }

    row = HEIGHT - 1;
}

void VGADriver::update_cursor() {
    uint16_t pos = row * WIDTH + col;
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)((pos >> 8) & 0xFF));
}

void VGADriver::putchar(char c) {
    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    if (c == '\n') {
        col = 0;
        row++;
    } else if (c == '\b') {
        if (col > 0) {
            col--;
            buffer[row * WIDTH + col] = make_vga_entry(' ', color);
        }
    } else if (c == '\t') {
        col = (col + 4) & ~(4 - 1);
        if (col >= WIDTH) {
            col = 0;
            row++;
        }
    } else {
        const size_t index = row * WIDTH + col;
        buffer[index] = make_vga_entry(c, color);
        col++;
        if (col >= WIDTH) {
            col = 0;
            row++;
        }
    }

    scroll();
    update_cursor();

    if (eflags & 0x200) asm volatile("sti");
}

void VGADriver::print(const char* str) {
    for (size_t i = 0; str[i] != '\0'; i++) {
        putchar(str[i]);
    }
}

void VGADriver::println(const char* str) {
    print(str);
    putchar('\n');
}

void VGADriver::print_colored(const char* str, uint8_t fg, uint8_t bg) {
    uint8_t old_color = color;
    set_color(fg, bg);
    print(str);
    color = old_color;
}

void VGADriver::print_banner() {
    set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    println("======================================================================");
    println("  _   _ __   __ ___  _    _  ___  _____    ___   ____  ");
    println(" | \\ | |\\ \\ / // _ \\| |  | ||_ _||_   _|  / _ \\ / ___| ");
    println(" |  \\| | \\ V /| |_| | |  | | | |   | |   | | | |\\___ \\ ");
    println(" | |\\  |  | | |  _  | |/\\| | | |   | |   | |_| | ___) |");
    println(" |_| \\_|  |_| |_| |_|__/\\__|___|   |_|    \\___/ |____/ ");
    println("                                                       ");
    set_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
    println("       Bare-Metal x86 32-Bit Operating System v1.0        ");
    set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    println("======================================================================");
    set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    println("Ketik 'help' untuk melihat daftar perintah yang tersedia.\n");
}