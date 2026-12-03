#include "sync.hpp"
#include "../cpu/idt.hpp"

#define SYNC_SLICE_TICKS        3        // 3 tick x 10 ms = 30 ms per time slice
#define SYNC_TEST_ITERATIONS    500000u  // iterasi per thread
#define SYNC_CS_DELAY           8u       // memperlebar jendela read-modify-write
#define SYNC_TEST_TIMEOUT_TICKS 6000u    // 60 detik

extern "C" void irq0_stub();             // handler asli (context_switch.asm)
extern "C" void sync_irq0_stub();        // handler sementara (didefinisikan di bawah)

// ==========================================================
// Stub IRQ0 sementara: pushad -> sync_schedule_tick -> popad -> iret
// (layout frame identik dengan irq0_stub dan k_create_thread)
// ==========================================================
asm(
    ".text\n"
    ".globl sync_irq0_stub\n"
    "sync_irq0_stub:\n"
    "    cli\n"
    "    pushal\n"
    "    pushl %esp\n"
    "    call sync_schedule_tick\n"
    "    movl %eax, %esp\n"
    "    movb $0x20, %al\n"
    "    outb %al, $0x20\n"
    "    popal\n"
    "    iret\n"
);

// ==========================================================
// State scheduler sementara
// ==========================================================
static TCB*              s_threads[SYNC_MAX_THREADS];
static uint32_t          s_count      = 0;
static uint32_t          s_cur        = 0;       // s_count = slot kernel_main
static uint32_t          s_main_esp   = 0;
static uint32_t          s_slice      = 0;
static volatile uint32_t s_real_ticks = 0;
static volatile bool     s_active     = false;
static volatile bool     s_soft       = false;   // masuk via "int" software (bukan tick PIT)
static volatile bool     s_force      = false;   // paksa perpindahan konteks

static inline uint32_t atomic_xchg(volatile uint32_t* p, uint32_t v) {
    asm volatile("xchgl %0, %1" : "+r"(v), "+m"(*p) : : "memory");
    return v;
}

static inline bool slot_runnable(uint32_t idx) {
    if (idx == s_count) return true;         // kernel_main selalu bisa dijalankan
    ThreadState st = s_threads[idx]->state;
    return st == THREAD_READY || st == THREAD_RUNNING;
}

extern "C" uint32_t sync_schedule_tick(uint32_t esp) {
    if (!s_active) return esp;

    bool soft  = s_soft;
    bool force = s_force;
    s_soft  = false;
    s_force = false;

    // Simpan ESP konteks yang sedang berjalan
    if (s_cur == s_count) s_main_esp = esp;
    else                  s_threads[s_cur]->esp = esp;

    if (!soft) {
        s_real_ticks++;
        s_slice++;
    }

    bool cur_ok = (s_cur == s_count) || (s_threads[s_cur]->state == THREAD_RUNNING);
    if (!force && cur_ok && s_slice < SYNC_SLICE_TICKS) return esp;
    s_slice = 0;

    // Round-robin: cari slot berikutnya yang runnable (termasuk slot saat ini sebagai pilihan terakhir)
    uint32_t total = s_count + 1;
    for (uint32_t k = 1; k <= total; k++) {
        uint32_t idx = (s_cur + k) % total;
        if (!slot_runnable(idx)) continue;

        if (idx != s_cur) {
            if (s_cur != s_count && s_threads[s_cur]->state == THREAD_RUNNING) {
                s_threads[s_cur]->state = THREAD_READY;
            }
            s_cur = idx;
        }
        if (idx == s_count) return s_main_esp;
        s_threads[idx]->state = THREAD_RUNNING;
        return s_threads[idx]->esp;
    }
    return esp;
}

void sync_sched_start(TCB** threads, uint32_t count) {
    uint32_t flags = sync_irq_save();
    if (count > SYNC_MAX_THREADS) count = SYNC_MAX_THREADS;
    for (uint32_t i = 0; i < count; i++) s_threads[i] = threads[i];
    s_count      = count;
    s_cur        = count;                    // konteks awal = kernel_main
    s_slice      = 0;
    s_real_ticks = 0;
    s_soft       = false;
    s_force      = false;
    IDT::set_gate(32, (uint32_t)sync_irq0_stub, 0x08, 0x8E);
    s_active = true;
    sync_irq_restore(flags);
}

void sync_sched_stop() {
    uint32_t flags = sync_irq_save();
    s_active = false;
    IDT::set_gate(32, (uint32_t)irq0_stub, 0x08, 0x8E);
    sync_irq_restore(flags);
}

uint32_t sync_ticks() {
    return s_real_ticks;
}

// Pindah konteks sukarela (dipanggil dengan interupsi nonaktif)
static inline void sync_switch_out(bool force) {
    s_soft  = true;
    s_force = force;
    asm volatile("int $0x20" : : : "memory");
}

void sync_yield(TCB* self) {
    uint32_t flags = sync_irq_save();
    if (s_active) {
        if (self->state == THREAD_RUNNING) self->state = THREAD_READY;
        sync_switch_out(true);
    }
    sync_irq_restore(flags);
}

void sync_main_idle() {
    bool others = false;
    for (uint32_t i = 0; i < s_count; i++) {
        ThreadState st = s_threads[i]->state;
        if (st == THREAD_READY || st == THREAD_RUNNING) { others = true; break; }
    }

    if (s_active && others) {
        uint32_t flags = sync_irq_save();
        sync_switch_out(true);
        sync_irq_restore(flags);
    } else {
        asm volatile("sti; hlt" : : : "memory");
    }
}

bool sync_all_terminated(TCB** threads, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        if (threads[i] == nullptr || threads[i]->state != THREAD_TERMINATED) return false;
    }
    return true;
}

void sync_cleanup_threads(TCB** threads, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        TCB* t = threads[i];
        if (t == nullptr) continue;
        if (t->state != THREAD_TERMINATED) {
            k_set_thread_state(t, THREAD_TERMINATED);
        }
        if (t->stack_base != nullptr) {
            k_free(t->stack_base);
            t->stack_base = nullptr;
        }
    }
}

void sync_thread_finish(TCB* self) {
    k_set_thread_state(self, THREAD_TERMINATED);
    uint32_t flags = sync_irq_save();
    if (s_active) sync_switch_out(true);     // tidak akan pernah dijadwalkan kembali
    sync_irq_restore(flags);
    while (true) {
        asm volatile("hlt");
    }
}

// ==========================================================
// MUTEX
// ==========================================================
void Mutex::init(const char* mutex_name) {
    locked   = 0;
    owner    = nullptr;
    name     = mutex_name;
    wq_head  = 0;
    wq_count = 0;
    for (uint32_t i = 0; i < MUTEX_MAX_WAITERS; i++) wait_queue[i] = nullptr;
}

bool Mutex::wq_push(TCB* t) {
    if (wq_count >= MUTEX_MAX_WAITERS) return false;
    wait_queue[(wq_head + wq_count) % MUTEX_MAX_WAITERS] = t;
    wq_count++;
    return true;
}

TCB* Mutex::wq_pop() {
    if (wq_count == 0) return nullptr;
    TCB* t = wait_queue[wq_head];
    wait_queue[wq_head] = nullptr;
    wq_head = (wq_head + 1) % MUTEX_MAX_WAITERS;
    wq_count--;
    return t;
}

bool Mutex::is_waiting(const TCB* t) const {
    for (uint32_t i = 0; i < wq_count; i++) {
        if (wait_queue[(wq_head + i) % MUTEX_MAX_WAITERS] == t) return true;
    }
    return false;
}

void Mutex::lock(TCB* self) {
    // Tanpa scheduler aktif, thread tidak bisa diblokir: gunakan spin sederhana
    if (!s_active) {
        while (atomic_xchg(&locked, 1) != 0) {
            asm volatile("pause");
        }
        owner = self;
        return;
    }

    for (;;) {
        // Jalur cepat: atomic test-and-set menggunakan xchg
        if (atomic_xchg(&locked, 1) == 0) {
            owner = self;
            return;
        }

        // Jalur lambat: cek ulang & antre secara atomik (interupsi nonaktif)
        uint32_t flags = sync_irq_save();
        if (atomic_xchg(&locked, 1) == 0) {
            owner = self;
            sync_irq_restore(flags);
            return;
        }

        if (!wq_push(self)) {                // antrean penuh: yield lalu coba lagi
            sync_irq_restore(flags);
            sync_yield(self);
            continue;
        }

        k_set_thread_state(self, THREAD_WAITING);   // RUNNING -> WAITING
        sync_switch_out(false);                     // pindah konteks; kembali saat dibangunkan
        sync_irq_restore(flags);
        // Dibangunkan (READY -> RUNNING): ulangi percobaan mengunci
    }
}

void Mutex::unlock(TCB* self) {
    uint32_t flags = sync_irq_save();

    if (locked == 0 || owner != self) {
        VGADriver::print_colored("  [MUTEX ERROR] unlock() oleh thread yang bukan pemilik pada '", VGA_COLOR_LIGHT_RED);
        VGADriver::print_colored(name, VGA_COLOR_LIGHT_RED);
        VGADriver::print_colored("'\n", VGA_COLOR_LIGHT_RED);
        sync_irq_restore(flags);
        return;
    }

    owner = nullptr;
    TCB* waiter = wq_pop();
    atomic_xchg(&locked, 0);

    if (waiter != nullptr && waiter->state == THREAD_WAITING) {
        k_set_thread_state(waiter, THREAD_READY);   // WAITING -> READY
    }

    sync_irq_restore(flags);
}

// ==========================================================
// PENGUJIAN: RACE CONDITION vs MUTEX
// ==========================================================
static volatile uint32_t shared_counter = 0;
static bool              g_use_mutex    = false;
static Mutex             counter_mutex;

static void counter_worker(TCB* self) {
    for (uint32_t i = 0; i < SYNC_TEST_ITERATIONS; i++) {
        if (g_use_mutex) counter_mutex.lock(self);

        // Critical section: read-modify-write non-atomik dengan jendela sengaja diperlebar
        uint32_t tmp = shared_counter;
        for (volatile uint32_t d = 0; d < SYNC_CS_DELAY; d++) {}
        shared_counter = tmp + 1;

        if (g_use_mutex) counter_mutex.unlock(self);
    }
    sync_thread_finish(self);
}

static bool run_counter_phase(bool use_mutex, uint32_t* result) {
    g_use_mutex    = use_mutex;
    shared_counter = 0;
    counter_mutex.init("counter_lock");

    TCB* th[2];
    th[0] = k_create_preemptive_thread("Counter_T1", counter_worker);
    th[1] = k_create_preemptive_thread("Counter_T2", counter_worker);
    if (th[0] == nullptr || th[1] == nullptr) {
        VGADriver::print_colored("[ERROR] Gagal mengalokasikan memori TCB/Stack.\n", VGA_COLOR_LIGHT_RED);
        sync_cleanup_threads(th, 2);
        return false;
    }

    VGADriver::print_colored("  Eksekusi dimulai (preemptive)...\n", VGA_COLOR_LIGHT_BROWN);
    sync_sched_start(th, 2);

    bool timeout = false;
    while (!sync_all_terminated(th, 2)) {
        if (sync_ticks() > SYNC_TEST_TIMEOUT_TICKS) { timeout = true; break; }
        sync_main_idle();
    }
    sync_sched_stop();

    sync_cleanup_threads(th, 2);
    *result = shared_counter;

    if (timeout) {
        VGADriver::print_colored("[ERROR] Timeout menunggu thread selesai.\n", VGA_COLOR_LIGHT_RED);
        return false;
    }
    return true;
}

static void print_line(const char* label, uint32_t value, uint8_t color) {
    VGADriver::print(label);
    VGADriver::set_color(color, VGA_COLOR_BLACK);
    k_print_uint(value);
    VGADriver::set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    VGADriver::println("");
}

void test_synchronization() {
    const uint32_t expected = 2u * SYNC_TEST_ITERATIONS;

    VGADriver::print_colored("\n=== PENGUJIAN SINKRONISASI: RACE CONDITION vs MUTEX ===\n", VGA_COLOR_LIGHT_CYAN);
    print_line("  Iterasi per thread    : ", SYNC_TEST_ITERATIONS, VGA_COLOR_WHITE);
    print_line("  Nilai harapan counter : ", expected, VGA_COLOR_WHITE);

    // ---------- FASE 1: tanpa mutex ----------
    VGADriver::print_colored("\n[FASE 1] TANPA Mutex (shared_counter tidak terlindungi):\n", VGA_COLOR_LIGHT_BROWN);
    uint32_t r1 = 0;
    bool ok1 = run_counter_phase(false, &r1);
    if (!ok1) return;

    print_line("  Hasil shared_counter  : ", r1, VGA_COLOR_LIGHT_RED);
    if (r1 != expected) {
        uint32_t lost = (r1 < expected) ? (expected - r1) : (r1 - expected);
        print_line("  Selisih (lost update) : ", lost, VGA_COLOR_LIGHT_RED);
        VGADriver::print_colored("  -> RACE CONDITION TERJADI: hasil tidak sama dengan nilai harapan!\n", VGA_COLOR_LIGHT_RED);
    } else {
        VGADriver::print_colored("  -> Race condition tidak muncul pada percobaan ini (ulangi pengujian).\n", VGA_COLOR_LIGHT_BROWN);
    }

    // ---------- FASE 2: dengan mutex ----------
    VGADriver::print_colored("\n[FASE 2] DENGAN Mutex (lock/unlock melindungi critical section):\n", VGA_COLOR_LIGHT_BROWN);
    uint32_t r2 = 0;
    bool ok2 = run_counter_phase(true, &r2);
    if (!ok2) return;

    print_line("  Hasil shared_counter  : ", r2, VGA_COLOR_LIGHT_GREEN);
    if (r2 == expected) {
        VGADriver::print_colored("  -> AMAN: mutual exclusion terjamin, hasil sama dengan nilai harapan!\n", VGA_COLOR_LIGHT_GREEN);
    } else {
        VGADriver::print_colored("  -> GAGAL: hasil masih menyimpang dari nilai harapan.\n", VGA_COLOR_LIGHT_RED);
    }

    // ---------- Ringkasan ----------
    VGADriver::print_colored("\n[RINGKASAN]\n", VGA_COLOR_LIGHT_CYAN);
    print_line("  Nilai harapan  : ", expected, VGA_COLOR_WHITE);
    print_line("  Tanpa mutex    : ", r1, (r1 == expected) ? VGA_COLOR_LIGHT_BROWN : VGA_COLOR_LIGHT_RED);
    print_line("  Dengan mutex   : ", r2, (r2 == expected) ? VGA_COLOR_LIGHT_GREEN : VGA_COLOR_LIGHT_RED);
    VGADriver::println("");
}