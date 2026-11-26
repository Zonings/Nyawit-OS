#include "vga.hpp"
#include "keyboard.hpp"
#include "gdt.hpp"
#include "idt.hpp"
#include "sync.hpp"
#include "deadlock.hpp"
#include "kernel.hpp"
#include "vfs.hpp"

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

char* k_trim(char* str) {
    while (*str == ' ') str++;
    if (*str == 0) return str;
    char* end = str + k_strlen(str) - 1;
    while (end > str && *end == ' ') end--;
    end[1] = '\0';
    return str;
}

void cmd_help() {
    VGADriver::print_colored("\nDaftar Perintah NYAWIT OS :\n", VGA_COLOR_LIGHT_CYAN);
    VGADriver::println("  help             - Menampilkan daftar perintah yang tersedia");
    VGADriver::println("  clear            - Membersihkan layar terminal VGA");
    VGADriver::println("  team / credits   - Menampilkan identitas anggota kelompok");
    VGADriver::println("  about            - Menampilkan deskripsi arsitektur NYAWIT OS");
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