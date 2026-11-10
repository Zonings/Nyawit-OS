#include "kernel.hpp"

static PCB* process_head = nullptr;
static int next_pid = 1;

// Utilitas copy string sederhana
static void k_strcpy(char* dest, const char* src) {
    int i = 0;
    while (src[i] != '\0' && i < 31) {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

void init_process_manager() {
    // Membuat kernel init process (PID 1)
    k_create_process("kernel_idle");
}

int k_create_process(const char* name) {
    // Gunakan k_malloc dari Anggota 1 untuk alokasi PCB dinamis!
    PCB* new_proc = (PCB*)k_malloc(sizeof(PCB));
    if (!new_proc) return -1;

    new_proc->pid = next_pid++;
    k_strcpy(new_proc->name, name);
    new_proc->state = (new_proc->pid == 1) ? PROCESS_RUNNING : PROCESS_READY;
    new_proc->esp = 0;
    new_proc->next = nullptr;

    if (process_head == nullptr) {
        process_head = new_proc;
    } else {
        PCB* temp = process_head;
        while (temp->next != nullptr) {
            temp = temp->next;
        }
        temp->next = new_proc;
    }

    return new_proc->pid;
}

bool k_terminate_process(int pid) {
    if (pid <= 1) return false; // Jangan hapus init/kernel process

    PCB* curr = process_head;
    PCB* prev = nullptr;

    while (curr != nullptr) {
        if (curr->pid == pid) {
            if (prev == nullptr) {
                process_head = curr->next;
            } else {
                prev->next = curr->next;
            }
            // Bebaskan memori PCB menggunakan k_free
            k_free(curr);
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

void cmd_ps() {
    VGADriver::print_colored("\nPID\tSTATUS\t\tNAMA PROSES\n", VGA_COLOR_LIGHT_BROWN);
    VGADriver::println("----------------------------------------");

    PCB* curr = process_head;
    while (curr != nullptr) {
        // Cetak PID
        char pid_str[8];
        pid_str[0] = '0' + (curr->pid % 10);
        pid_str[1] = '\0';
        VGADriver::print(pid_str);
        VGADriver::print("\t");

        // Cetak Status
        if (curr->state == PROCESS_RUNNING) {
            VGADriver::print_colored("RUNNING\t\t", VGA_COLOR_LIGHT_GREEN);
        } else if (curr->state == PROCESS_READY) {
            VGADriver::print_colored("READY\t\t", VGA_COLOR_LIGHT_CYAN);
        } else {
            VGADriver::print("UNKNOWN\t\t");
        }

        // Cetak Nama
        VGADriver::println(curr->name);
        curr = curr->next;
    }
    VGADriver::println("");
}