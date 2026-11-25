#include "keyboard.hpp"

bool KeyboardDriver::shift_pressed = false;
bool KeyboardDriver::extended_key = false;

// Tabel Scancode Set 1 (Normal)
const char KeyboardDriver::scancode_ascii[128] = {
    0,  27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t', 'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0, 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`',
    0, '\\', 'z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0, ' '
};

// Tabel Scancode Set 1 (Saat tombol Shift ditekan)
const char KeyboardDriver::scancode_ascii_shift[128] = {
    0,  27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t', 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',
    0, 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~',
    0, '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,
    '*', 0, ' '
};

char KeyboardDriver::getchar() {
    while (true) {
        // Cek bit 0 pada port status 0x64 (Output buffer full)
        if (inb(0x64) & 0x01) {
            uint8_t scancode = inb(0x60);

            // Deteksi prefix extended scancode PS/2 (0xE0) untuk tombol panah & PgUp/PgDn
            if (scancode == 0xE0) {
                extended_key = true;
                continue;
            }

            if (extended_key) {
                extended_key = false;

                // Abaikan key release (bit ke-7 bernilai 1)
                if (scancode & 0x80) {
                    continue;
                }

                switch (scancode) {
                    case 0x48: // Arrow Up
                        VGADriver::scroll_up(1);
                        break;
                    case 0x50: // Arrow Down
                        VGADriver::scroll_down(1);
                        break;
                    case 0x49: // Page Up
                        VGADriver::scroll_up(10);
                        break;
                    case 0x51: // Page Down
                        VGADriver::scroll_down(10);
                        break;
                    case 0x47: // Home (ke paling atas)
                        VGADriver::scroll_up(200);
                        break;
                    case 0x4F: // End (kembali ke bawah)
                        VGADriver::scroll_to_bottom();
                        break;
                    default:
                        break;
                }
                continue;
            }

            // Deteksi tombol Left Shift (0x2A) atau Right Shift (0x36) ditekan
            if (scancode == 0x2A || scancode == 0x36) {
                shift_pressed = true;
                continue;
            }
            // Deteksi tombol Left Shift (0xAA) atau Right Shift (0xB6) dilepas
            if (scancode == 0xAA || scancode == 0xB6) {
                shift_pressed = false;
                continue;
            }

            // Abaikan key release lainnya
            if (scancode & 0x80) {
                continue;
            }

            char c = shift_pressed ? scancode_ascii_shift[scancode] : scancode_ascii[scancode];
            if (c != 0) {
                return c;
            }
        }
    }
}

void KeyboardDriver::readline(char* buffer, size_t max_len) {
    size_t idx = 0;
    while (true) {
        char c = getchar();

        if (c == '\n') {
            VGADriver::putchar('\n');
            buffer[idx] = '\0';
            return;
        } else if (c == '\b') {
            if (idx > 0) {
                idx--;
                VGADriver::putchar('\b');
            }
        } else if (idx < max_len - 1) {
            buffer[idx++] = c;
            VGADriver::putchar(c);
        }
    }
}