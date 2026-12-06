#include "../drivers/vga.hpp"
#include "../drivers/keyboard.hpp"
#include "../cpu/gdt.hpp"
#include "../cpu/idt.hpp"
#include "sync.hpp"
#include "deadlock.hpp"
#include "../apps/sawit_game.hpp"
#include "kernel.hpp"
#include "../fs/vfs.hpp"

typedef unsigned long long uint64_t;

struct MenuEntry {
    const char* label;
    const char* cmd_name;
    const char* hint;
    bool needs_input;
    const char* input_prompt;
};

int k_strcmp(const char* s1, const char* s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

int k_strncmp(const char* s1, const char* s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (s1[i] != s2[i] || s1[i] == '\0' || s2[i] == '\0') {
            return (unsigned char)s1[i] - (unsigned char)s2[i];
        }
    }
    return 0;
}

size_t k_strlen(const char* str) {
    size_t len = 0;
    while (str[len] != '\0') len++;
    return len;
}

static void k_strcpy(char* dst, const char* src, size_t max_len) {
    size_t i = 0;
    while (src[i] != '\0' && i + 1 < max_len) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

char* k_trim(char* str) {
    while (*str == ' ') str++;
    if (*str == 0) return str;
    char* end = str + k_strlen(str) - 1;
    while (end > str && *end == ' ') end--;
    end[1] = '\0';
    return str;
}

static bool k_parse_u64(const char* str, uint64_t* out_val, const char** next_pos) {
    while (*str == ' ') str++;

    if (*str < '0' || *str > '9') {
        return false;
    }

    uint64_t val = 0;
    while (*str >= '0' && *str <= '9') {
        val = (val * 10ULL) + (uint64_t)(*str - '0');
        str++;
    }

    if (*str != '\0' && *str != ' ') {
        return false;
    }

    *out_val = val;
    if (next_pos != nullptr) {
        *next_pos = str;
    }
    return true;
}

static void k_print_u64(uint64_t num) {
    if (num == 0) {
        VGADriver::putchar('0');
        return;
    }

    char buf[24];
    int i = 0;
    while (num > 0) {
        buf[i++] = '0' + (char)(num % 10ULL);
        num /= 10ULL;
    }

    while (i > 0) {
        VGADriver::putchar(buf[--i]);
    }
}

void cmd_timbang(const char* args) {
    uint64_t berat_kg = 0;
    uint64_t harga_per_kg = 0;
    const char* after_berat = nullptr;
    const char* after_harga = nullptr;

    if (!k_parse_u64(args, &berat_kg, &after_berat) ||
        !k_parse_u64(after_berat, &harga_per_kg, &after_harga)) {
        VGADriver::print_colored("\n[ERROR] Format salah. Gunakan: timbang <berat_kg> <harga_per_kg>\n", VGA_COLOR_LIGHT_RED);
        VGADriver::println("Contoh: timbang 1500 2800\n");
        return;
    }

    while (*after_harga == ' ') after_harga++;
    if (*after_harga != '\0') {
        VGADriver::print_colored("\n[ERROR] Terlalu banyak argumen. Format: timbang <berat_kg> <harga_per_kg>\n\n", VGA_COLOR_LIGHT_RED);
        return;
    }

    if (berat_kg == 0 || harga_per_kg == 0) {
        VGADriver::print_colored("\n[ERROR] Berat dan harga harus lebih dari 0.\n\n", VGA_COLOR_LIGHT_RED);
        return;
    }

    uint64_t total_kotor = berat_kg * harga_per_kg;
    uint64_t potongan_sortasi = (total_kotor * 3ULL) / 100ULL;
    uint64_t pendapatan_bersih = total_kotor - potongan_sortasi;

    VGADriver::print_colored("\n=== HASIL TIMBANGAN TBS (TANDAN BUAH SEGAR) ===\n", VGA_COLOR_LIGHT_GREEN);

    VGADriver::print("  Berat TBS         : ");
    k_print_u64(berat_kg);
    VGADriver::println(" kg");

    VGADriver::print("  Harga / kg        : Rp ");
    k_print_u64(harga_per_kg);
    VGADriver::println("");

    VGADriver::print("  Total Kotor       : Rp ");
    k_print_u64(total_kotor);
    VGADriver::println("");

    VGADriver::print("  Potongan (3%%)    : Rp ");
    VGADriver::set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
    k_print_u64(potongan_sortasi);
    VGADriver::println("");

    VGADriver::set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    VGADriver::print("  Pendapatan Bersih : Rp ");
    VGADriver::set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    k_print_u64(pendapatan_bersih);
    VGADriver::println("\n");

    VGADriver::set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
}

void cmd_help() {
    VGADriver::print_colored("\nDaftar Perintah NYAWIT OS :\n", VGA_COLOR_LIGHT_CYAN);
    VGADriver::println("  help             - Menampilkan daftar perintah yang tersedia");
    VGADriver::println("  menu             - Kembali ke layar kategori menu OS");
    VGADriver::println("  cli              - Masuk ke shell CLI interaktif");
    VGADriver::println("  clear            - Membersihkan layar terminal VGA");
    VGADriver::println("  team             - Menampilkan identitas anggota kelompok");
    VGADriver::println("  credits          - Menampilkan pembagian jobdesk tim");
    VGADriver::println("  about            - Menampilkan deskripsi arsitektur NYAWIT OS");
    VGADriver::println("  timbang <kg> <rp>- Kalkulator harga TBS (potongan sortasi 3%)");
    VGADriver::println("  sawitgame        - Minigame truk sawit, grafik CPO, & panen");
    VGADriver::println("  meminfo          - Menampilkan kapasitas memori terpakai & tersedia");
    VGADriver::println("  testmem          - Uji alokasi, dealokasi (free), & Out of Memory");
    VGADriver::println("  ps               - Menampilkan tabel Thread Control Block (TCB)");
    VGADriver::println("  testthread       - Uji 2 kernel thread & transisi 5 status (Kooperatif)");
    VGADriver::println("  preempt          - Uji Preemptive Round-Robin Scheduler (PIT IRQ0)");
    VGADriver::println("  testsync         - Uji race condition vs Mutex");
    VGADriver::println("  deadlock         - Demo deadlock (circular wait)");
    VGADriver::println("  deadlockfix      - Solusi deadlock dengan lock ordering");
    VGADriver::println("  ls               - Lihat daftar file dan folder");
    VGADriver::println("  touch <f>        - Bikin file kosong baru");
    VGADriver::println("  write <f> <t>    - Tulis isi file (isi lama diganti)");
    VGADriver::println("  append <f> <t>   - Tambah tulisan di akhir file");
    VGADriver::println("  cat <f>          - Baca isi file");
    VGADriver::println("  rm <f>           - Hapus file atau folder kosong");
    VGADriver::println("  su <user>/<root> - Pindah user (su root <sandi> atau su user)");
    VGADriver::println("  izintest         - Tes otomatis hak akses\n");
}

void cmd_team() {
    VGADriver::print_colored("\n=== TIM PENGEMBANG NYAWIT OS ===\n", VGA_COLOR_LIGHT_BROWN);
    VGADriver::println("  1. M. Arya Satya          - 11251026");
    VGADriver::println("  2. Hanif Rizqy Fadhilah   - 11251054");
    VGADriver::println("  3. Kenzo Faeyza Xavier    - 11251058");
    VGADriver::println("  4. Ajeng Sukalis          - 11251080\n");
}

void cmd_credits() {
    VGADriver::print_colored("\n=== JOBDESK TIM PENGEMBANG NYAWIT OS ===\n", VGA_COLOR_LIGHT_BROWN);
    VGADriver::println("  1. Arya  - Bootstrapping & CLI Kernel / Penjadwalan CPU Preemptive");
    VGADriver::println("  2. Hanif - Sinkronisasi / Deadlock");
    VGADriver::println("  3. Kenzo - Pengelolaan Proses & Thread / Alokasi Memori Dinamis");
    VGADriver::println("  4. Ajeng - Virtual File System (VFS) Sederhana / Proteksi & Hak Akses\n");
}

void cmd_about() {
    VGADriver::print_colored("\n=== TENTANG NYAWIT OS ===\n", VGA_COLOR_LIGHT_GREEN);
    VGADriver::println("NYAWIT OS adalah sistem operasi monolitik miniatur berbasis bare-metal");
    VGADriver::println("pada arsitektur x86 32-bit (i386). Dirancang menggunakan C++ Freestanding");
    VGADriver::println("dan NASM Assembly sesuai spesifikasi Multiboot v1.\n");
}

static bool g_force_cli_mode = false;

void execute_command(char* raw_input) {
    char* cmd = k_trim(raw_input);

    if (k_strlen(cmd) == 0) {
        return;
    } else if (k_strcmp(cmd, "help") == 0) {
        cmd_help();
    } else if (k_strcmp(cmd, "menu") == 0) {
        g_force_cli_mode = false;
    } else if (k_strcmp(cmd, "cli") == 0) {
        g_force_cli_mode = true;
    } else if (k_strcmp(cmd, "clear") == 0) {
        VGADriver::clear();
    } else if (k_strcmp(cmd, "team") == 0) {
        cmd_team();
    } else if (k_strcmp(cmd, "credits") == 0) {
        cmd_credits();
    } else if (k_strcmp(cmd, "about") == 0) {
        cmd_about();
    } else if (k_strcmp(cmd, "timbang") == 0 || k_strncmp(cmd, "timbang ", 8) == 0) {
        const char* args = (k_strlen(cmd) > 7) ? (cmd + 7) : "";
        cmd_timbang(args);
    } else if (k_strcmp(cmd, "sawitgame") == 0) {
        cmd_sawit_game();
    } else if (k_strcmp(cmd, "meminfo") == 0) {
        cmd_meminfo();
    } else if (k_strcmp(cmd, "testmem") == 0) {
        cmd_test_mem();
    } else if (k_strcmp(cmd, "ps") == 0) {
        cmd_ps();
    } else if (k_strcmp(cmd, "testthread") == 0) {
        cmd_test_threads();
    } else if (k_strcmp(cmd, "preempt") == 0) {
        cmd_test_preemptive();
    } else if (k_strcmp(cmd, "testsync") == 0) {
        test_synchronization();
    } else if (k_strcmp(cmd, "deadlock") == 0) {
        test_deadlock_demo();
    } else if (k_strcmp(cmd, "deadlockfix") == 0) {
        test_deadlock_fix();
    } else if (vfs_handle_command(cmd)) {
        // perintah VFS sudah ditangani
    } else {
        VGADriver::print_colored("[ERROR] Perintah tidak dikenali: '", VGA_COLOR_LIGHT_RED);
        VGADriver::print_colored(cmd, VGA_COLOR_LIGHT_RED);
        VGADriver::print_colored("'. Ketik 'help' untuk bantuan.\n", VGA_COLOR_LIGHT_RED);
    }
}

static void os_put_str(size_t x, size_t y, const char* s, uint8_t attr) {
    for (size_t i = 0; s[i] != '\0' && (x + i) < VGADriver::WIDTH; i++) {
        VGADriver::put_at(x + i, y, s[i], attr);
    }
}

static void os_put_str_clipped(size_t x, size_t y, size_t max_x, const char* s, uint8_t attr) {
    for (size_t i = 0; s[i] != '\0' && (x + i) < max_x && (x + i) < VGADriver::WIDTH; i++) {
        VGADriver::put_at(x + i, y, s[i], attr);
    }
}

static void os_put_wrapped_lines(size_t x, size_t y, size_t max_x, size_t max_lines, const char* s, uint8_t attr) {
    if (x >= max_x || max_lines == 0 || s == nullptr) return;
    size_t line_w = max_x - x;
    size_t pos = 0;
    size_t total_len = k_strlen(s);

    for (size_t line = 0; line < max_lines && pos < total_len; line++) {
        while (pos < total_len && line > 0 && s[pos] == ' ') {
            pos++;
        }
        if (pos >= total_len) break;

        size_t chunk_len = total_len - pos;
        if (chunk_len > line_w) {
            size_t space_idx = line_w;
            while (space_idx > 0 && s[pos + space_idx] != ' ') {
                space_idx--;
            }
            chunk_len = (space_idx > 0) ? space_idx : line_w;
        }

        for (size_t i = 0; i < chunk_len && (x + i) < max_x && (x + i) < VGADriver::WIDTH; i++) {
            VGADriver::put_at(x + i, y + line, s[pos + i], attr);
        }
        pos += chunk_len;
    }
}

static void os_fill_rect(size_t x, size_t y, size_t w, size_t h, char ch, uint8_t attr) {
    for (size_t r = 0; r < h && (y + r) < VGADriver::HEIGHT; r++) {
        for (size_t c = 0; c < w && (x + c) < VGADriver::WIDTH; c++) {
            VGADriver::put_at(x + c, y + r, ch, attr);
        }
    }
}

static char scancode_to_char(uint8_t sc, bool shift) {
    static const char lower_map[128] = {
        0, 27, '1','2','3','4','5','6','7','8','9','0','-','=', '\b', '\t',
        'q','w','e','r','t','y','u','i','o','p','[',']','\n', 0,
        'a','s','d','f','g','h','j','k','l',';','\'','`', 0, '\\',
        'z','x','c','v','b','n','m',',','.','/', 0, '*', 0, ' ',
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    };
    static const char upper_map[128] = {
        0, 27, '!','@','#','$','%','^','&','*','(',')','_','+', '\b', '\t',
        'Q','W','E','R','T','Y','U','I','O','P','{','}','\n', 0,
        'A','S','D','F','G','H','J','K','L',':','"','~', 0, '|',
        'Z','X','C','V','B','N','M','<','>','?', 0, '*', 0, ' ',
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
    };
    if (sc >= 128) return 0;
    return shift ? upper_map[sc] : lower_map[sc];
}

// Kotak persegi panjang hitam stabil di bagian bawah layar untuk mengetik argumen perintah
static bool popup_bottom_input(const char* title, const char* placeholder, char* out_buf, size_t max_len) {
    uint8_t black_fill  = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t box_border  = VGADriver::make_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
    uint8_t prompt_attr = VGADriver::make_color(VGA_COLOR_BROWN, VGA_COLOR_BLACK);
    uint8_t text_attr   = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);

    size_t bx = 2;
    size_t by = 18;
    size_t bw = VGADriver::WIDTH - 4;
    size_t bh = 6;

    size_t len = 0;
    out_buf[0] = '\0';
    bool shift = false;
    bool need_redraw = true;

    while (inb(0x64) & 0x01) {
        (void)inb(0x60);
    }

    while (true) {
        if (need_redraw) {
            os_fill_rect(bx, by, bw, bh, ' ', black_fill);
            for (size_t c = 0; c < bw; c++) {
                VGADriver::put_at(bx + c, by, '-', box_border);
                VGADriver::put_at(bx + c, by + bh - 1, '-', box_border);
            }
            for (size_t r = 0; r < bh; r++) {
                VGADriver::put_at(bx, by + r, '|', box_border);
                VGADriver::put_at(bx + bw - 1, by + r, '|', box_border);
            }

            os_put_str_clipped(bx + 2, by, bx + bw - 2, title, text_attr);
            os_put_str_clipped(bx + 2, by + 1, bx + bw - 2, placeholder, prompt_attr);
            os_put_str_clipped(bx + 2, by + 3, bx + 4, "> ", text_attr);

            os_fill_rect(bx + 4, by + 3, bw - 6, 1, ' ', black_fill);
            out_buf[len] = '\0';
            os_put_str_clipped(bx + 4, by + 3, bx + bw - 3, out_buf, text_attr);
            if (bx + 4 + len < bx + bw - 2) {
                VGADriver::put_at(bx + 4 + len, by + 3, '_', text_attr);
            }

            os_put_str_clipped(bx + 2, by + 4, bx + bw - 2, "[ENTER/Z: Jalankan]  [ESC: Batal]", prompt_attr);
            need_redraw = false;
        }

        if (inb(0x64) & 0x01) {
            uint8_t sc = inb(0x60);
            if (sc == 0x2A || sc == 0x36) {
                shift = true;
            } else if (sc == 0xAA || sc == 0xB6) {
                shift = false;
            } else if (!(sc & 0x80)) {
                if (sc == 0x01) { // ESC cancel
                    return false;
                } else if (sc == 0x1C) { // ENTER submit
                    return true;
                } else if (sc == 0x0E) { // Backspace
                    if (len > 0) {
                        len--;
                        out_buf[len] = '\0';
                        need_redraw = true;
                    }
                } else {
                    char ch = scancode_to_char(sc, shift);
                    if (ch >= 32 && ch < 127 && len + 1 < max_len && (bx + 5 + len) < (bx + bw - 2)) {
                        out_buf[len++] = ch;
                        out_buf[len] = '\0';
                        need_redraw = true;
                    }
                }
            }
        }
    }
}

// Snapshot buffer teks VGA untuk dirender di panel kanan dashboard
// Baris terakhir (row 24) dikosongkan di snapshot agar teks bottom-bar tidak ikut terekam.
static uint16_t g_output_snapshot[VGADriver::HEIGHT][VGADriver::WIDTH];
static bool g_has_output_snapshot = false;
static char g_last_cmd_label[128] = "";
static int g_output_hscroll = 0;
static int g_output_vscroll = 0; // 0 = tampilan paling bawah/terbaru, > 0 = geser ke atas (riwayat atas)
static const int OUTPUT_PANEL_ROWS = 19; // baris 4..22 (baris 23 = spasi, baris 24 = footer)

static int find_last_non_empty_row() {
    for (int y = (int)VGADriver::HEIGHT - 2; y >= 0; y--) {
        for (size_t x = 0; x < VGADriver::WIDTH; x++) {
            char ch = (char)(g_output_snapshot[y][x] & 0xFF);
            if (ch != ' ' && ch != '\0') {
                return y;
            }
        }
    }
    return 0;
}

static int compute_max_vscroll() {
    int last_row = find_last_non_empty_row();
    int total_used_rows = last_row + 1;
    int max_vs = total_used_rows - OUTPUT_PANEL_ROWS;
    return (max_vs > 0) ? max_vs : 0;
}

static int compute_max_hscroll(size_t right_w, int snap_start_row) {
    int max_len = 0;
    for (int r = 0; r < OUTPUT_PANEL_ROWS && (snap_start_row + r) < (int)VGADriver::HEIGHT - 1; r++) {
        int sy = snap_start_row + r;
        int last_non_space = -1;
        for (size_t x = 0; x < VGADriver::WIDTH; x++) {
            char ch = (char)(g_output_snapshot[sy][x] & 0xFF);
            if (ch != ' ' && ch != '\0') {
                last_non_space = (int)x;
            }
        }
        if (last_non_space + 1 > max_len) {
            max_len = last_non_space + 1;
        }
    }
    int diff = max_len - (int)right_w;
    return (diff > 0) ? diff : 0;
}

static void capture_vga_snapshot(const char* full_cmd) {
    uint16_t* vga_mem = (uint16_t*)0xB8000;
    uint8_t blank_attr = VGADriver::make_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    uint16_t blank_cell = (uint16_t)(uint8_t)' ' | ((uint16_t)blank_attr << 8);

    for (size_t y = 0; y < VGADriver::HEIGHT; y++) {
        for (size_t x = 0; x < VGADriver::WIDTH; x++) {
            if (y == VGADriver::HEIGHT - 1) {
                g_output_snapshot[y][x] = blank_cell;
            } else {
                g_output_snapshot[y][x] = vga_mem[y * VGADriver::WIDTH + x];
            }
        }
    }
    k_strcpy(g_last_cmd_label, full_cmd, sizeof(g_last_cmd_label));
    g_has_output_snapshot = true;
    g_output_hscroll = 0;
    g_output_vscroll = 0;
}

// Render dashboard split: daftar perintah di sisi kiri (cols 0..26), output di sisi kanan (cols 28..79)
static void draw_dashboard_view(const char* cat_title, const MenuEntry* entries, int count, int selected, int scroll_top, bool is_loading = false, char spinner_ch = '|') {
    const size_t left_w  = 27;
    const size_t right_x = 28;
    const size_t right_w = VGADriver::WIDTH - right_x;

    uint8_t header_attr = VGADriver::make_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREEN);
    uint8_t border_attr = VGADriver::make_color(VGA_COLOR_BROWN, VGA_COLOR_BLACK);
    uint8_t title_attr  = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    uint8_t yellow_attr = VGADriver::make_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
    uint8_t brown_attr  = VGADriver::make_color(VGA_COLOR_BROWN, VGA_COLOR_BLACK);
    uint8_t sel_attr    = VGADriver::make_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREEN);
    uint8_t norm_attr   = VGADriver::make_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
    uint8_t panel_bg    = VGADriver::make_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);

    os_fill_rect(0, 0, VGADriver::WIDTH, VGADriver::HEIGHT, ' ', panel_bg);
    os_fill_rect(0, 0, left_w, VGADriver::HEIGHT, ' ', norm_attr);

    os_fill_rect(0, 0, VGADriver::WIDTH, 1, ' ', header_attr);
    os_put_str_clipped(1, 0, VGADriver::WIDTH - 1, "NYAWIT OS DASHBOARD", header_attr);

    for (size_t y = 1; y < VGADriver::HEIGHT - 1; y++) {
        VGADriver::put_at(left_w - 1, y, '|', border_attr);
    }

    os_put_str_clipped(1, 2, left_w - 2, cat_title, title_attr);
    if (scroll_top > 0) {
        os_put_str_clipped(19, 2, left_w - 2, "[^]", yellow_attr);
    }

    int list_top = 4;
    int max_vis = 11;
    for (int i = 0; i < max_vis && (scroll_top + i) < count; i++) {
        int idx = scroll_top + i;
        size_t ry = (size_t)(list_top + i);
        uint8_t attr = (idx == selected) ? sel_attr : norm_attr;
        os_fill_rect(1, ry, left_w - 2, 1, ' ', attr);
        os_put_str_clipped(1, ry, left_w - 2, (idx == selected) ? ">" : " ", attr);
        os_put_str_clipped(2, ry, left_w - 2, entries[idx].label, attr);
    }

    if (scroll_top + max_vis < count) {
        os_put_str_clipped(19, 15, left_w - 2, "[v]", yellow_attr);
    }

    os_put_str_clipped(1, 16, left_w - 2, "HINT:", brown_attr);
    os_put_wrapped_lines(1, 17, left_w - 2, 2, entries[selected].hint, yellow_attr);
    if (entries[selected].needs_input) {
        os_put_str_clipped(1, 20, left_w - 2, "[Perlu input bawah]", title_attr);
    } else {
        os_put_str_clipped(1, 20, left_w - 2, "[Z/ENTER utk jalankan]", brown_attr);
    }

    os_put_str_clipped(right_x, 2, VGADriver::WIDTH - 1, "=== OUTPUT PANEL ===", title_attr);

    if (is_loading) {
        os_put_str_clipped(right_x + 22, 2, VGADriver::WIDTH - 1, "MENJALANKAN...", yellow_attr);
        VGADriver::put_at(right_x, 5, spinner_ch, title_attr);
        os_put_str_clipped(right_x + 2, 5, VGADriver::WIDTH - 1, "Menjalankan perintah di lapisan bawah...", yellow_attr);
        os_put_str_clipped(right_x + 2, 7, VGADriver::WIDTH - 1, "Harap tunggu hingga proses selesai.", brown_attr);
    } else if (g_has_output_snapshot) {
        int max_vs = compute_max_vscroll();
        if (g_output_vscroll > max_vs) {
            g_output_vscroll = max_vs;
        }
        if (g_output_vscroll < 0) {
            g_output_vscroll = 0;
        }

        int last_row = find_last_non_empty_row();
        int base_start = ((last_row + 1) > OUTPUT_PANEL_ROWS) ? ((last_row + 1) - OUTPUT_PANEL_ROWS) : 0;
        int snap_start_row = base_start - g_output_vscroll;
        if (snap_start_row < 0) {
            snap_start_row = 0;
        }

        int max_hs = compute_max_hscroll(right_w, snap_start_row);
        if (g_output_hscroll > max_hs) {
            g_output_hscroll = max_hs;
        }
        if (g_output_hscroll < 0) {
            g_output_hscroll = 0;
        }

        os_put_str_clipped(right_x + 21, 2, VGADriver::WIDTH - 1, "Y:", brown_attr);
        if (g_output_vscroll < max_vs) {
            VGADriver::put_at(right_x + 23, 2, '^', yellow_attr);
        }
        if (g_output_vscroll > 0) {
            VGADriver::put_at(right_x + 24, 2, 'v', yellow_attr);
        }

        os_put_str_clipped(right_x + 26, 2, VGADriver::WIDTH - 1, "X:", brown_attr);
        if (g_output_hscroll > 0) {
            VGADriver::put_at(right_x + 28, 2, '<', yellow_attr);
        }
        if (g_output_hscroll < max_hs) {
            VGADriver::put_at(right_x + 29, 2, '>', yellow_attr);
        }

        os_put_str_clipped(right_x + 31, 2, VGADriver::WIDTH - 1, g_last_cmd_label, yellow_attr);

        for (int r = 0; r < OUTPUT_PANEL_ROWS && (snap_start_row + r) < (int)VGADriver::HEIGHT - 1; r++) {
            int sy = snap_start_row + r;
            size_t dy = 4 + (size_t)r;
            os_fill_rect(right_x, dy, right_w, 1, ' ', panel_bg);
            for (size_t c = 0; c < right_w; c++) {
                size_t sx = (size_t)g_output_hscroll + c;
                uint16_t entry = (sx < VGADriver::WIDTH) ? g_output_snapshot[sy][sx] : 0;
                char ch = (char)(entry & 0xFF);
                uint8_t attr = (uint8_t)((entry >> 8) & 0xFF);
                if (ch == '\0' || attr == 0) {
                    ch = ' ';
                    attr = panel_bg;
                }
                VGADriver::put_at(right_x + c, dy, ch, attr);
            }
        }
    } else {
        os_put_str_clipped(right_x, 5, VGADriver::WIDTH - 1, "Gunakan Panah Atas/Bawah untuk memilih perintah", yellow_attr);
        os_put_str_clipped(right_x, 6, VGADriver::WIDTH - 1, "lalu tekan Z atau ENTER untuk menjalankan.", brown_attr);
    }

    // Baris 24 khusus status/keybind; dicetak paling akhir agar selalu berada di lapisan teratas
    os_fill_rect(0, VGADriver::HEIGHT - 1, VGADriver::WIDTH, 1, ' ', border_attr);
    os_put_str_clipped(1, VGADriver::HEIGHT - 1, VGADriver::WIDTH - 1, "[Atas/Bawah] Menu  [WASD] Geser Output  [Z/ENTER] Jalankan  [X/ESC] Back", title_attr);
}

static bool run_command_in_dashboard(const char* cat_title, const MenuEntry* entries, int count, int selected, int scroll_top) {
    const MenuEntry& entry = entries[selected];
    char full_cmd[128];

    if (entry.needs_input) {
        draw_dashboard_view(cat_title, entries, count, selected, scroll_top);
        char arg_buf[96];
        if (!popup_bottom_input(entry.label, entry.input_prompt, arg_buf, sizeof(arg_buf))) {
            return true;
        }
        char* trimmed_arg = k_trim(arg_buf);
        if (k_strlen(trimmed_arg) > 0) {
            k_strcpy(full_cmd, entry.cmd_name, sizeof(full_cmd));
            size_t cur = k_strlen(full_cmd);
            if (cur + 1 < sizeof(full_cmd)) {
                full_cmd[cur++] = ' ';
                full_cmd[cur] = '\0';
            }
            k_strcpy(full_cmd + cur, trimmed_arg, sizeof(full_cmd) - cur);
        } else {
            k_strcpy(full_cmd, entry.cmd_name, sizeof(full_cmd));
        }
    } else {
        k_strcpy(full_cmd, entry.cmd_name, sizeof(full_cmd));
    }

    // Tampilkan indikator loading di lapisan GUI sebelum mengeksekusi di lapisan bawah
    static const char spin_chars[4] = { '|', '/', '-', '\\' };
    for (int s = 0; s < 4; s++) {
        draw_dashboard_view(cat_title, entries, count, selected, scroll_top, true, spin_chars[s]);
        for (volatile uint32_t w = 0; w < 400000; w++) {}
    }

    // Reset VGADriver agar riwayat lama dari dashboard tidak ikut ter-render oleh perintah
    VGADriver::clear();

    execute_command(full_cmd);

    if (g_force_cli_mode) {
        VGADriver::clear();
        return false;
    }

    if (k_strcmp(entry.cmd_name, "sawitgame") == 0) {
        VGADriver::clear();
        g_has_output_snapshot = false;
        g_output_hscroll = 0;
        g_output_vscroll = 0;
        return true;
    }

    capture_vga_snapshot(full_cmd);
    draw_dashboard_view(cat_title, entries, count, selected, scroll_top, false, '-');
    return true;
}

static bool run_category_dashboard(const char* cat_title, const MenuEntry* entries, int count) {
    int selected = 0;
    int scroll_top = 0;
    const int visible_rows = 11;
    g_has_output_snapshot = false;
    g_last_cmd_label[0] = '\0';
    g_output_hscroll = 0;
    g_output_vscroll = 0;

    while (!g_force_cli_mode) {
        if (selected < scroll_top) {
            scroll_top = selected;
        } else if (selected >= scroll_top + visible_rows) {
            scroll_top = selected - visible_rows + 1;
        }

        draw_dashboard_view(cat_title, entries, count, selected, scroll_top);

        while (true) {
            if (inb(0x64) & 0x01) {
                uint8_t sc = inb(0x60);
                if (!(sc & 0x80)) {
                    if (sc == 0x48) { // Up arrow -> select previous command
                        selected = (selected - 1 + count) % count;
                        break;
                    } else if (sc == 0x50) { // Down arrow -> select next command
                        selected = (selected + 1) % count;
                        break;
                    } else if (sc == 0x11) { // W -> scroll output up (older lines)
                        if (g_has_output_snapshot) {
                            int max_vs = compute_max_vscroll();
                            g_output_vscroll += 2;
                            if (g_output_vscroll > max_vs) g_output_vscroll = max_vs;
                        }
                        break;
                    } else if (sc == 0x1F) { // S -> scroll output down (newer lines)
                        if (g_has_output_snapshot && g_output_vscroll > 0) {
                            g_output_vscroll -= 2;
                            if (g_output_vscroll < 0) g_output_vscroll = 0;
                        }
                        break;
                    } else if (sc == 0x1E) { // A -> scroll output left
                        if (g_has_output_snapshot && g_output_hscroll > 0) {
                            g_output_hscroll -= 4;
                            if (g_output_hscroll < 0) g_output_hscroll = 0;
                        }
                        break;
                    } else if (sc == 0x20) { // D -> scroll output right
                        if (g_has_output_snapshot) {
                            g_output_hscroll += 4;
                        }
                        break;
                    } else if (sc == 0x1C || sc == 0x2C) { // Enter or Z -> run command
                        if (!run_command_in_dashboard(cat_title, entries, count, selected, scroll_top)) {
                            return false;
                        }
                        break;
                    } else if (sc == 0x2D || sc == 0x01) { // X or ESC -> Back
                        return false;
                    } else if (sc == 0x32) { // M -> Main Menu
                        return true;
                    } else if (sc == 0x2E) { // C -> CLI
                        g_force_cli_mode = true;
                        return false;
                    }
                }
            }
        }
    }

    return false;
}

static void run_os_menu_system() {
    static const MenuEntry cat_system[] = {
        { "HELP (Daftar Perintah)", "help", "Tampilkan seluruh perintah NYAWIT OS", false, "" },
        { "ABOUT (Arsitektur OS)", "about", "Deskripsi sistem operasi bare-metal NYAWIT OS", false, "" },
        { "TEAM (Anggota Tim)", "team", "Daftar identitas pengembang NYAWIT OS", false, "" },
        { "CREDITS (Jobdesk Tim)", "credits", "Pembagian jobdesk anggota tim NYAWIT OS", false, "" },
        { "CLEAR (Bersihkan Layar)", "clear", "Bersihkan buffer layar VGA", false, "" },
        { "CLI SHELL (Mode Teks)", "cli", "Masuk ke prompt perintah CLI klasik", false, "" }
    };

    static const MenuEntry cat_sawit[] = {
        { "SAWITGAME (Minigame CPO)", "sawitgame", "Tangkap sawit, maks 3 miss, grafik CPO Rp 2800", false, "" },
        { "TIMBANG <KG> <RP>", "timbang", "Hitung total kotor, sortasi 3%, & bersih TBS", true, "Masukkan: <berat_kg> <harga_per_kg> (contoh: 1500 2800)" }
    };

    static const MenuEntry cat_mem_thread[] = {
        { "MEMINFO (Info Memori)", "meminfo", "Kapasitas memori kernel terpakai & tersedia", false, "" },
        { "TESTMEM (Uji Alokasi)", "testmem", "Uji alokasi, free, dan kondisi Out of Memory", false, "" },
        { "PS (Tabel Thread TCB)", "ps", "Tampilkan tabel Thread Control Block", false, "" },
        { "TESTTHREAD (5-State)", "testthread", "Uji 2 kernel thread kooperatif", false, "" },
        { "PREEMPT (Round-Robin)", "preempt", "Uji preemptive scheduler via PIT IRQ0", false, "" }
    };

    static const MenuEntry cat_sync[] = {
        { "TESTSYNC (Mutex vs Race)", "testsync", "Bandingkan race condition dan sinkronisasi Mutex", false, "" },
        { "DEADLOCK (Demo Wait)", "deadlock", "Simulasi circular wait deadlock", false, "" },
        { "DEADLOCKFIX (Lock Order)", "deadlockfix", "Penyelesaian deadlock dengan urutan lock", false, "" }
    };

    static const MenuEntry cat_vfs[] = {
        { "LS (Daftar File/Folder)", "ls", "Tampilkan isi direktori aktif pada VFS", false, "" },
        { "TOUCH <FILE>", "touch", "Buat file kosong baru di VFS", true, "Masukkan nama file baru (contoh: catatan.txt)" },
        { "WRITE <FILE> <TEKS>", "write", "Timpa isi file dengan teks baru", true, "Masukkan: <nama_file> <isi_teks>" },
        { "APPEND <FILE> <TEKS>", "append", "Tambahkan teks ke akhir isi file", true, "Masukkan: <nama_file> <teks_tambahan>" },
        { "CAT <FILE>", "cat", "Baca isi file pada VFS", true, "Masukkan nama file yang ingin dibaca" },
        { "RM <TARGET>", "rm", "Hapus file atau folder kosong", true, "Masukkan nama file atau folder yang dihapus" },
        { "SU <USER/ROOT>", "su", "Ganti sesi pengguna (contoh: su root 1234 atau su user)", true, "Masukkan argumen su (contoh: root 1234 atau user)" },
        { "IZINTEST (Tes Izin)", "izintest", "Jalankan pengujian otomatis hak akses pengguna", false, "" }
    };

    struct CategoryDef {
        const char* name;
        const char* summary;
        const MenuEntry* entries;
        int count;
    };

    static const CategoryDef categories[5] = {
        { "SISTEM & INFORMASI", "Help, About, Team, Credits, Clear, CLI", cat_system, 6 },
        { "PERKEBUNAN & CPO", "Sawit Game & Kalkulator Timbang TBS", cat_sawit, 2 },
        { "MEMORI & THREAD", "Meminfo, Testmem, PS, Testthread, Preempt", cat_mem_thread, 5 },
        { "SINKRONISASI & DEADLOCK", "Testsync, Deadlock, Deadlockfix", cat_sync, 3 },
        { "FILE SYSTEM & AKSES", "Ls, Touch, Write, Append, Cat, Rm, Su, Izintest", cat_vfs, 8 }
    };

    uint8_t title_attr = VGADriver::make_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
    uint8_t line_attr  = VGADriver::make_color(VGA_COLOR_BROWN, VGA_COLOR_BLACK);
    uint8_t sel_attr   = VGADriver::make_color(VGA_COLOR_BLACK, VGA_COLOR_LIGHT_GREEN);
    uint8_t norm_attr  = VGADriver::make_color(VGA_COLOR_LIGHT_BROWN, VGA_COLOR_BLACK);
    uint8_t green_attr = VGADriver::make_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);

    int cat_sel = 0;
    g_force_cli_mode = false;

    while (!g_force_cli_mode) {
        VGADriver::print_animated_banner();

        os_put_str(24, 12, "--------- ", line_attr);
        os_put_str(34, 12, "MENU UTAMA", title_attr);
        os_put_str(44, 12, " ---------", line_attr);

        for (int i = 0; i < 5; i++) {
            size_t ry = 14 + (size_t)i;
            uint8_t attr = (i == cat_sel) ? sel_attr : norm_attr;
            os_fill_rect(22, ry, 36, 1, ' ', attr);
            os_put_str(23, ry, (i == cat_sel) ? "> " : "  ", attr);
            os_put_str(25, ry, categories[i].name, attr);
        }

        os_put_str(2, 20, "ISI KATEGORI : ", line_attr);
        os_put_str(17, 20, categories[cat_sel].summary, green_attr);
        os_put_str(2, 22, "SELECT : Panah Atas/Bawah   OPEN : Z / ENTER   SHORTCUT : [M] Menu  [C] CLI", line_attr);

        while (true) {
            if (inb(0x64) & 0x01) {
                uint8_t sc = inb(0x60);
                if (!(sc & 0x80)) {
                    if (sc == 0x48) { // Up arrow
                        cat_sel = (cat_sel - 1 + 5) % 5;
                        break;
                    } else if (sc == 0x50) { // Down arrow
                        cat_sel = (cat_sel + 1) % 5;
                        break;
                    } else if (sc == 0x1C || sc == 0x2C) { // Enter or Z
                        run_category_dashboard(categories[cat_sel].name, categories[cat_sel].entries, categories[cat_sel].count);
                        break;
                    } else if (sc == 0x32) { // M -> main menu
                        cat_sel = 0;
                        break;
                    } else if (sc == 0x2E) { // C -> CLI
                        g_force_cli_mode = true;
                        break;
                    }
                }
            }
        }
    }

    VGADriver::clear();
}

extern "C" void kmain() {
    VGADriver::init();
    GDT::init();
    IDT::init();
    init_memory_manager();
    init_thread_manager();
    init_vfs();

    // Aktifkan interupsi perangkat keras (PIT Timer IRQ0)
    asm volatile("sti");

    run_os_menu_system();

    char input_buffer[128];

    while (true) {
        vfs_print_prompt();

        KeyboardDriver::readline(input_buffer, sizeof(input_buffer));
        execute_command(input_buffer);

        if (!g_force_cli_mode) {
            run_os_menu_system();
        }
    }
}