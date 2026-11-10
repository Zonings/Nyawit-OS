# Nyawit-OS
Sebagai salah satu syarat lulus mata kuliah Sistem Operasi melalaui Tugas besar membuat Mini OS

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

Fase 1 sudah selesai, sekarang kita bisa membagi sisa pekerjaan secara paralel dengan aman menggunakan *kontrak data (struktur data bersama)* di awal agar tidak terjadi konflik saat *merge* kode.



## 🌐 Fase 1: Pondasi & CLI Kernel
* **Apa yang dibuat:** Bootstrapping sistem dan Command Line Interface (CLI) dasar.
* **Hasil tes:** Program bisa *boot* (menyala) dan menampilkan *prompt* perintah (seperti `minios>`) di mana kita bisa mengetik perintah dasar.



## 🚀 Fase 2: Sumber Daya Inti (Memori & Proses)
> **Catatan:** *Komponen ini harus diselesaikan terlebih dahulu karena akan menjadi fondasi untuk semua fase berikutnya.*

* **6. Alokator Memori Dinamis:** Mengatur alokasi dan dealokasi memori (mirip `malloc`/`free` di C) agar OS bisa menggunakan memori secara dinamis.
* **2. Pengelolaan Proses & Thread:** Membuat struktur data dasar untuk proses dan *thread* (seperti *Process Control Board* / PCB), serta cara membuat/menghapusnya.
* **Cara kerja paralel:** Selesaikan pembuatan *header file* (struktur data bersama) untuk *Process* dan *Memory* dulu, baru bagi tugas siapa yang membuat alokator memori dan siapa yang membuat manajemen proses.



## ⚡ Fase 3: Kontrol, Konkurensi & Keamanan
> **Catatan:** *Bergantung pada hasil Fase 2 (membutuhkan struktur proses/thread).*

* **3. Penjadwalan CPU Preemptive:** Algoritma penjadwalan (seperti *Round Robin* atau *Priority*) yang bisa melakukan *context switching* secara otomatis berdasarkan interupsi *timer*.
* **4. Sinkronisasi & 5. Deadlock:** Membuat mekanisme penguncian (Mutex, Semaphore) untuk mengatur akses bersama antar *thread* dan mendeteksi/mencegah *deadlock*.
* **Hasil tes:** Bisa menjalankan beberapa tugas secara bersamaan, melihat penjadwal bergantian mengeksekusi tugas, dan sengaja memicu *deadlock* untuk menguji penanganannya.



## 💾 Fase 4: Lapisan Penyimpanan & Proteksi
> **Catatan:** *Bergantung pada hasil Fase 2 (membutuhkan alokasi memori) dan manajemen proses.*

* **7. Virtual File System (VFS) Sederhana:** Abstraksi sistem file dasar untuk membuat folder/file, membaca, dan menulis data (bisa disimpan di memori atau *file* disk virtual).
* **8. Proteksi & Hak Akses:** Mengatur hak akses (misalnya izin *read/write*) berdasarkan *user* atau tingkat privilese proses agar tidak sembarangan merusak memori/file lain.
* **Hasil tes:** Bisa mengetik perintah CLI untuk membuat file, menulis teks ke file (`echo > file.txt`), membaca file (`cat`), dan mendapati pesan *Permission Denied* jika hak akses dilanggar.

---
