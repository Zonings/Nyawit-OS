#include "vga.hpp"
#include "keyboard.hpp"
#include "kernel.hpp"

// Utilitas String Freestanding
int k_strcmp(const char* s1, const char* s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(const unsigned char*)s1 - *(const unsigned char*)s2;
}

size_t k_strlen(const char* str) {
    size_t len = 0;
    while (str[len] != '\0') len++;
    return len;
}

// Menghapus spasi berlebih di awal dan akhir input
char* k_trim(char* str) {
    while (*str == ' ') str++;
    if (*str == 0) return str;
    char* end = str + k_strlen(str) - 1;
    while (end > str && *end == ' ') end--;
    end[1] = '\0';
    return str;
}

// Implementasi Perintah CLI Modul 1
void cmd_help() {
    VGADriver::print_colored("\nDaftar Perintah NYAWIT OS :\n", VGA_COLOR_LIGHT_CYAN);
    VGADriver::println("  help             - Menampilkan daftar perintah yang tersedia");
    VGADriver::println("  clear            - Membersihkan layar terminal VGA");
    VGADriver::println("  team / credits   - Menampilkan identitas anggota kelompok");
    VGADriver::println("  about            - Menampilkan deskripsi arsitektur NYAWIT OS");
    VGADriver::println("  meminfo          - Menampilkan status alokasi memori heap");
    VGADriver::println("  ps               - Menampilkan daftar proses aktif/PCB");
    VGADriver::println("  spawn <nama>     - Membuat proses baru secara dinamis\n");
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
    } else if (k_strcmp(cmd, "meminfo") == 0) {
        cmd_meminfo();
    } else if (k_strcmp(cmd, "ps") == 0) {
        cmd_ps();
    } else if (cmd[0] == 's' && cmd[1] == 'p' && cmd[2] == 'a' && cmd[3] == 'w' && cmd[4] == 'n' && cmd[5] == ' ') {
        int pid = k_create_process(cmd + 6);
        if (pid > 0) {
            VGADriver::print_colored("[OK] Proses baru berhasil dibuat dengan PID: ", VGA_COLOR_LIGHT_GREEN);
            char pid_c = '0' + (pid % 10);
            VGADriver::putchar(pid_c);
            VGADriver::println("");
        }
    } else {
        VGADriver::print_colored("[ERROR] Perintah tidak dikenali: '", VGA_COLOR_LIGHT_RED);
        VGADriver::print_colored(cmd, VGA_COLOR_LIGHT_RED);
        VGADriver::print_colored("'. Ketik 'help' untuk bantuan.\n", VGA_COLOR_LIGHT_RED);
    }
}

// Entry Point utama C++ yang dipanggil dari boot.asm
extern "C" void kmain() {
    VGADriver::init();
    
    // Inisialisasi Modul Fase 2
    init_memory_manager();
    init_process_manager();

    VGADriver::print_banner();

    char input_buffer[128];

    while (true) {
        VGADriver::print_colored("nyawit@kernel", VGA_COLOR_LIGHT_GREEN);
        VGADriver::print(":");
        VGADriver::print_colored("~", VGA_COLOR_LIGHT_BLUE);
        VGADriver::print("$ ");

        KeyboardDriver::readline(input_buffer, sizeof(input_buffer));
        execute_command(input_buffer);
    }
}