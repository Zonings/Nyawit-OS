#ifndef SYNC_HPP
#define SYNC_HPP

#include <stdint.h>
#include <stddef.h>
#include "kernel.hpp"

// Catatan integrasi (tanpa mengubah berkas yang ada):
//  - Tambahkan sync.o dan deadlock.o ke OBJS pada Makefile.
//  - Panggil test_synchronization(), test_deadlock_demo(), test_deadlock_fix()
//    dari perintah CLI sesuai kebutuhan.
//  - preemptive_active & current_running_thread di process.cpp bersifat static,
//    sehingga scheduler milik process.cpp tidak dapat diaktifkan dari luar.
//    Modul ini memasang handler IRQ0 sementara (vektor 32) selama pengujian
//    berlangsung, lalu mengembalikan irq0_stub asli setelah selesai.

#define MUTEX_MAX_WAITERS   8
#define SYNC_MAX_THREADS    8

static inline uint32_t sync_irq_save() {
    uint32_t flags;
    asm volatile("pushf; pop %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void sync_irq_restore(uint32_t flags) {
    if (flags & 0x200) asm volatile("sti" : : : "memory");
}

struct Mutex {
    volatile uint32_t locked;                  // 0 = bebas, 1 = terkunci
    TCB*              owner;                   // thread pemegang kunci
    const char*       name;                    // nama mutex (untuk log)
    TCB*              wait_queue[MUTEX_MAX_WAITERS];
    uint32_t          wq_head;
    uint32_t          wq_count;

    void init(const char* mutex_name = "mutex");
    void lock(TCB* self);
    void unlock(TCB* self);

    bool        is_locked() const    { return locked != 0; }
    TCB*        get_owner() const    { return owner; }
    const char* get_name() const     { return name; }
    uint32_t    waiter_count() const { return wq_count; }
    bool        is_waiting(const TCB* t) const;

private:
    bool wq_push(TCB* t);
    TCB* wq_pop();
};

// ---- Scheduler preemptive ringan untuk pengujian sinkronisasi ----
void     sync_sched_start(TCB** threads, uint32_t count);
void     sync_sched_stop();
void     sync_yield(TCB* self);
void     sync_main_idle();
uint32_t sync_ticks();
bool     sync_all_terminated(TCB** threads, uint32_t count);
void     sync_cleanup_threads(TCB** threads, uint32_t count);
void     sync_thread_finish(TCB* self) __attribute__((noreturn));

// ---- Pengujian ----
void test_synchronization();

#endif