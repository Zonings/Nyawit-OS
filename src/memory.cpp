#include "kernel.hpp"

// Alamat dasar Heap (2 MB) dan ukuran total (1 MB)
#define HEAP_START 0x00200000
#define HEAP_SIZE  0x00100000

static MemBlock* heap_head = nullptr;

void init_memory_manager() {
    heap_head = (MemBlock*)HEAP_START;
    heap_head->size = HEAP_SIZE - sizeof(MemBlock);
    heap_head->is_free = true;
    heap_head->next = nullptr;
}

void* k_malloc(size_t size) {
    if (size == 0) return nullptr;

    // Perataan memori (4-byte alignment)
    size = (size + 3) & ~3;

    MemBlock* curr = heap_head;
    while (curr != nullptr) {
        if (curr->is_free && curr->size >= size) {
            // Jika sisa blok cukup besar, pecah menjadi dua blok (Splitting)
            if (curr->size >= size + sizeof(MemBlock) + 16) {
                MemBlock* next_block = (MemBlock*)((uint32_t)curr + sizeof(MemBlock) + size);
                next_block->size = curr->size - size - sizeof(MemBlock);
                next_block->is_free = true;
                next_block->next = curr->next;

                curr->size = size;
                curr->next = next_block;
            }
            curr->is_free = false;
            // Kembalikan alamat memori tepat setelah header MemBlock
            return (void*)((uint32_t)curr + sizeof(MemBlock));
        }
        curr = curr->next;
    }

    return nullptr; // Memori penuh (Out of memory)
}

void k_free(void* ptr) {
    if (!ptr) return;

    // Ambil header MemBlock di depan pointer
    MemBlock* block = (MemBlock*)((uint32_t)ptr - sizeof(MemBlock));
    block->is_free = true;

    // Gabungkan blok-blok kosong yang berdekatan (Coalescing)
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

    MemBlock* curr = heap_head;
    while (curr != nullptr) {
        if (curr->is_free) {
            total_free += curr->size;
        } else {
            total_used += curr->size;
        }
        curr = curr->next;
    }

    VGADriver::print_colored("\n=== STATUS MEMORI HEAP ===\n", VGA_COLOR_LIGHT_CYAN);
    VGADriver::print("Alamat Heap Start : 0x200000\n");
    VGADriver::print("Memori Terpakai   : ");
    VGADriver::print_colored(" Byte\n", VGA_COLOR_LIGHT_RED);
    VGADriver::print("Memori Bebas      : ");
    VGADriver::print_colored(" Byte\n\n", VGA_COLOR_LIGHT_GREEN);
}