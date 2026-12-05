#include "deadlock.hpp"

#define DEADLOCK_TIMEOUT_TICKS 500u      // 5 detik

static Mutex mutexA;
static Mutex mutexB;

// ----------------------------------------------------------
// Utilitas log
// ----------------------------------------------------------
static void dl_log(TCB* self, const char* msg) {
    uint32_t flags = sync_irq_save();    // cegah log saling menyela antar thread
    VGADriver::print("  [");
    VGADriver::print_colored(self->name, VGA_COLOR_LIGHT_CYAN);
    VGADriver::print("] ");
    VGADriver::println(msg);
    sync_irq_restore(flags);
}

static void dl_pause(TCB* self, uint32_t rounds) {
    for (uint32_t i = 0; i < rounds; i++) sync_yield(self);
}

static const char* dl_state_name(ThreadState s) {
    switch (s) {
        case THREAD_NEW:        return "NEW";
        case THREAD_READY:      return "READY";
        case THREAD_RUNNING:    return "RUNNING";
        case THREAD_WAITING:    return "WAITING";
        case THREAD_TERMINATED: return "TERMINATED";
        default:                return "UNKNOWN";
    }
}

static uint8_t dl_state_color(ThreadState s) {
    switch (s) {
        case THREAD_RUNNING:    return VGA_COLOR_LIGHT_GREEN;
        case THREAD_WAITING:    return VGA_COLOR_LIGHT_MAGENTA;
        case THREAD_TERMINATED: return VGA_COLOR_LIGHT_RED;
        default:                return VGA_COLOR_LIGHT_CYAN;
    }
}

static void dl_print_states(TCB** th, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        VGADriver::print("  ");
        VGADriver::print(th[i]->name);
        VGADriver::print(" : ");
        VGADriver::print_colored(dl_state_name(th[i]->state), dl_state_color(th[i]->state));
        VGADriver::println("");
    }
}

// ----------------------------------------------------------
// Deteksi circular wait (wait-for graph: thread -> mutex -> pemilik)
// ----------------------------------------------------------
static Mutex* dl_waiting_on(TCB* t) {
    if (mutexA.is_waiting(t)) return &mutexA;
    if (mutexB.is_waiting(t)) return &mutexB;
    return nullptr;
}

// Daftar thread yang membentuk siklus deadlock (urutan mengikuti arah wait-for)
static TCB*     deadlock_cycle_threads[SYNC_MAX_THREADS];
static uint32_t deadlock_cycle_count = 0;

static bool dl_find_cycle(TCB** th, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        TCB* cur = th[i];
        uint32_t len = 0;
        TCB* chain[SYNC_MAX_THREADS];
        chain[len++] = cur;
        for (uint32_t step = 0; step <= n; step++) {
            Mutex* m = dl_waiting_on(cur);
            if (m == nullptr) break;
            TCB* holder = m->get_owner();
            if (holder == nullptr) break;
            if (holder == th[i]) {
                // Siklus ditemukan: simpan anggotanya
                deadlock_cycle_count = len;
                for (uint32_t k = 0; k < len; k++) deadlock_cycle_threads[k] = chain[k];
                return true;
            }
            if (len >= SYNC_MAX_THREADS) break;
            chain[len++] = holder;
            cur = holder;
        }
    }
    return false;
}

static void dl_print_wait_for_graph(TCB** th, uint32_t n) {
    VGADriver::print_colored("\n[WAIT-FOR GRAPH]\n", VGA_COLOR_LIGHT_BROWN);
    for (uint32_t i = 0; i < n; i++) {
        Mutex* m = dl_waiting_on(th[i]);
        VGADriver::print("  ");
        VGADriver::print_colored(th[i]->name, VGA_COLOR_LIGHT_CYAN);
        if (m == nullptr) {
            VGADriver::println(" : tidak sedang menunggu mutex apa pun");
            continue;
        }
        VGADriver::print(" --menunggu--> ");
        VGADriver::print_colored(m->get_name(), VGA_COLOR_LIGHT_BROWN);
        VGADriver::print(" --dipegang oleh--> ");
        TCB* holder = m->get_owner();
        VGADriver::print_colored(holder ? holder->name : "(bebas)", VGA_COLOR_LIGHT_CYAN);
        VGADriver::println("");
    }
}

// ----------------------------------------------------------
// Pemulihan deadlock: VICTIM SELECTION
// ----------------------------------------------------------

// Pilih satu korban dari siklus (kebijakan: thread pertama pada siklus)
static TCB* dl_select_victim() {
    if (deadlock_cycle_count == 0) return nullptr;
    return deadlock_cycle_threads[0];
}

// Keluarkan thread dari antrean tunggu sebuah mutex (antrean tetap berurutan)
static void dl_remove_from_wait_queue(Mutex* m, TCB* t) {
    uint32_t flags = sync_irq_save();
    TCB* kept[MUTEX_MAX_WAITERS];
    uint32_t kept_count = 0;
    for (uint32_t i = 0; i < m->wq_count; i++) {
        TCB* w = m->wait_queue[(m->wq_head + i) % MUTEX_MAX_WAITERS];
        if (w != t) kept[kept_count++] = w;
    }
    for (uint32_t i = 0; i < MUTEX_MAX_WAITERS; i++) {
        m->wait_queue[i] = (i < kept_count) ? kept[i] : nullptr;
    }
    m->wq_head  = 0;
    m->wq_count = kept_count;
    sync_irq_restore(flags);
}

// Lepas semua mutex milik korban; Mutex::unlock() memindahkan hak akses
// ke thread berikutnya di antrean (WAITING -> READY).
static void dl_release_victim_mutexes(TCB* victim) {
    Mutex* all[2] = { &mutexA, &mutexB };
    for (uint32_t i = 0; i < 2; i++) {
        Mutex* m = all[i];
        if (!m->is_locked() || m->get_owner() != victim) continue;

        TCB* next = (m->waiter_count() > 0) ? m->wait_queue[m->wq_head] : nullptr;

        VGADriver::print("  - Melepas ");
        VGADriver::print_colored(m->get_name(), VGA_COLOR_LIGHT_BROWN);
        VGADriver::print(" milik ");
        VGADriver::print_colored(victim->name, VGA_COLOR_LIGHT_RED);
        m->unlock(victim);
        if (next != nullptr) {
            VGADriver::print(" -> hak akses dialihkan ke ");
            VGADriver::print_colored(next->name, VGA_COLOR_LIGHT_GREEN);
            VGADriver::print(" (WAITING -> READY)");
        } else {
            VGADriver::print(" (tidak ada thread yang mengantre)");
        }
        VGADriver::println("");
    }
}

// Putus siklus: korban dihentikan, mutex-nya dilepas, thread lain tetap hidup
static TCB* dl_recover_with_victim(TCB** th, uint32_t n) {
    (void)th; (void)n;
    TCB* victim = dl_select_victim();
    if (victim == nullptr) return nullptr;

    VGADriver::print_colored("\n[RECOVERY] Victim selection: memilih satu thread korban dari siklus\n", VGA_COLOR_LIGHT_BROWN);
    VGADriver::print("  Anggota siklus : ");
    for (uint32_t i = 0; i < deadlock_cycle_count; i++) {
        VGADriver::print_colored(deadlock_cycle_threads[i]->name, VGA_COLOR_LIGHT_CYAN);
        if (i + 1 < deadlock_cycle_count) VGADriver::print(", ");
    }
    VGADriver::println("");
    VGADriver::print("  Korban dipilih : ");
    VGADriver::print_colored(victim->name, VGA_COLOR_LIGHT_RED);
    VGADriver::println(" (thread pertama pada siklus)");

    // 1. Korban tidak lagi menunggu mutex mana pun
    dl_remove_from_wait_queue(&mutexA, victim);
    dl_remove_from_wait_queue(&mutexB, victim);

    // 2. Hentikan hanya korban
    k_set_thread_state(victim, THREAD_TERMINATED);
    VGADriver::print("  Status ");
    VGADriver::print_colored(victim->name, VGA_COLOR_LIGHT_RED);
    VGADriver::print(" diubah menjadi ");
    VGADriver::print_colored("TERMINATED", VGA_COLOR_LIGHT_RED);
    VGADriver::println("");

    // 3. Lepas mutex korban dan alihkan ke thread yang mengantre
    dl_release_victim_mutexes(victim);
    return victim;
}

// ----------------------------------------------------------
// Thread DEMO DEADLOCK (urutan lock berlawanan)
// ----------------------------------------------------------
static void demo_thread1(TCB* self) {
    dl_log(self, "Meminta mutexA...");
    mutexA.lock(self);
    dl_log(self, "BERHASIL memegang mutexA. Yield (memberi kesempatan thread lain)...");
    dl_pause(self, 2);

    dl_log(self, "Meminta mutexB (sambil tetap memegang mutexA)...");
    mutexB.lock(self);
    dl_log(self, "BERHASIL memegang mutexB (tidak tercapai saat deadlock)");

    mutexB.unlock(self);
    mutexA.unlock(self);
    sync_thread_finish(self);
}

static void demo_thread2(TCB* self) {
    dl_log(self, "Meminta mutexB...");
    mutexB.lock(self);
    dl_log(self, "BERHASIL memegang mutexB. Yield (memberi kesempatan thread lain)...");
    dl_pause(self, 2);

    dl_log(self, "Meminta mutexA (sambil tetap memegang mutexB)...");
    mutexA.lock(self);
    dl_log(self, "BERHASIL memegang mutexA (tidak tercapai saat deadlock)");

    mutexA.unlock(self);
    mutexB.unlock(self);
    sync_thread_finish(self);
}

// ----------------------------------------------------------
// Thread SOLUSI (lock ordering: selalu A lalu B)
// ----------------------------------------------------------
static void ordered_thread(TCB* self) {
    dl_log(self, "Meminta mutexA (urutan 1)...");
    mutexA.lock(self);
    dl_log(self, "BERHASIL memegang mutexA. Yield...");
    dl_pause(self, 2);

    dl_log(self, "Meminta mutexB (urutan 2)...");
    mutexB.lock(self);
    dl_log(self, "Memegang mutexA & mutexB: menjalankan critical section...");
    dl_pause(self, 1);

    mutexB.unlock(self);
    dl_log(self, "Melepas mutexB");
    mutexA.unlock(self);
    dl_log(self, "Melepas mutexA. Tugas selesai.");
    sync_thread_finish(self);
}

// ----------------------------------------------------------
// test_deadlock_demo()
// ----------------------------------------------------------
void test_deadlock_demo() {
    VGADriver::print_colored("\n=== DEMO DEADLOCK: CIRCULAR WAIT ===\n", VGA_COLOR_LIGHT_CYAN);
    VGADriver::println("  Thread 1 : lock mutexA -> mutexB");
    VGADriver::println("  Thread 2 : lock mutexB -> mutexA\n");

    mutexA.init("mutexA");
    mutexB.init("mutexB");

    TCB* th[2];
    th[0] = k_create_preemptive_thread("Deadlock_T1", demo_thread1);
    th[1] = k_create_preemptive_thread("Deadlock_T2", demo_thread2);
    if (th[0] == nullptr || th[1] == nullptr) {
        VGADriver::print_colored("[ERROR] Gagal mengalokasikan memori TCB/Stack.\n", VGA_COLOR_LIGHT_RED);
        sync_cleanup_threads(th, 2);
        return;
    }

    VGADriver::print_colored("\nMenjalankan thread (log status):\n", VGA_COLOR_LIGHT_BROWN);
    sync_sched_start(th, 2);

    bool deadlock = false;
    bool finished = false;
    bool timeout  = false;
    while (true) {
        if (sync_all_terminated(th, 2))            { finished = true; break; }
        if (dl_find_cycle(th, 2))                  { deadlock = true; break; }
        if (sync_ticks() > DEADLOCK_TIMEOUT_TICKS) { timeout  = true; break; }
        sync_main_idle();
    }
    sync_sched_stop();

    if (deadlock) {
        VGADriver::print_colored("\n[DEADLOCK TERDETEKSI] Circular wait antar thread!\n", VGA_COLOR_LIGHT_RED);
        dl_print_wait_for_graph(th, 2);

        VGADriver::print_colored("\n[STATUS THREAD]\n", VGA_COLOR_LIGHT_BROWN);
        dl_print_states(th, 2);

        VGADriver::println("\n  Kondisi Coffman terpenuhi: mutual exclusion, hold-and-wait,");
        VGADriver::println("  no preemption (mutex), dan circular wait. Kedua thread macet selamanya.");

        TCB* victim = dl_recover_with_victim(th, 2);

        if (victim != nullptr) {
            VGADriver::print_colored("\n[STATUS THREAD SETELAH VICTIM SELECTION]\n", VGA_COLOR_LIGHT_BROWN);
            dl_print_states(th, 2);

            // Lanjutkan eksekusi: thread yang selamat harus selesai secara normal
            VGADriver::print_colored("\nMelanjutkan thread yang selamat...\n", VGA_COLOR_LIGHT_BROWN);
            sync_sched_start(th, 2);
            bool rec_timeout = false;
            while (!sync_all_terminated(th, 2)) {
                if (sync_ticks() > DEADLOCK_TIMEOUT_TICKS) { rec_timeout = true; break; }
                sync_main_idle();
            }
            sync_sched_stop();

            VGADriver::print_colored("\n[STATUS AKHIR THREAD]\n", VGA_COLOR_LIGHT_BROWN);
            dl_print_states(th, 2);

            if (!rec_timeout) {
                VGADriver::print_colored("\n[RECOVERY BERHASIL] Siklus deadlock terputus: korban ", VGA_COLOR_LIGHT_GREEN);
                VGADriver::print_colored(victim->name, VGA_COLOR_LIGHT_RED);
                VGADriver::print_colored(" ditutup,\n", VGA_COLOR_LIGHT_GREEN);
                VGADriver::print_colored("  thread lainnya tetap berjalan dan selesai secara normal.\n", VGA_COLOR_LIGHT_GREEN);
            } else {
                VGADriver::print_colored("\n[RECOVERY GAGAL] Thread yang selamat tidak selesai dalam batas waktu.\n", VGA_COLOR_LIGHT_RED);
            }
        }
        sync_cleanup_threads(th, 2);
    } else if (finished) {
        VGADriver::print_colored("\n[INFO] Kedua thread selesai tanpa deadlock (penjadwalan tidak berinterleave). Ulangi pengujian.\n", VGA_COLOR_LIGHT_BROWN);
        dl_print_states(th, 2);
        sync_cleanup_threads(th, 2);
    } else if (timeout) {
        VGADriver::print_colored("\n[TIMEOUT] Deadlock tidak terdeteksi dalam batas waktu.\n", VGA_COLOR_LIGHT_RED);
        dl_print_states(th, 2);
        sync_cleanup_threads(th, 2);
    }
    VGADriver::println("");
}

// ----------------------------------------------------------
// test_deadlock_fix()
// ----------------------------------------------------------
void test_deadlock_fix() {
    VGADriver::print_colored("\n=== SOLUSI DEADLOCK: LOCK ORDERING ===\n", VGA_COLOR_LIGHT_CYAN);
    VGADriver::println("  Aturan   : semua thread WAJIB mengunci mutexA dahulu, baru mutexB");
    VGADriver::println("  Thread 1 : lock mutexA -> mutexB");
    VGADriver::println("  Thread 2 : lock mutexA -> mutexB\n");

    mutexA.init("mutexA");
    mutexB.init("mutexB");

    TCB* th[2];
    th[0] = k_create_preemptive_thread("Ordered_T1", ordered_thread);
    th[1] = k_create_preemptive_thread("Ordered_T2", ordered_thread);
    if (th[0] == nullptr || th[1] == nullptr) {
        VGADriver::print_colored("[ERROR] Gagal mengalokasikan memori TCB/Stack.\n", VGA_COLOR_LIGHT_RED);
        sync_cleanup_threads(th, 2);
        return;
    }

    VGADriver::print_colored("\nMenjalankan thread (log status):\n", VGA_COLOR_LIGHT_BROWN);
    sync_sched_start(th, 2);

    bool timeout = false;
    while (!sync_all_terminated(th, 2)) {
        if (sync_ticks() > DEADLOCK_TIMEOUT_TICKS) { timeout = true; break; }
        sync_main_idle();
    }
    sync_sched_stop();

    VGADriver::print_colored("\n[STATUS AKHIR THREAD]\n", VGA_COLOR_LIGHT_BROWN);
    dl_print_states(th, 2);

    if (!timeout) {
        VGADriver::print_colored("\n[OK] Tidak ada deadlock: kedua thread selesai dengan status TERMINATED.\n", VGA_COLOR_LIGHT_GREEN);
    } else {
        VGADriver::print_colored("\n[GAGAL] Thread tidak selesai dalam batas waktu.\n", VGA_COLOR_LIGHT_RED);
    }

    sync_cleanup_threads(th, 2);
    VGADriver::println("");
}