# 🌴Nyawit-OS
Sebagai salah satu syarat lulus mata kuliah Sistem Operasi melalui Tugas Besar membuat Mini OS.

---

## 📌 Rules & Workflow Kelompok

Untuk menjaga kerapian repositori dan stabilitas kode di branch utama, seluruh anggota kelompok **WAJIB** mematuhi aturan berkontribusi berikut:

1. **Aturan Commit Message:** Setiap *commit* harus menyertakan pesan yang jelas dan spesifik mengenai perubahan atau fitur yang ditambahkan/diperbaiki.
   * *Contoh yang baik:* `git commit -m "feat: menambahkan fitur blablablabla"`
   * *Contoh yang dilarang:* `git commit -m "update"` atau `git commit -m "fix bug"`

2. **Larangan Push Langsung ke Branch `main`:**
   * Dilarang keras melakukan `git push` langsung ke branch `main` tanpa persetujuan / review.
   * Seluruh perubahan pada branch `main` harus melalui *Pull Request* (PR) / *Merge Request* (MR) yang di-approve oleh pengelola repositori.

3. **Workflow Alur Kerja (Branching & Testing):**
   * **Langkah 1:** Buat branch fitur/perbaikan baru tersendiri dari branch main.
     ```bash
     git checkout -b fitur-nama-anggota
     # Contoh: git checkout -b feature-tsaritsa-hint
     ```
   * **Langkah 2:** Kerjakan perubahan dan lakukan *testing* secara lokal sampai kode berjalan stabil tanpa error.
   * **Langkah 3:** Commit dan push branch Anda ke GitHub.
     ```bash
     git add .
     git commit -m "penjelasan fitur/perubahan yang dibuat"
     git push origin feature-tsaritsa-hint
     ```
   * **Langkah 4:** Buka repository di GitHub dan buat **Pull Request (PR)** ke branch `main`.
   * **Langkah 5:** Tunggu *code review* dan *approval* sebelum dilakukan merge ke `main`.

---

# 🗺️ Road Map Pengembangan Mini-OS (Panduan untuk Grup)

> Seluruh pengerjaan fitur dibagi ke dalam 4 Fase Utama. Selesaikan *header file* (struktur data bersama) terlebih dahulu di awal fase agar anggota kelompok dapat bekerja secara paralel tanpa menyebabkan bentrok kode (*merge conflict*).

---

### 🌐 Fase 1: Pondasi & CLI Kernel
* **Ketergantungan:** - (Fase Pertama / Fondasi Awal)
* **Elemen Terkait:**
  * **1. Bootstrapping & CLI Kernel:**
    * *Syarat:* Bootloader memuat kernel ke RAM dan menjalankan antarmuka CLI internal yang menerima input dari keyboard atau terminal serial QEMU.
* **Hasil Tes:** OS berhasil booting di QEMU dan mengeksekusi minimal 3 perintah CLI buatan kelompok (misalnya: `minios>`, `help`, `version`, `clear`).

---

### 🚀 Fase 2: Sumber Daya Inti (Memori & Proses)
* **Ketergantungan:** ⚠️ **Membutuhkan Fase 1** (Membutuhkan Kernel CLI untuk pengujian perintah).
* **Elemen Terkait:**
  * **6. Alokator Memori Dinamis:**
    * *Syarat:* Mengimplementasikan alokator memori sederhana (mirip `malloc`/`free`) yang mendukung alokasi dan pelepasan memori dinamis.
  * **2. Pengelolaan Proses & Thread:**
    * *Syarat:* Struktur data pengelolaan thread/proses (*Process Control Block* / PCB) dan mekanisme transisi status thread (*New*, *Ready*, *Running*, *Waiting*, *Terminated*).
* **Cara Kerja Paralel:** Buat *header file* (`memory.h` dan `process.h`) bersama-sama terlebih dahulu. Anggota kelompok dapat membagi tugas: satu fokus menyelesaikan Alokator Memori, satu lagi fokus pada Manajemen Thread.
* **Hasil Tes:** 
  * Menampilkan perubahan kapasitas memori terpakai dan tersedia, membeberkan bukti memori lepas, serta menangani *Out of Memory* secara aman tanpa crash.
  * Menjalankan minimal 2 kernel thread dengan tugas berbeda dan menampilkan perubahan statusnya di terminal log.

---

### ⚡ Fase 3: Kontrol, Konkurensi & Keamanan
* **Ketergantungan:** ⚠️ **Membutuhkan Fase 2** (Sangat bergantung pada struktur data Thread/PCB dan Alokator Memori).
* **Elemen Terkait:**
  * **3. Penjadwalan CPU Preemptive:**
    * *Syarat:* Algoritma penjadwalan (*Round Robin* atau *Priority Scheduling*) yang nyata melakukan *context switching* via interupsi timer, bukan simulasi `printf`.
  * **4. Sinkronisasi:**
    * *Syarat:* Implementasi pengunci bersama (*Mutex* atau *Semaphore*) untuk melindungi *shared resources*.
  * **5. Deadlock:**
    * *Syarat:* Implementasi simulasi *deadlock* (dua thread saling menunggu pengunci yang dipegang pihak lawan) serta solusi pencegahannya (seperti *lock ordering*).
* **Hasil Tes:**
  * **CPU Scheduler:** Beberapa thread bergantian mengeksekusi CPU secara preemptive.
  * **Sinkronisasi:** Uji shared counter dengan 2 thread — buktikan terjadinya *race condition* tanpa sinkronisasi, dan konsistensi data saat pengunci diaktifkan.
  * **Deadlock:** Demonstrasi 2 thread terblokir secara permanen akibat penguncian berlawanan, lalu tunjukkan penyelesaiannya.

---

### 💾 Fase 4: Lapisan Penyimpanan & Proteksi
* **Ketergantungan:** ⚠️ **Membutuhkan Fase 2 & 3** (Membutuhkan alokasi memori, manajemen thread, dan mekanisme sinkronisasi/mutex).
* **Elemen Terkait:**
  * **7. Virtual File System (VFS) Sederhana:**
    * *Syarat:* Abstraksi sistem berkas sederhana berbasis RAMDisk atau memori.
  * **8. Proteksi & Hak Akses:**
    * *Syarat:* Pemisahan *User Mode* & *Kernel Mode* (memblokir akses ilegal ke memori kernel) **atau** sistem kontrol hak akses berkas (*Permission Control* / RWX).
* **Hasil Tes:**
  * **VFS:** Eksekusi operasi CRUD (Create, Read, Update, Delete) pada berkas teks melalui perintah CLI (`touch`, `cat`, `echo`, `rm`).
  * **Proteksi:** Buktikan akses yang diizinkan berhasil dan akses yang tidak diizinkan ditolak (muncul pesan error *Permission Denied* atau pembatalan akses memori kernel secara aman).
