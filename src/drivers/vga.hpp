#ifndef VGA_HPP
#define VGA_HPP

// Definisi tipe data freestanding tanpa library standar
typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef unsigned int   size_t;

enum VGAColor {
    VGA_COLOR_BLACK = 0,
    VGA_COLOR_BLUE = 1,
    VGA_COLOR_GREEN = 2,
    VGA_COLOR_CYAN = 3,
    VGA_COLOR_RED = 4,
    VGA_COLOR_MAGENTA = 5,
    VGA_COLOR_BROWN = 6,
    VGA_COLOR_LIGHT_GREY = 7,
    VGA_COLOR_DARK_GREY = 8,
    VGA_COLOR_LIGHT_BLUE = 9,
    VGA_COLOR_LIGHT_GREEN = 10,
    VGA_COLOR_LIGHT_CYAN = 11,
    VGA_COLOR_LIGHT_RED = 12,
    VGA_COLOR_LIGHT_MAGENTA = 13,
    VGA_COLOR_LIGHT_BROWN = 14, // Kuning
    VGA_COLOR_WHITE = 15,
};

// Fungsi helper I/O Port x86
static inline void outb(uint16_t port, uint8_t val) {
    asm volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    asm volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

class VGADriver {
public:
    static const size_t WIDTH = 80;
    static const size_t HEIGHT = 25;
    static const size_t MAX_HISTORY = 200; // Menyimpan hingga 200 baris riwayat

    static void init();
    static void clear();
    static void set_color(uint8_t fg, uint8_t bg);
    static uint8_t make_color(uint8_t fg, uint8_t bg);
    static void put_at(size_t x, size_t y, char c, uint8_t attr);
    static void putchar(char c);
    static void print(const char* str);
    static void println(const char* str);
    static void print_colored(const char* str, uint8_t fg, uint8_t bg = VGA_COLOR_BLACK);
    static void print_banner();
    static void print_animated_banner();

    // Akses riwayat scrollback untuk snapshot dashboard
    static size_t get_history_line_count();
    static uint16_t get_history_entry(size_t logical_row, size_t x);

    // Kontrol Scrollback Terminal
    static void scroll_up(size_t lines = 1);
    static void scroll_down(size_t lines = 1);
    static void scroll_to_bottom();

private:
    static uint16_t* buffer;
    static uint16_t history[MAX_HISTORY][WIDTH];
    static size_t top_line;
    static size_t total_lines;
    static size_t scroll_offset;

    static size_t row;
    static size_t col;
    static uint8_t color;

    static void render();
    static void update_cursor();
    static void set_cursor_visible(bool visible);
    static uint16_t make_vga_entry(char c, uint8_t color);
};

#endif