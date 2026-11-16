#include "kernel.hpp"

static TCB* thread_head = nullptr;
static uint32_t next_tid = 1;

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

void init_thread_manager() {
    thread_head = nullptr;
    next_tid = 1;
}

void k_set_thread_state(TCB* thread, ThreadState new_state) {
    if (thread == nullptr || thread->state == new_state) return;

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
}

TCB* k_create_thread(const char* name, ThreadEntry entry) {
    // Alokasi struktur TCB dan stack 4 KB menggunakan k_malloc
    TCB* tcb = (TCB*)k_malloc(sizeof(TCB));
    if (tcb == nullptr) return nullptr;

    uint8_t* stack = (uint8_t*)k_malloc(4096);
    if (stack == nullptr) {
        k_free(tcb);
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
    tcb->next = nullptr;

    VGADriver::print("  [TID ");
    k_print_uint(tcb->tid);
    VGADriver::print(" | ");
    VGADriver::print(tcb->name);
    VGADriver::print("] Dibuat dengan status awal: ");
    VGADriver::print_colored("NEW\n", VGA_COLOR_LIGHT_BROWN);

    // Masukkan ke antrean thread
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
    return tcb;
}

// ==========================================================
// TUGAS THREAD 1: Menghitung Deret Penjumlahan (1..100)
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

        // Masuk ke status WAITING
        k_set_thread_state(self, THREAD_WAITING);
    } else {
        for (uint32_t i = 51; i <= 100; i++) self->result += i;

        VGADriver::print("    -> Tugas Thread 1 (Tahap 2): Total akhir 1..100 = ");
        k_print_uint(self->result);
        VGADriver::println("");

        // Tugas selesai -> TERMINATED
        k_set_thread_state(self, THREAD_TERMINATED);
    }
}

// ==========================================================
// TUGAS THREAD 2: Menghitung Bilangan Fibonacci ke-10
// ==========================================================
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

        // Masuk ke status WAITING
        k_set_thread_state(self, THREAD_WAITING);
    } else {
        uint32_t a = 5, b = 8; // Melanjutkan dari suku ke-5
        for (int i = 5; i < 10; i++) {
            uint32_t tmp = a + b;
            a = b;
            b = tmp;
        }
        self->result = b;

        VGADriver::print("    -> Tugas Thread 2 (Tahap 2): Fibonacci ke-10 = ");
        k_print_uint(self->result);
        VGADriver::println("");

        // Tugas selesai -> TERMINATED
        k_set_thread_state(self, THREAD_TERMINATED);
    }
}

void k_run_scheduler() {
    bool active = true;
    while (active) {
        active = false;
        TCB* curr = thread_head;

        while (curr != nullptr) {
            if (curr->state != THREAD_TERMINATED) {
                active = true;

                // Jika sedang WAITING, event selesai -> kembali ke READY
                if (curr->state == THREAD_WAITING) {
                    k_set_thread_state(curr, THREAD_READY);
                }

                // Dispatch thread: READY -> RUNNING
                if (curr->state == THREAD_READY) {
                    k_set_thread_state(curr, THREAD_RUNNING);
                    if (curr->entry != nullptr) {
                        curr->entry(curr);
                    }
                    // Jika sudah TERMINATED, bebaskan stack dinamisnya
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

void cmd_ps() {
    VGADriver::print_colored("\nTID\tSTATUS\t\tHASIL\tNAMA THREAD\n", VGA_COLOR_LIGHT_BROWN);
    VGADriver::println("--------------------------------------------------");

    if (thread_head == nullptr) {
        VGADriver::println("  (Belum ada thread yang dijalankan. Ketik 'testthread')");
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