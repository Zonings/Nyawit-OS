ENTRY(_start)

SECTIONS
{
    /* Muat kernel pada alamat memori 1 Megabyte */
    . = 1M;

    /* Seksi Multiboot wajib berada di paling awal diikuti kode program */
    .text BLOCK(4K) : ALIGN(4K)
    {
        *(.multiboot)
        *(.text*)
    }

    /* Data read-only (string literal, konstanta) */
    .rodata BLOCK(4K) : ALIGN(4K)
    {
        *(.rodata*)
    }

    /* Data global yang sudah diinisialisasi */
    .data BLOCK(4K) : ALIGN(4K)
    {
        *(.data*)
    }

    /* Data belum diinisialisasi dan stack */
    .bss BLOCK(4K) : ALIGN(4K)
    {
        *(COMMON)
        *(.bss*)
    }
}