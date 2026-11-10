#ifndef KERNEL_HPP
#define KERNEL_HPP

#include "vga.hpp"

// ==========================================
// 1. STRUKTUR DATA ALOKATOR MEMORI
// ==========================================
struct MemBlock {
    size_t size;          // Ukuran area memori (dalam byte)
    bool is_free;         // Status: true jika kosong, false jika dipakai
    MemBlock* next;       // Pointer ke blok memori berikutnya
};

// Fungsi Manajemen Memori Dinamis
void init_memory_manager();
void* k_malloc(size_t size);
void k_free(void* ptr);
void cmd_meminfo();

// ==========================================
// 2. STRUKTUR DATA PROCESS CONTROL BLOCK (PCB)
// ==========================================
enum ProcessState {
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_WAITING,
    PROCESS_TERMINATED
};

struct PCB {
    int pid;                  // Process ID unik
    char name[32];            // Nama proses
    ProcessState state;       // Status eksekusi proses
    uint32_t esp;             // Stack pointer untuk simpan context
    PCB* next;                // Pointer ke PCB berikutnya (Linked List)
};

// Fungsi Manajemen Proses
void init_process_manager();
int k_create_process(const char* name);
bool k_terminate_process(int pid);
void cmd_ps();

#endif