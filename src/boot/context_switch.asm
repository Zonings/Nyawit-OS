section .text
global irq0_stub
global isr_default_stub
extern k_schedule_tick

irq0_stub:
    cli
    ; Simpan register CPU ke stack thread saat ini (EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI)
    pushad

    ; Kirim ESP saat ini sebagai argumen ke fungsi C++ k_schedule_tick(uint32_t current_esp)
    push esp
    call k_schedule_tick
    ; Register EAX berisi ESP milik TCB berikutnya
    mov esp, eax

    ; Kirim sinyal End of Interrupt (EOI) ke Master PIC (port 0x20)
    mov al, 0x20
    out 0x20, al

    ; Pulihkan register milik thread berikutnya
    popad
    ; Pulihkan EIP, CS, dan EFLAGS untuk melanjutkan eksekusi thread berikutnya
    iret

isr_default_stub:
    iret