; Constants untuk Multiboot v1 Header
MBALIGN  equ  1 << 0            ; Align modul yang dimuat pada batas halaman
MEMINFO  equ  1 << 1            ; Berikan peta memori ke kernel
FLAGS    equ  MBALIGN | MEMINFO ; Flag Multiboot
MAGIC    equ  0x1BADB002        ; Magic number Multiboot v1
CHECKSUM equ -(MAGIC + FLAGS)   ; Checksum pembuktian Multiboot

section .multiboot
align 4
    dd MAGIC
    dd FLAGS
    dd CHECKSUM

; Alokasi ruang untuk stack kernel (16 KB)
section .bss
align 16
stack_bottom:
    resb 16384 ; 16 KB
stack_top:

; Entry point eksekusi kode
section .text
global _start
extern kmain

_start:
    ; Arahkan register ESP ke puncak stack yang baru dibuat
    mov esp, stack_top

    ; Matikan interupsi sementara (kita menggunakan polling I/O untuk Modul 1)
    cli

    ; Panggil fungsi utama C++ (kmain)
    call kmain

.hang:
    cli
    hlt
    jmp .hang