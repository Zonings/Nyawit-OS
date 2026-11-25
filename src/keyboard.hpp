#ifndef KEYBOARD_HPP
#define KEYBOARD_HPP

#include "vga.hpp"

class KeyboardDriver {
public:
    static char getchar();
    static void readline(char* buffer, size_t max_len);

private:
    static bool shift_pressed;
    static bool extended_key;
    static const char scancode_ascii[128];
    static const char scancode_ascii_shift[128];
};

#endif