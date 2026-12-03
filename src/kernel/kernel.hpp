#ifndef KERNEL_HPP
#define KERNEL_HPP

#include "../drivers/vga.hpp"

// Utilitas cetak angka desimal (freestanding tanpa stdlib)
void k_print_uint(uint32_t num);

// ==========================================
// 1. ALOKATOR MEMORI DINAMIS (FASE 2 - POIN 6)
// ==========================================
struct MemBlock {
    size_t size;          // Ukuran payload memori (byte)
    bool is_free;         // true = tersedia, false = terpakai
    MemBlock* next;       // Pointer ke blok memori berikutnya
};

void init_memory_manager();
void* k_malloc(size_t size);
void k_free(void* ptr);
void cmd_meminfo();
void cmd_test_mem();

// ==========================================
// 2. PENGELOLAAN PROSES & THREAD (FASE 2 - POIN 2)
// ==========================================
enum ThreadState {
    THREAD_NEW,
    THREAD_READY,
    THREAD_RUNNING,
    THREAD_WAITING,
    THREAD_TERMINATED
};

struct TCB;
typedef void (*ThreadEntry)(TCB* self);

struct TCB {
    uint32_t esp;                      // Stack pointer tersimpan untuk context switch
    uint32_t tid;                      // Thread ID unik
    char name[32];                     // Nama thread
    volatile ThreadState state;        // Status: NEW, READY, RUNNING, WAITING, TERMINATED
    ThreadEntry entry;                 // Fungsi tugas yang dijalankan thread
    uint8_t* stack_base;               // Alamat stack dinamis (dialokasikan via k_malloc)
    size_t stack_size;                 // Ukuran stack (byte)
    uint32_t step;                     // Tahap eksekusi kooperatif
    uint32_t result;                   // Hasil komputasi tugas thread
    bool is_preemptive;                // true = dijadwalkan oleh PIT IRQ0, false = kooperatif
    TCB* next;                         // Pointer ke TCB berikutnya
};

void init_thread_manager();
TCB* k_create_thread(const char* name, ThreadEntry entry);
TCB* k_create_preemptive_thread(const char* name, ThreadEntry entry);
void k_set_thread_state(TCB* thread, ThreadState new_state);
void k_run_scheduler();
void cmd_ps();
void cmd_test_threads();
void cmd_test_preemptive();

#endif