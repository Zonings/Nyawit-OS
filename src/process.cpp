#include "kernel.hpp"

static TCB* thread_head = nullptr;
static uint32_t next_tid = 1;

// Variabel kontrol untuk Preemptive Round-Robin Scheduler (Fase 3)
static TCB main_kernel_tcb;
static TCB* current_running_thread = nullptr;
static volatile bool preemptive_active = false;
static uint32_t tick_counter = 0;
static const uint32_t TIME_SLICE_TICKS = 3; // Context switch otomatis tiap 3 tick (30 ms)

static void k_strcpy(char* dest, const char* src) {
    int i = 0;
    while (src[i] != '\0' && i < 31) {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

static const char* state_to_str(ThreadState state) {
    switch (state) {
        case THREAD_NEW:        return "NEW";
        case THREAD_READY:      return "READY";
        case THREAD_RUNNING:    return "RUNNING";
        case THREAD_WAITING:    return "WAITING";
        case THREAD_TERMINATED: return "TERMINATED";
        default:                return "UNKNOWN";
    }
}

// Dipanggil otomatis via 'ret' ketika fungsi ThreadEntry preemptive selesai dieksekusi
static void k_thread_exit() {
    asm volatile("cli");
    if (current_running_thread != nullptr) {
        k_set_thread_state(current_running_thread, THREAD_TERMINATED);
    }
    asm volatile("sti");

    // Tunggu interupsi PIT IRQ0 mengalihkan CPU ke thread berikutnya
    while (true) {
        asm volatile("hlt");
    }
}

void init_thread_manager() {
    thread_head = nullptr;
    next_tid = 1;
    preemptive_active = false;
    tick_counter = 0;

    // Inisialisasi TCB untuk thread utama kernel/CLI (TID 0)
    main_kernel_tcb.esp = 0;
    main_kernel_tcb.tid = 0;
    k_strcpy(main_kernel_tcb.name, "kernel_main");
    main_kernel_tcb.state = THREAD_RUNNING;
    main_kernel_tcb.entry = nullptr;
    main_kernel_tcb.stack_base = nullptr;
    main_kernel_tcb.stack_size = 0;
    main_kernel_tcb.step = 0;
    main_kernel_tcb.result = 0;
    main_kernel_tcb.is_preemptive = true;
    main_kernel_tcb.next = nullptr;

    current_running_thread = &main_kernel_tcb;
}

void k_set_thread_state(TCB* thread, ThreadState new_state) {
    if (thread == nullptr || thread->state == new_state) return;

    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    ThreadState old_state = thread->state;
    thread->state = new_state;

    VGADriver::print("  [TID ");
    k_print_uint(thread->tid);
    VGADriver::print(" | ");
    VGADriver::print(thread->name);
    VGADriver::print("] Status: ");
    VGADriver::print_colored(state_to_str(old_state), VGA_COLOR_LIGHT_BROWN);
    VGADriver::print(" -> ");

    if (new_state == THREAD_RUNNING) {
        VGADriver::print_colored(state_to_str(new_state), VGA_COLOR_LIGHT_GREEN);
    } else if (new_state == THREAD_WAITING) {
        VGADriver::print_colored(state_to_str(new_state), VGA_COLOR_LIGHT_MAGENTA);
    } else if (new_state == THREAD_TERMINATED) {
        VGADriver::print_colored(state_to_str(new_state), VGA_COLOR_LIGHT_RED);
    } else {
        VGADriver::print_colored(state_to_str(new_state), VGA_COLOR_LIGHT_CYAN);
    }
    VGADriver::println("");

    if (eflags & 0x200) asm volatile("sti");
}

TCB* k_create_thread(const char* name, ThreadEntry entry) {
    uint32_t eflags;
    asm volatile("pushf; pop %0; cli" : "=r"(eflags));

    // Alokasi struktur TCB dan stack 4 KB menggunakan k_malloc dari Modul 2
    TCB* tcb = (TCB*)k_malloc(sizeof(TCB));
    if (tcb == nullptr) {
        if (eflags & 0x200) asm volatile("sti");
        return nullptr;
    }

    uint8_t* stack = (uint8_t*)k_malloc(4096);
    if (stack == nullptr) {
        k_free(tcb);
        if (eflags & 0x200) asm volatile("sti");
        return nullptr;
    }

    tcb->tid = next_tid++;
    k_strcpy(tcb->name, name);
    tcb->state = THREAD_NEW;
    tcb->entry = entry;
    tcb->stack_base = stack;
    tcb->stack_size = 4096;
    tcb->step = 0;
    tcb->result = 0;
    tcb->is_preemptive = false;
    tcb->next = nullptr;

    // Susun stack frame awal x86 (kompatibel dengan cdecl & popad + iret)
    uint32_t* sp = (uint32_t*)(stack + 4096);
    *(--sp) = (uint32_t)tcb;               // [ESP + 4]: Argumen pertama (TCB* self)
    *(--sp) = (uint32_t)&k_thread_exit;    // [ESP + 0]: Return address saat entry() selesai
    *(--sp) = 0x202;                       // EFLAGS (IF = 1 agar interrupt timer aktif)
    *(--sp) = 0x08;                        // CS (Kernel Code Segment di GDT)
    *(--sp) = (uint32_t)entry;             // EIP (Entry point fungsi thread)

    // 8 register umum untuk instruksi popad (EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI)
    for (int i = 0; i < 8; i++) {
        *(--sp) = 0;
    }
    tcb->esp = (uint32_t)sp;

    VGADriver::print("  [TID ");
    k_print_uint(tcb->tid);
    VGADriver::print(" | ");
    VGADriver::print(tcb->name);
    VGADriver::print("] Dibuat dengan status awal: ");
    VGADriver::print_colored("NEW\n", VGA_COLOR_LIGHT_BROWN);

    // Masukkan ke antrean thread (thread_head)
    if (thread_head == nullptr) {
        thread_head = tcb;
    } else {
        TCB* curr = thread_head;
        while (curr->next != nullptr) {
            curr = curr->next;
        }
        curr->next = tcb;
    }

    // Transisi NEW -> READY
    k_set_thread_state(tcb, THREAD_READY);

    if (eflags & 0x200) asm volatile("sti");
    return tcb;
}

TCB* k_create_preemptive_thread(const char* name, ThreadEntry entry) {
    TCB* tcb = k_create_thread(name, entry);
    if (tcb != nullptr) {
        tcb->is_preemptive = true;
    }
    return tcb;
}

// ==========================================================
// TUGAS THREAD KOOPERATIF (MODUL 2 - TETAP DIPERTAHANKAN)
// ==========================================================
static void task_hitung_sigma(TCB* self) {
    if (self->step == 0) {
        uint32_t sum = 0;
        for (uint32_t i = 1; i <= 50; i++) sum += i;
        self->result = sum;
        self->step = 1;

        VGADriver::print("    -> Tugas Thread 1 (Tahap 1): Jumlah 1..50 = ");
        k_print_uint(self->result);
        VGADriver::println(" (Yield menunggu I/O)");

        k_set_thread_state(self, THREAD_WAITING);
    } else {
        for (uint32_t i = 51; i <= 100; i++) self->result += i;

        VGADriver::print("    -> Tugas Thread 1 (Tahap 2): Total akhir 1..100 = ");
        k_print_uint(self->result);
        VGADriver::println("");

        k_set_thread_state(self, THREAD_TERMINATED);
    }
}

static void task_fibonacci(TCB* self) {
    if (self->step == 0) {
        uint32_t a = 0, b = 1;
        for (int i = 0; i < 5; i++) {
            uint32_t tmp = a + b;
            a = b;
            b = tmp;
        }
        self->result = b;
        self->step = 1;

        VGADriver::print("    -> Tugas Thread 2 (Tahap 1): Fibonacci ke-5 = ");
        k_print_uint(self->result);
        VGADriver::println(" (Yield menunggu resource)");

        k_set_thread_state(self, THREAD_WAITING);
    } else {
        uint32_t a = 5, b = 8;
        for (int i = 5; i < 10; i++) {
            uint32_t tmp = a + b;
            a = b;
            b = tmp;
        }
        self->result = b;

        VGADriver::print("    -> Tugas Thread 2 (Tahap 2): Fibonacci ke-10 = ");
        k_print_uint(self->result);
        VGADriver::println("");

        k_set_thread_state(self, THREAD_TERMINATED);
    }
}

void k_run_scheduler() {
    bool active = true;
    while (active) {
        active = false;
        TCB* curr = thread_head;

        while (curr != nullptr) {
            if (!curr->is_preemptive && curr->state != THREAD_TERMINATED) {
                active = true;

                if (curr->state == THREAD_WAITING) {
                    k_set_thread_state(curr, THREAD_READY);
                }

                if (curr->state == THREAD_READY) {
                    k_set_thread_state(curr, THREAD_RUNNING);
                    if (curr->entry != nullptr) {
                        curr->entry(curr);
                    }
                    if (curr->state == THREAD_TERMINATED && curr->stack_base != nullptr) {
                        k_free(curr->stack_base);
                        curr->stack_base = nullptr;
                    }
                }
            }
            curr = curr->next;
        }
    }
}

// ==========================================================
// SCHEDULER PREEMPTIVE ROUND-ROBIN (FASE 3 - PIT IRQ0)
// ==========================================================
extern "C" uint32_t k_schedule_tick(uint32_t current_esp) {
    if (!preemptive_active || current_running_thread == nullptr) {
        return current_esp;
    }

    // Simpan stack pointer (ESP) milik thread yang sedang dipotong interupsi
    current_running_thread->esp = current_esp;

    tick_counter++;
    if (tick_counter < TIME_SLICE_TICKS && current_running_thread->state == THREAD_RUNNING) {
        return current_esp;
    }
    tick_counter = 0;

    // Cari thread berikutnya yang READY dan bertipe preemptive secara Round-Robin
    TCB* next_thread = nullptr;

    // 1. Cari mulai dari node setelah current_running_thread di dalam thread_head
    TCB* scan = (current_running_thread == &main_kernel_tcb)
                    ? thread_head
                    : current_running_thread->next;

    while (scan != nullptr) {
        if (scan->is_preemptive && scan->state == THREAD_READY) {
            next_thread = scan;
            break;
        }
        scan = scan->next;
    }

    // 2. Jika belum ketemu, bungkus (wrap-around) ke main_kernel_tcb lalu awal thread_head
    if (next_thread == nullptr) {
        if (current_running_thread != &main_kernel_tcb && main_kernel_tcb.state == THREAD_READY) {
            next_thread = &main_kernel_tcb;
        } else {
            scan = thread_head;
            while (scan != nullptr && scan != current_running_thread) {
                if (scan->is_preemptive && scan->state == THREAD_READY) {
                    next_thread = scan;
                    break;
                }
                scan = scan->next;
            }
        }
    }

    // Jika tidak ada kandidat lain (misalnya hanya tersisa kernel_main), lanjutkan thread saat ini
    if (next_thread == nullptr) {
        return current_esp;
    }

    // Perbarui transisi status thread lama dan thread terpilih
    if (current_running_thread->state == THREAD_RUNNING) {
        current_running_thread->state = THREAD_READY;
    }
    next_thread->state = THREAD_RUNNING;
    current_running_thread = next_thread;

    return current_running_thread->esp;
}

// ==========================================================
// TUGAS THREAD PREEMPTIVE (TANPA YIELD MANUAL)
// ==========================================================
static void worker_alpha_preemptive(TCB* self) {
    for (uint32_t i = 1; i <= 5; i++) {
        self->result += i * 10;
        VGADriver::print_colored("  [Worker_Alpha] ", VGA_COLOR_LIGHT_GREEN);
        VGADriver::print("Iterasi ke-");
        k_print_uint(i);
        VGADriver::print(" | Akumulasi = ");
        k_print_uint(self->result);
        VGADriver::println("");

        // Busy-wait agar PIT Timer IRQ0 memicu context switch di tengah loop
        for (volatile uint32_t d = 0; d < 18000000; d++) {}
    }
}

static void worker_beta_preemptive(TCB* self) {
    for (uint32_t i = 1; i <= 5; i++) {
        self->result += i * 100;
        VGADriver::print_colored("  [Worker_Beta]  ", VGA_COLOR_LIGHT_MAGENTA);
        VGADriver::print("Iterasi ke-");
        k_print_uint(i);
        VGADriver::print(" | Akumulasi = ");
        k_print_uint(self->result);
        VGADriver::println("");

        for (volatile uint32_t d = 0; d < 18000000; d++) {}
    }
}

void cmd_test_preemptive() {
    VGADriver::print_colored("\n=== PENGUJIAN FASE 3: PREEMPTIVE ROUND-ROBIN SCHEDULER ===\n", VGA_COLOR_LIGHT_CYAN);
    VGADriver::println("Membuat 2 thread mandiri yang diinterupsi otomatis oleh PIT Timer (IRQ0)...\n");

    TCB* t1 = k_create_preemptive_thread("Worker_Alpha", worker_alpha_preemptive);
    TCB* t2 = k_create_preemptive_thread("Worker_Beta", worker_beta_preemptive);

    if (t1 == nullptr || t2 == nullptr) {
        VGADriver::print_colored("[ERROR] Gagal mengalokasikan memori TCB/Stack.\n\n", VGA_COLOR_LIGHT_RED);
        return;
    }

    VGADriver::print_colored("\nMemulai eksekusi preemptive (tanpa yield manual):\n", VGA_COLOR_LIGHT_BROWN);

    // Aktifkan penjadwalan preemptive pada handler IRQ0
    asm volatile("cli");
    main_kernel_tcb.state = THREAD_RUNNING;
    current_running_thread = &main_kernel_tcb;
    tick_counter = 0;
    preemptive_active = true;
    asm volatile("sti");

    // Tunggu sampai kedua worker selesai dieksekusi oleh hardware timer
    while (t1->state != THREAD_TERMINATED || t2->state != THREAD_TERMINATED) {
        asm volatile("hlt");
    }

    // Matikan mode preemptive dan bebaskan stack dinamis kedua worker
    asm volatile("cli");
    preemptive_active = false;
    current_running_thread = &main_kernel_tcb;
    main_kernel_tcb.state = THREAD_RUNNING;
    asm volatile("sti");

    if (t1->stack_base != nullptr) {
        k_free(t1->stack_base);
        t1->stack_base = nullptr;
    }
    if (t2->stack_base != nullptr) {
        k_free(t2->stack_base);
        t2->stack_base = nullptr;
    }

    VGADriver::print_colored("\n[OK] Kedua thread selesai dieksekusi secara preemptive! Ketik 'ps' untuk cek TCB.\n\n", VGA_COLOR_LIGHT_GREEN);
}

void cmd_ps() {
    VGADriver::print_colored("\nTID\tSTATUS\t\tHASIL\tNAMA THREAD\n", VGA_COLOR_LIGHT_BROWN);
    VGADriver::println("--------------------------------------------------");

    if (thread_head == nullptr) {
        VGADriver::println("  (Belum ada thread yang dijalankan. Ketik 'testthread' atau 'preempt')");
        VGADriver::println("");
        return;
    }

    TCB* curr = thread_head;
    while (curr != nullptr) {
        k_print_uint(curr->tid);
        VGADriver::print("\t");

        if (curr->state == THREAD_TERMINATED) {
            VGADriver::print_colored("TERMINATED\t", VGA_COLOR_LIGHT_RED);
        } else if (curr->state == THREAD_RUNNING) {
            VGADriver::print_colored("RUNNING\t\t", VGA_COLOR_LIGHT_GREEN);
        } else if (curr->state == THREAD_WAITING) {
            VGADriver::print_colored("WAITING\t\t", VGA_COLOR_LIGHT_MAGENTA);
        } else {
            VGADriver::print_colored("READY\t\t", VGA_COLOR_LIGHT_CYAN);
        }

        k_print_uint(curr->result);
        VGADriver::print("\t");
        VGADriver::println(curr->name);
        curr = curr->next;
    }
    VGADriver::println("");
}

void cmd_test_threads() {
    VGADriver::print_colored("\n=== PENGUJIAN MULTI-THREADING & SIKLUS STATUS ===\n", VGA_COLOR_LIGHT_CYAN);
    k_create_thread("Worker_Sigma", task_hitung_sigma);
    k_create_thread("Worker_Fibonacci", task_fibonacci);

    VGADriver::print_colored("\nMenjalankan Round-Robin Cooperative Scheduler:\n", VGA_COLOR_LIGHT_BROWN);
    k_run_scheduler();

    VGADriver::print_colored("\nSeluruh thread selesai dieksekusi! Ketik 'ps' untuk melihat tabel TCB.\n\n", VGA_COLOR_LIGHT_GREEN);
}