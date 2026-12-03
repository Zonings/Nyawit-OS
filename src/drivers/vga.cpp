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

void VGADriver::put_at(size_t x, size_t y, char c, uint8_t attr) {
    if (x >= WIDTH || y >= HEIGHT) return;

    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    size_t start_logical = (total_lines > HEIGHT) ? ((total_lines - HEIGHT) - scroll_offset) : 0;
    size_t phys_row = (top_line + start_logical + y) % MAX_HISTORY;
    uint16_t entry = make_vga_entry(c, attr);

    history[phys_row][x] = entry;
    buffer[y * WIDTH + x] = entry;

    if (eflags & 0x200) asm volatile("sti");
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

static void draw_palm_logo_left(size_t start_row) {
    // Legenda karakter:
    // '#' = daun hijau tua (VGA_COLOR_GREEN)
    // '^' = daun hijau muda (VGA_COLOR_LIGHT_GREEN)
    // '@' = buah sawit merah (VGA_COLOR_LIGHT_RED)
    // '+' = batang sawit coklat (VGA_COLOR_BROWN)
    const char* sprite[12] = {
        "    ..^^^...      ",
        "  ^^..^##..^^     ",
        " ^^^..^^#..^^^    ",
        "  ^^^^.^#..^^^^   ",
        " ^^..^.^#..^..^^  ",
        "###..^^^#^^^..### ",
        "###^^^^@@@^^..### ",
        " #^..^@@@@@^..^^^#",
        " ##  ..@@@..  ## #",
        "      .+@+.       ",
        "      .+++.       ",
        "      .+++.       "
    };

    uint8_t dark_green_attr  = VGADriver::make_color(VGA_COLOR_GREEN, VGA_COLOR_BLACK);
    uint8_t light_green_attr = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t fruit_attr       = VGADriver::make_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
    uint8_t trunk_attr       = VGADriver::make_color(VGA_COLOR_BROWN, VGA_COLOR_BLACK);
    uint8_t bg_attr          = VGADriver::make_color(VGA_COLOR_BLACK, VGA_COLOR_BLACK);

    for (size_t r = 0; r < 12; r++) {
        for (size_t c = 0; c < 18; c++) {
            char ch = sprite[r][c];
            if (ch == '#') {
                VGADriver::put_at(1 + c, start_row + r, (char)0xDB, dark_green_attr);
            } else if (ch == '^') {
                VGADriver::put_at(1 + c, start_row + r, (char)0xDB, light_green_attr);
            } else if (ch == '@') {
                VGADriver::put_at(1 + c, start_row + r, (char)0xDB, fruit_attr);
            } else if (ch == '+') {
                VGADriver::put_at(1 + c, start_row + r, (char)0xDB, trunk_attr);
            } else {
                VGADriver::put_at(1 + c, start_row + r, ' ', bg_attr);
            }
        }
    }
}

static void draw_nyawit_two_tone_right(size_t start_row) {
    // Teks NYAWIT OS di sisi kanan: setengah atas HIJAU, setengah bawah COKLAT (VGA_COLOR_BROWN)
    const char* lines[8] = {
        "  ###   # ##   ##  #####  ##   ## ## ######   #####   ###### ",
        "  ####  #  ## ##  ##   ## ##   ## ##   ##    ##   ## ##      ",
        "  ## ## #   ###   ####### ## # ## ##   ##    ##   ##  #####  ",
        "  ##  ###   ##    ##   ## ### ### ##   ##    ##   ##      ## ",
        "  ##   ##   ##    ##   ## ##   ## ##   ##     #####  ######  ",
        "  Bare-Metal x86 32-Bit Operating System - NYAWIT OS         ",
        "  Ketik 'help' untuk bantuan | 'sawitgame' untuk main        ",
        "  Gunakan Panah Atas/Bawah atau PgUp/PgDn untuk scroll       "
    };

    uint8_t upper_green = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t lower_brown = VGADriver::make_color(VGA_COLOR_BROWN, VGA_COLOR_BLACK);

    for (size_t r = 0; r < 8; r++) {
        uint8_t attr = (r < 4) ? upper_green : lower_brown;
        for (size_t c = 0; lines[r][c] != '\0'; c++) {
            char ch = (r < 5 && lines[r][c] == '#') ? (char)0xDB : lines[r][c];
            VGADriver::put_at(20 + c, start_row + r + 1, ch, attr);
        }
    }
}

void VGADriver::print_animated_banner() {
    clear();
    size_t start_row = 1;

    draw_palm_logo_left(start_row);
    draw_nyawit_two_tone_right(start_row);

    row = start_row + 12;
    col = 0;
    update_cursor();
}

void VGADriver::print_banner() {
    print_animated_banner();
}