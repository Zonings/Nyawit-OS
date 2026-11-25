#include "vga.hpp"

uint16_t* VGADriver::buffer = (uint16_t*)0xB8000;
uint16_t VGADriver::history[MAX_HISTORY][WIDTH];
size_t VGADriver::top_line = 0;
size_t VGADriver::total_lines = HEIGHT;
size_t VGADriver::scroll_offset = 0;

size_t VGADriver::row = 0;
size_t VGADriver::col = 0;
uint8_t VGADriver::color = 0x0F;

uint8_t VGADriver::make_color(uint8_t fg, uint8_t bg) {
    return fg | (bg << 4);
}

uint16_t VGADriver::make_vga_entry(char c, uint8_t color) {
    uint16_t c16 = (uint8_t)c;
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

void VGADriver::set_cursor_visible(bool visible) {
    outb(0x3D4, 0x0A);
    uint8_t cursor_start = inb(0x3D5);
    if (visible) {
        cursor_start &= ~0x20; // Bit 5 = 0 -> kursor aktif
    } else {
        cursor_start |= 0x20;  // Bit 5 = 1 -> sembunyikan kursor saat mode scrollback
    }
    outb(0x3D4, 0x0A);
    outb(0x3D5, cursor_start);
}

void VGADriver::update_cursor() {
    if (scroll_offset > 0) {
        set_cursor_visible(false);
        return;
    }

    set_cursor_visible(true);
    size_t screen_row = row - (total_lines - HEIGHT);
    uint16_t pos = (uint16_t)(screen_row * WIDTH + col);
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)((pos >> 8) & 0xFF));
}

void VGADriver::render() {
    size_t max_scroll = (total_lines > HEIGHT) ? (total_lines - HEIGHT) : 0;
    if (scroll_offset > max_scroll) {
        scroll_offset = max_scroll;
    }

    size_t start_logical = (total_lines - HEIGHT) - scroll_offset;

    for (size_t y = 0; y < HEIGHT; y++) {
        size_t phys_row = (top_line + start_logical + y) % MAX_HISTORY;
        for (size_t x = 0; x < WIDTH; x++) {
            buffer[y * WIDTH + x] = history[phys_row][x];
        }
    }

    // Tampilkan indikator kecil di pojok kanan atas jika sedang melihat riwayat atas
    if (scroll_offset > 0) {
        const char* label = "[SCROLL MODE - PgDn/Bawah]";
        size_t len = 0;
        while (label[len] != '\0') len++;

        uint8_t badge_color = make_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_BROWN);
        size_t start_x = WIDTH - len;
        for (size_t i = 0; i < len; i++) {
            buffer[start_x + i] = make_vga_entry(label[i], badge_color);
        }
    }

    update_cursor();
}

void VGADriver::clear() {
    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    uint16_t blank = make_vga_entry(' ', color);
    for (size_t y = 0; y < MAX_HISTORY; y++) {
        for (size_t x = 0; x < WIDTH; x++) {
            history[y][x] = blank;
        }
    }

    top_line = 0;
    total_lines = HEIGHT;
    scroll_offset = 0;
    row = 0;
    col = 0;

    render();

    if (eflags & 0x200) asm volatile("sti");
}

void VGADriver::scroll_up(size_t lines) {
    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    size_t max_scroll = (total_lines > HEIGHT) ? (total_lines - HEIGHT) : 0;
    if (scroll_offset + lines > max_scroll) {
        scroll_offset = max_scroll;
    } else {
        scroll_offset += lines;
    }

    render();

    if (eflags & 0x200) asm volatile("sti");
}

void VGADriver::scroll_down(size_t lines) {
    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    if (lines >= scroll_offset) {
        scroll_offset = 0;
    } else {
        scroll_offset -= lines;
    }

    render();

    if (eflags & 0x200) asm volatile("sti");
}

void VGADriver::scroll_to_bottom() {
    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    if (scroll_offset != 0) {
        scroll_offset = 0;
        render();
    }

    if (eflags & 0x200) asm volatile("sti");
}

void VGADriver::putchar(char c) {
    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    bool need_full_render = false;

    // Jika sedang scroll ke atas lalu ada output/ketikan baru, otomatis turun ke bawah
    if (scroll_offset > 0) {
        scroll_offset = 0;
        need_full_render = true;
    }

    size_t phys_row = (top_line + row) % MAX_HISTORY;

    if (c == '\n') {
        col = 0;
        row++;
    } else if (c == '\b') {
        if (col > 0) {
            col--;
            uint16_t blank = make_vga_entry(' ', color);
            history[phys_row][col] = blank;
            if (!need_full_render) {
                size_t screen_row = row - (total_lines - HEIGHT);
                buffer[screen_row * WIDTH + col] = blank;
            }
        }
    } else if (c == '\t') {
        col = (col + 4) & ~(4 - 1);
        if (col >= WIDTH) {
            col = 0;
            row++;
        }
    } else {
        uint16_t entry = make_vga_entry(c, color);
        history[phys_row][col] = entry;
        if (!need_full_render) {
            size_t screen_row = row - (total_lines - HEIGHT);
            buffer[screen_row * WIDTH + col] = entry;
        }
        col++;
        if (col >= WIDTH) {
            col = 0;
            row++;
        }
    }

    // Jika baris baru melewati kapasitas layar bawah, tambahkan baris ke ring buffer
    if (row >= total_lines) {
        uint16_t blank = make_vga_entry(' ', color);
        if (total_lines < MAX_HISTORY) {
            size_t new_phys = (top_line + total_lines) % MAX_HISTORY;
            for (size_t x = 0; x < WIDTH; x++) {
                history[new_phys][x] = blank;
            }
            total_lines++;
        } else {
            for (size_t x = 0; x < WIDTH; x++) {
                history[top_line][x] = blank;
            }
            top_line = (top_line + 1) % MAX_HISTORY;
            row = MAX_HISTORY - 1;
        }
        need_full_render = true;
    }

    if (need_full_render) {
        render();
    } else {
        update_cursor();
    }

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
    static const char* const banner[5] = {
        "  ###   # ##   ##  #####  ##   ## ## ######   #####   ###### ",
        "  ####  #  ## ##  ##   ## ##   ## ##   ##    ##   ## ##      ",
        "  ## ## #   ###   ####### ## # ## ##   ##    ##   ##  #####  ",
        "  ##  ###   ##    ##   ## ### ### ##   ##    ##   ##      ## ",
        "  ##   ##   ##    ##   ## ##   ## ##   ##     #####  ######  "
    };

    putchar('\n');
    set_color(VGA_COLOR_WHITE, VGA_COLOR_BLACK);
    for (size_t r = 0; r < 5; r++) {
        for (size_t c = 0; banner[r][c] != '\0'; c++) {
            putchar(banner[r][c] == '#' ? (char)0xDB : ' ');
        }
        putchar('\n');
    }
    putchar('\n');

    set_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
    println("  Bare-Metal x86 32-Bit Operating System v1.0");
    set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    println("  Ketik 'help' untuk bantuan. Gunakan Panah Atas/Bawah atau PgUp/PgDn untuk scroll.\n");
}