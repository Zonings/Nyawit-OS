# Nyawit-OS
Sebagai salah satu syarat lulus mata kuliah Sistem Operasi melalui Tugas besar membuat Mini OS[cite: 24]

---

## 📌 Rules & Workflow Kelompok

Untuk menjaga kerapian repositori dan stabilitas kode di branch utama, seluruh anggota kelompok **WAJIB** mematuhi aturan berkontribusi berikut[cite: 24]:

1. **Aturan Commit Message:** Setiap *commit* harus menyertakan pesan yang jelas dan spesifik mengenai perubahan atau fitur yang ditambahkan/diperbaiki[cite: 24].
   * *Contoh yang baik:* `git commit -m "feat: menambahkan fitur blablablabla"`[cite: 24]
   * *Contoh yang dilarang:* `git commit -m "update"` atau `git commit -m "fix bug"`[cite: 24]

2. **Larangan Push Langsung ke Branch `main`:**[cite: 24]
   * Dilarang keras melakukan `git push` langsung ke branch `main` tanpa persetujuan / review[cite: 24].
   * Seluruh perubahan pada branch `main` harus melalui *Pull Request* (PR) / *Merge Request* (MR) yang di-approve oleh pengelola repositori[cite: 24].

3. **Workflow Alur Kerja (Branching & Testing):**[cite: 24]
   * **Langkah 1:** Buat branch fitur/perbaikan baru tersendiri dari branch main[cite: 24].
     ```bash
     git checkout -b fitur-nama-anggota
     # Contoh: git checkout -b feature-tsaritsa-hint
     ```
   * **Langkah 2:** Kerjakan perubahan dan lakukan *testing* secara lokal sampai kode berjalan stabil tanpa error[cite: 24].
   * **Langkah 3:** Commit dan push branch Anda ke GitHub[cite: 24].
     ```bash
     git add .
     git commit -m "penjelasan fitur/perubahan yang dibuat"
     git push origin feature-tsaritsa-hint
     ```
   * **Langkah 4:** Buka repository di GitHub dan buat **Pull Request (PR)** ke branch `main`[cite: 24].
   * **Langkah 5:** Tunggu *code review* dan *approval* sebelum dilakukan merge ke `main`[cite: 24].

---

# 🗺️ Road Map Pengembangan Mini-OS (Panduan untuk Grup)

Gunakan daftar periksa (*checkboxes*) di bawah ini untuk memantau progres pengerjaan setiap fase. Pembagian sisa pekerjaan dilakukan secara paralel menggunakan *kontrak data (struktur data bersama)* di awal agar tidak terjadi konflik saat *merge* kode[cite: 24].

## 🌐 Fase 1: Pondasi & CLI Kernel
- [x] **1. Bootstrapping & CLI Kernel:** Bootstrapping sistem dan Command Line Interface (CLI) dasar (`nyawit@kernel:~$ `)[cite: 22, 24].
- [x] **Hasil Tes Fase 1:** Program bisa *boot* di QEMU dan mengeksekusi perintah CLI dasar (`help`, `clear`, `team`, `about`)[cite: 22, 24].

## 🚀 Fase 2: Sumber Daya Inti (Memori & Proses)
> **Catatan:** *Komponen ini menjadi fondasi untuk semua fase berikutnya[cite: 24].*

- [x] **Header Bersama (`src/kernel.hpp`):** Pembuatan kontrak struktur data `MemBlock` dan `TCB` (`ThreadState`)[cite: 21, 24].
- [x] **6. Alokator Memori Dinamis (`src/memory.cpp`):** Mengatur alokasi dan dealokasi memori (`k_malloc`/`k_free`), informasi memori (`meminfo`), serta penanganan aman *Out of Memory* (`testmem`)[cite: 20, 22, 24].
- [x] **2. Pengelolaan Proses & Thread (`src/process.cpp`):** Struktur data TCB, pengelolaan 5 status (*New, Ready, Running, Waiting, Terminated*), serta pengujian 2 *kernel thread* (`testthread` & `ps`)[cite: 19, 21, 22, 24].

## ⚡ Fase 3: Kontrol, Konkurensi & Keamanan
> **Catatan:** *Bergantung pada hasil Fase 2 (membutuhkan struktur proses/thread)[cite: 24].*

- [ ] **3. Penjadwalan CPU Preemptive:** Algoritma penjadwalan (seperti *Round Robin* atau *Priority*) yang bisa melakukan *context switching* secara otomatis berdasarkan interupsi *timer*[cite: 24].
- [ ] **4. Sinkronisasi & 5. Deadlock:** Membuat mekanisme penguncian (Mutex, Semaphore) untuk mengatur akses bersama antar *thread* dan mendeteksi/mencegah *deadlock*[cite: 24].
- [ ] **Hasil Tes Fase 3:** Bisa menjalankan beberapa tugas secara bersamaan, melihat penjadwal bergantian mengeksekusi tugas, dan sengaja memicu *deadlock* untuk menguji penanganannya[cite: 24].

## 💾 Fase 4: Lapisan Penyimpanan & Proteksi
> **Catatan:** *Bergantung pada hasil Fase 2 (membutuhkan alokasi memori) dan manajemen proses[cite: 24].*

- [ ] **7. Virtual File System (VFS) Sederhana:** Abstraksi sistem file dasar untuk membuat folder/file, membaca, dan menulis data (bisa disimpan di memori atau *file* disk virtual)[cite: 24].
- [ ] **8. Proteksi & Hak Akses:** Mengatur hak akses (misalnya izin *read/write*) berdasarkan *user* atau tingkat privilese proses agar tidak sembarangan merusak memori/file lain[cite: 24].
- [ ] **Hasil Tes Fase 4:** Bisa mengetik perintah CLI untuk membuat file, menulis teks ke file (`echo > file.txt`), membaca file (`cat`), dan mendapati pesan *Permission Denied* jika hak akses dilanggar[cite: 24].

---