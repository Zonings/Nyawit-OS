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

char* k_trim(char* str) {
    while (*str == ' ') str++;
    if (*str == 0) return str;
    char* end = str + k_strlen(str) - 1;
    while (end > str && *end == ' ') end--;
    end[1] = '\0';
    return str;
}

// Konversi string angka (ASCII) ke integer 64-bit secara mandiri tanpa stdlib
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

    // Jika langsung diikuti karakter non-spasi / non-null (misal "1500abc"), anggap tidak valid
    if (*str != '\0' && *str != ' ') {
        return false;
    }

    *out_val = val;
    if (next_pos != nullptr) {
        *next_pos = str;
    }
    return true;
}

// Cetak angka 64-bit ke layar VGA (mendukung nilai besar seperti total Rp)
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

    // Pastikan tidak ada argumen berlebih yang tidak valid
    while (*after_harga == ' ') after_harga++;
    if (*after_harga != '\0') {
        VGADriver::print_colored("\n[ERROR] Terlalu banyak argumen. Format: timbang <berat_kg> <harga_per_kg>\n\n", VGA_COLOR_LIGHT_RED);
        return;
    }

    if (berat_kg == 0 || harga_per_kg == 0) {
        VGADriver::print_colored("\n[ERROR] Berat dan harga harus lebih dari 0.\n\n", VGA_COLOR_LIGHT_RED);
        return;
    }

    // Perhitungan TBS: total kotor, potongan sortasi wajib 3%, dan pendapatan bersih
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
    VGADriver::println("  clear            - Membersihkan layar terminal VGA");
    VGADriver::println("  team / credits   - Menampilkan identitas anggota kelompok");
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
    VGADriver::println("  izintest         - Tes otomatis hak akses");
    VGADriver::println("  vfstest          - Tes otomatis file system\n");
}

void cmd_team() {
    VGADriver::print_colored("\n=== TIM PENGEMBANG NYAWIT OS ===\n", VGA_COLOR_LIGHT_BROWN);
    VGADriver::println("  1. M. Arya Satya          - 11251026");
    VGADriver::println("  2. Hanif Rizqy Fadhilah   - 11251054");
    VGADriver::println("  3. Kenzo Faeyza Xavier    - 11251058");
    VGADriver::println("  4. Ajeng Sukalis          - 11251080\n");
}

void cmd_about() {
    VGADriver::print_colored("\n=== TENTANG NYAWIT OS ===\n", VGA_COLOR_LIGHT_GREEN);
    VGADriver::println("NYAWIT OS adalah sistem operasi monolitik miniatur berbasis bare-metal");
    VGADriver::println("pada arsitektur x86 32-bit (i386). Dirancang menggunakan C++ Freestanding");
    VGADriver::println("dan NASM Assembly sesuai spesifikasi Multiboot v1.\n");
}

void execute_command(char* raw_input) {
    char* cmd = k_trim(raw_input);

    if (k_strlen(cmd) == 0) {
        return;
    } else if (k_strcmp(cmd, "help") == 0) {
        cmd_help();
    } else if (k_strcmp(cmd, "clear") == 0) {
        VGADriver::clear();
    } else if (k_strcmp(cmd, "team") == 0 || k_strcmp(cmd, "credits") == 0) {
        cmd_team();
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

extern "C" void kmain() {
    VGADriver::init();
    GDT::init();
    IDT::init();
    init_memory_manager();
    init_thread_manager();
    init_vfs();

    // Aktifkan interupsi perangkat keras (PIT Timer IRQ0)
    asm volatile("sti");

    VGADriver::print_banner();

    char input_buffer[128];

    while (true) {
        vfs_print_prompt();

        KeyboardDriver::readline(input_buffer, sizeof(input_buffer));
        execute_command(input_buffer);
    }
}