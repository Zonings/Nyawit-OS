#include "kernel.hpp"

// Area Heap mulai di 2 MB (aman di atas kernel yang dimuat di 1 MB) dengan kapasitas 1 MB
#define HEAP_START 0x00200000
#define HEAP_SIZE  0x00100000

static MemBlock* heap_head = nullptr;

void k_print_uint(uint32_t num) {
    if (num == 0) {
        VGADriver::putchar('0');
        return;
    }
    char buf[16];
    int i = 0;
    while (num > 0) {
        buf[i++] = '0' + (num % 10);
        num /= 10;
    }
    while (i > 0) {
        VGADriver::putchar(buf[--i]);
    }
}

void init_memory_manager() {
    heap_head = (MemBlock*)HEAP_START;
    heap_head->size = HEAP_SIZE - sizeof(MemBlock);
    heap_head->is_free = true;
    heap_head->next = nullptr;
}

void* k_malloc(size_t size) {
    if (size == 0) return nullptr;

    // 4-byte alignment
    size = (size + 3) & ~3;

    MemBlock* curr = heap_head;
    while (curr != nullptr) {
        if (curr->is_free && curr->size >= size) {
            // Pecah blok (Splitting) jika sisa ruang cukup untuk header baru + minimal 16 byte
            if (curr->size >= size + sizeof(MemBlock) + 16) {
                MemBlock* next_block = (MemBlock*)((uint8_t*)curr + sizeof(MemBlock) + size);
                next_block->size = curr->size - size - sizeof(MemBlock);
                next_block->is_free = true;
                next_block->next = curr->next;

                curr->size = size;
                curr->next = next_block;
            }
            curr->is_free = false;
            return (void*)((uint8_t*)curr + sizeof(MemBlock));
        }
        curr = curr->next;
    }

    // Out of Memory: kembalikan nullptr secara aman tanpa kernel crash
    return nullptr;
}

void k_free(void* ptr) {
    if (ptr == nullptr) return;

    uint8_t* raw_ptr = (uint8_t*)ptr;
    // Validasi batas alamat heap agar tidak crash jika pointer tidak valid
    if (raw_ptr < (uint8_t*)HEAP_START + sizeof(MemBlock) ||
        raw_ptr >= (uint8_t*)HEAP_START + HEAP_SIZE) {
        return;
    }

    MemBlock* block = (MemBlock*)(raw_ptr - sizeof(MemBlock));
    block->is_free = true;

    // Gabungkan blok-blok kosong yang bersebelahan (Coalescing)
    MemBlock* curr = heap_head;
    while (curr != nullptr && curr->next != nullptr) {
        if (curr->is_free && curr->next->is_free) {
            curr->size += sizeof(MemBlock) + curr->next->size;
            curr->next = curr->next->next;
        } else {
            curr = curr->next;
        }
    }
}

void cmd_meminfo() {
    size_t total_free = 0;
    size_t total_used = 0;
    uint32_t block_count = 0;

    MemBlock* curr = heap_head;
    while (curr != nullptr) {
        block_count++;
        if (curr->is_free) {
            total_free += curr->size;
        } else {
            total_used += curr->size;
        }
        curr = curr->next;
    }

    VGADriver::print_colored("\n=== INFORMASI ALOKATOR MEMORI HEAP ===\n", VGA_COLOR_LIGHT_CYAN);
    VGADriver::print("  Kapasitas Total Heap : ");
    k_print_uint(HEAP_SIZE);
    VGADriver::println(" Byte (1 MB)");

    VGADriver::print("  Memori Terpakai      : ");
    VGADriver::set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
    k_print_uint(total_used);
    VGADriver::println(" Byte");

    VGADriver::set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    VGADriver::print("  Memori Tersedia      : ");
    VGADriver::set_color(VGA_COLOR_LIGHT_GREEN, VGA_COLOR_BLACK);
    k_print_uint(total_free);
    VGADriver::println(" Byte");

    VGADriver::set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    VGADriver::print("  Jumlah Segmen Blok   : ");
    k_print_uint(block_count);
    VGADriver::println("\n");
}

void cmd_test_mem() {
    VGADriver::print_colored("\n[TEST MEMORI 1] Kondisi Awal Sebelum Alokasi:", VGA_COLOR_LIGHT_BROWN);
    cmd_meminfo();

    VGADriver::print_colored("[TEST MEMORI 2] Mengalokasikan Blok A (256 KB) & Blok B (512 KB)...\n", VGA_COLOR_LIGHT_CYAN);
    uint8_t* block_a = (uint8_t*)k_malloc(256 * 1024);
    uint8_t* block_b = (uint8_t*)k_malloc(512 * 1024);
    if (block_a && block_b) {
        block_a[0] = 0xAA; // Uji tulis memori
        block_b[0] = 0xBB;
        VGADriver::print_colored("  -> Berhasil dialokasikan dan ditulis!\n", VGA_COLOR_LIGHT_GREEN);
    }
    cmd_meminfo();

    VGADriver::print_colored("[TEST MEMORI 3] Melepaskan Blok A (k_free 256 KB)...\n", VGA_COLOR_LIGHT_CYAN);
    k_free(block_a);
    cmd_meminfo();

    VGADriver::print_colored("[TEST MEMORI 4] Simulasi Out of Memory (Request 2 MB > 1 MB Heap)...\n", VGA_COLOR_LIGHT_CYAN);
    void* oom_block = k_malloc(2 * 1024 * 1024);
    if (oom_block == nullptr) {
        VGADriver::print_colored("  -> [AMAN] k_malloc mengembalikan nullptr (OOM tertangani tanpa kernel crash)!\n\n", VGA_COLOR_LIGHT_GREEN);
    }

    VGADriver::print_colored("[TEST MEMORI 5] Membersihkan sisa Blok B (k_free 512 KB)...\n", VGA_COLOR_LIGHT_CYAN);
    k_free(block_b);
    cmd_meminfo();
}