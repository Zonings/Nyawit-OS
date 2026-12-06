# Petunjuk Membangun (Build) dan Menjalankan Nyawit-OS

Dokumen ini berisi panduan langkah demi langkah untuk menyiapkan lingkungan kompilasi *freestanding* x86 32-bit, membangun biner kernel **Nyawit-OS**, serta menjalankannya di atas emulator **QEMU**.

## 1. Prasyarat Lingkungan & Toolchain

Pengembangan dan kompilasi **Nyawit-OS** dilakukan pada lingkungan **Linux (Ubuntu/Debian)** atau **Windows Subsystem for Linux (WSL2)** dengan komponen berikut:

* **NASM (`nasm`):** Assembler untuk mengompilasi kode *bootloader* Multiboot v1 (`src/boot/boot.asm`) dan rutin *context switching* (`src/boot/context_switch.asm`) ke format objek ELF32.

* **GNU C++ Compiler (`g++` dengan `g++-multilib`):** Compiler C++ yang mendukung target arsitektur 32-bit (`-m32`) dalam mode *freestanding* (`-ffreestanding -fno-rtti -fno-exceptions -nostdlib`).

* **GNU Linker (`ld`):** Linker untuk menggabungkan seluruh berkas objek menjadi satu biner kernel sesuai peta memori pada `linker.ld` (alamat fisik `1 MB` / `0x100000`).

* **Make (`make`):** Utilitas otomatisasi proses kompilasi berdasarkan aturan pada `Makefile`.

* **QEMU (`qemu-system-i386`):** Emulator mesin arsitektur x86 32-bit untuk menjalankan biner kernel secara *bare-metal*.

### Instalasi Dependensi (Ubuntu / Debian / WSL2)

Buka terminal dan jalankan perintah berikut untuk memasang seluruh paket *toolchain* yang dibutuhkan:

```bash
sudo apt update
sudo apt install -y build-essential g++-multilib nasm qemu-system-x86 make
```

## 2. Langkah Membangun (Build) Kernel

1. **Masuk ke Direktori Proyek**
   Arahkan terminal ke direktori utama repositori `nyawit-os`:

   ```bash
   cd /path/ke/nyawit-os
   ```

2. **Kompilasi Seluruh Sumber Kode**
   Jalankan perintah `make` untuk mengompilasi seluruh berkas `.asm` dan `.cpp` di dalam `src/` menjadi biner kernel akhir `build/nyawit.bin`:

   ```bash
   make
   ```

   *(Opsional)* Apabila ingin melakukan kompilasi ulang dari awal dan menghapus berkas objek lama:

   ```bash
   make clean && make
   ```

3. **Alur Proses Build Otomatis (`Makefile` & `linker.ld`)**

   * `nasm -f elf32` mengompilasi berkas di `src/boot/` menjadi `build/boot/*.o`.

   * `g++ -m32 -ffreestanding -fno-pie -fno-rtti -fno-exceptions -nostdlib -O2` mengompilasi seluruh modul C++ (`cpu`, `drivers`, `kernel`, `fs`, dan `apps`).

   * `ld -m elf_i386 -T linker.ld -nostdlib` menautkan seluruh objek dan menempatkan *Multiboot v1 Header* tepat di awal alamat `0x100000` menghasilkan `build/nyawit.bin`.

## 3. Menjalankan Nyawit-OS di QEMU

Setelah proses kompilasi selesai tanpa galat (*error*), jalankan perintah berikut untuk meluncurkan **Nyawit-OS** secara langsung ke dalam emulator QEMU:

```bash
make run
```

Perintah di atas secara internal mengeksekusi:

```bash
qemu-system-i386 -kernel build/nyawit.bin
```

> **Catatan Pengguna WSL2:** Pastikan dukungan tampilan grafis **WSLg** (Windows 11) atau *X-Server* (Windows 10) aktif agar jendela antarmuka VGA QEMU dapat muncul di layar.

## 4. Navigasi Antarmuka (Menu Dashboard & Mode CLI)

Saat pertama kali menyala di QEMU, **Nyawit-OS** menampilkan ilustrasi pohon sawit, logo blok **NYAWIT OS**, dan **Menu Utama (5 Kategori)**. Klik di dalam jendela QEMU untuk mulai bernavigasi:

### A. Kontrol Menu Utama & Dashboard Kategori

| Tombol | Fungsi Navigasi |
| :--- | :--- |
| **`Panah Atas` / `Panah Bawah`** | Memilih kategori pada Menu Utama atau memilih perintah pada Dashboard. |
| **`Enter` / `Z`** | Membuka kategori terpilih atau menjalankan perintah (menampilkan kotak input bawah jika perintah butuh argumen). |
| **`W` / `S` / `A` / `D`** | Menggeser isi **Output Panel** secara vertikal (`W`/`S`) maupun horizontal (`A`/`D`). |
| **`X` / `ESC` / `M`** | Kembali dari layar Dashboard ke **Menu Utama**. |
| **`C`** | Langsung berpindah ke **Mode CLI Klasik** (`nyawit@kernel:~$`). |

### B. Daftar Perintah Pengujian Seluruh Modul & Fitur Utama

Seluruh perintah di bawah ini dapat dijalankan baik melalui **Dashboard Kategori** maupun diketik langsung pada **Mode CLI Klasik** (ketik `menu` di CLI untuk kembali ke layar Menu Utama):

| Modul / Kategori | Perintah CLI | Fungsi Pengujian |
| :--- | :--- | :--- |
| **Modul 1: Console & UI** | `help`, `team`, `about`, `clear`, `cli`, `menu` | Menampilkan daftar perintah, identitas tim, deskripsi arsitektur, membersihkan layar, serta berpindah antara Dashboard & CLI. |
| **Navigasi Layar CLI** | `Arrow Up/Down`, `PgUp/PgDn` | Menggulir (*scroll*) riwayat keluaran terminal hingga 200 baris ke belakang pada mode CLI. |
| **Modul 2: Manajemen Thread** | `testthread`, `ps` | Menguji siklus hidup 5 status TCB secara kooperatif dan memantau tabel proses aktif (`TID 0`–`N`). |
| **Modul 3: Preemptive RR** | `preempt` | Menguji *context switching* otomatis berbasis interupsi PIT Timer IRQ0 (100 Hz) tanpa `yield()`. |
| **Modul 4: Sinkronisasi** | `testsync` | Membandingkan *race condition* (*lost update*) tanpa Mutex vs proteksi konsisten dengan Mutex. |
| **Modul 5: Deadlock** | `deadlock`, `deadlockfix` | Simulasi deteksi *circular wait* + pemulihan otomatis (*Victim Selection*) serta pencegahan dengan *lock ordering*. |
| **Modul 6: Heap Memory** | `meminfo`, `testmem` | Memantau kapasitas *First-Fit Heap* (1 MB), uji `k_malloc`/`k_free`, dan penanganan aman *Out of Memory*. |
| **Modul 7: RAMDisk VFS** | `ls`, `mkdir`, `cd`, `pwd`, `touch`, `write`, `append`, `cat`, `rm` | Menguji operasi CRUD berkas dan direktori di dalam memori utama (*in-memory file system*). |
| **Modul 8: Proteksi RBAC** | `su root nyawit`, `su user`, `izintest` | Menguji pembatasan hak akses baca/tulis (`[rw]`, `[r-]`, `[--]`) antara `user` biasa dan `root`. |
| **Fitur Utama 1: Timbangan** | `timbang 1500 2800` | Menghitung total kotor, potongan sortasi 3%, dan pendapatan bersih penjualan Tandan Buah Segar (TBS). |
| **Fitur Utama 2: Minigame** | `sawitgame` | Menjalankan minigame truk sawit interaktif (`A`/`D` atau panah kiri/kanan, `ESC`/`Q` untuk keluar). |

## 5. Membersihkan Berkas Hasil Kompilasi

Untuk menghapus folder `build/` beserta seluruh berkas `.o` dan `nyawit.bin` hasil kompilasi, jalankan:

```bash
make clean
```