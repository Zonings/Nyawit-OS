#include "vfs.hpp"

int k_strcmp(const char* a, const char* b);
size_t k_strlen(const char* s);

#define MAX_ENTRY 32    // maksimal file + folder
#define MAX_PATH  40
#define MAX_ISI   512   // maksimal isi 1 file
#define SANDI_ROOT "nyawit"   // sandi untuk masuk sebagai root

enum { OK, E_NONE, E_ADA, E_FOLDER, E_BUKAN_FOLDER, E_PENUH, E_ISI, E_DITOLAK };

static const char* const PESAN[] = {
    "OK", "Tidak ada", "Sudah ada", "Ini folder",
    "Bukan folder", "Penuh / Out of Memory", "Folder masih ada isinya",
    "Akses ditolak"
};

// 1 baris tabel = 1 file atau folder. Namanya disimpan sebagai path lengkap.
struct Entry {
    bool ada;              // slot ini terpakai atau tidak
    bool folder;
    bool baca_ok;          // user biasa boleh membaca file ini
    bool tulis_ok;         // user biasa boleh mengubah / menghapus file ini
    char path[MAX_PATH];   // contoh: "/tugas/a.txt"
    char* isi;             // isi file (dari k_malloc), folder = nullptr
};

static Entry tabel[MAX_ENTRY];   // tabel[0] = root "/"
static char cwd[MAX_PATH] = "/"; // folder yang sedang dibuka
static bool user_root = false;   // true = root (bebas akses), false = user biasa
static bool file_contoh_siap = false;   // sudah dibuat atau belum file contoh

static void cmd_test_izin();

// ---------- fungsi bantu ----------

// 'volatile' supaya compiler tidak mengubah loop ini jadi memcpy (tidak ada di kernel)
static void salin(char* tujuan, const char* asal, int n) {
    volatile char* d = tujuan;
    for (int i = 0; i < n; i++) d[i] = asal[i];
}

static void tempel(char* tujuan, const char* asal) {
    salin(tujuan + k_strlen(tujuan), asal, k_strlen(asal) + 1);
}

static void salah(int rc) {
    VGADriver::print_colored("[ERROR] ", VGA_COLOR_LIGHT_RED);
    VGADriver::print_colored(PESAN[rc], VGA_COLOR_LIGHT_RED);
    VGADriver::putchar('\n');
}

// cari entry berdasarkan path, hasilnya indeks tabel (-1 kalau tidak ada)
static int cari(const char* path) {
    for (int i = 0; i < MAX_ENTRY; i++) {
        if (tabel[i].ada && k_strcmp(tabel[i].path, path) == 0) return i;
    }
    return -1;
}

// ubah nama yang diketik user jadi path lengkap.
// Contoh: "a.txt" saat di /tugas -> "/tugas/a.txt"
static bool buat_path(const char* arg, char* hasil) {
    if (k_strlen(cwd) + k_strlen(arg) + 2 > 60) return false;
    hasil[0] = '\0';
    if (arg[0] != '/') {
        tempel(hasil, cwd);
        if (k_strlen(cwd) > 1) tempel(hasil, "/");
    }
    tempel(hasil, arg);
    int n = k_strlen(hasil);
    while (n > 1 && hasil[n - 1] == '/') hasil[--n] = '\0';
    return n < MAX_PATH;
}

// folder induk dari sebuah path. Contoh: "/tugas/a.txt" -> "/tugas"
static void induk(const char* path, char* hasil) {
    int n = k_strlen(path);
    while (n > 0 && path[n - 1] != '/') n--;
    if (n <= 1) { hasil[0] = '/'; hasil[1] = '\0'; return; }
    salin(hasil, path, n - 1);
    hasil[n - 1] = '\0';
}

// ---------- hak akses ----------

// root boleh semuanya. User biasa harus punya izin di file itu.
static bool boleh(int i, bool mau_tulis) {
    if (user_root) return true;
    return mau_tulis ? tabel[i].tulis_ok : tabel[i].baca_ok;
}

static void set_izin(const char* path, bool r, bool w) {
    int i = cari(path);
    if (i >= 0) {
        tabel[i].baca_ok = r;
        tabel[i].tulis_ok = w;
    }
}

// ---------- operasi VFS ----------

static int buat(const char* path, bool folder) {
    if (k_strlen(path) >= MAX_PATH) return E_PENUH;
    if (cari(path) >= 0) return E_ADA;

    char ibu[MAX_PATH];
    induk(path, ibu);
    int p = cari(ibu);                      // folder induknya harus ada
    if (p < 0) return E_NONE;
    if (!tabel[p].folder) return E_BUKAN_FOLDER;

    for (int i = 0; i < MAX_ENTRY; i++) {
        if (tabel[i].ada) continue;
        Entry* e = &tabel[i];
        e->isi = nullptr;
        if (!folder) {
            e->isi = (char*)k_malloc(MAX_ISI);
            if (e->isi == nullptr) return E_PENUH;   // memori habis
            e->isi[0] = '\0';
        }
        salin(e->path, path, k_strlen(path) + 1);
        e->folder = folder;
        e->baca_ok = true;                  // file baru: semua boleh baca & tulis
        e->tulis_ok = true;
        e->ada = true;
        return OK;
    }
    return E_PENUH;
}

// tulis teks ke file. File dibuat kalau belum ada, kalau sudah ada isinya ditimpa.
static int tulis(const char* path, const char* teks, int len) {
    int i = cari(path);
    if (i < 0) {
        int rc = buat(path, false);
        if (rc != OK) return rc;
        i = cari(path);
    } else if (tabel[i].folder) {
        return E_FOLDER;
    } else if (!boleh(i, true)) {
        return E_DITOLAK;
    }
    if (len > MAX_ISI - 1) len = MAX_ISI - 1;
    salin(tabel[i].isi, teks, len);
    tabel[i].isi[len] = '\0';
    return OK;
}

// tambahkan teks di akhir file yang sudah ada
static int tambah(const char* path, const char* teks, int len) {
    int i = cari(path);
    if (i < 0) return E_NONE;
    if (tabel[i].folder) return E_FOLDER;
    if (!boleh(i, true)) return E_DITOLAK;
    int sekarang = k_strlen(tabel[i].isi);
    if (sekarang + len > MAX_ISI - 1) return E_PENUH;     // file sudah kepenuhan
    salin(tabel[i].isi + sekarang, teks, len);
    tabel[i].isi[sekarang + len] = '\0';
    return OK;
}

static int baca(const char* path, int* i) {
    *i = cari(path);
    if (*i < 0) return E_NONE;
    if (tabel[*i].folder) return E_FOLDER;
    if (!boleh(*i, false)) return E_DITOLAK;
    return OK;
}

static int hapus(const char* path) {
    int i = cari(path);
    if (i <= 0) return E_NONE;              // 0 = root, tidak boleh dihapus

    if (tabel[i].folder) {
        if (k_strcmp(cwd, path) == 0) return E_ISI;   // folder sedang dibuka
        for (int j = 0; j < MAX_ENTRY; j++) {         // folder harus kosong
            if (!tabel[j].ada || j == i) continue;
            char ibu[MAX_PATH];
            induk(tabel[j].path, ibu);
            if (k_strcmp(ibu, path) == 0) return E_ISI;
        }
    } else {
        if (!boleh(i, true)) return E_DITOLAK;
        k_free(tabel[i].isi);               // kembalikan memori ke alokator
    }
    tabel[i].ada = false;
    return OK;
}

static int pindah(const char* path) {
    int i = cari(path);
    if (i < 0) return E_NONE;
    if (!tabel[i].folder) return E_BUKAN_FOLDER;
    salin(cwd, path, k_strlen(path) + 1);
    return OK;
}

// ---------- awal & prompt ----------

// dua file contoh untuk tes hak akses. Baru dibuat saat pertama kali masuk (login / su),
// jadi sebelum itu ls masih kosong.
static void siapkan_file_contoh() {
    if (file_contoh_siap) return;
    file_contoh_siap = true;

    bool lama = user_root;
    user_root = true;                                // dibuat sebagai root
    const char* s1 = "mode=kernel\n";
    buat("/sistem.cfg", false);
    tulis("/sistem.cfg", s1, k_strlen(s1));
    set_izin("/sistem.cfg", true, false);            // user hanya boleh baca

    const char* s2 = "data rahasia\n";
    buat("/rahasia.txt", false);
    tulis("/rahasia.txt", s2, k_strlen(s2));
    set_izin("/rahasia.txt", false, false);          // user tidak boleh apa-apa
    user_root = lama;
}

void init_vfs() {
    for (int i = 0; i < MAX_ENTRY; i++) tabel[i].ada = false;

    // root "/" dibuat manual karena belum punya folder induk
    salin(tabel[0].path, "/", 2);
    tabel[0].ada = true;
    tabel[0].folder = true;
    tabel[0].baca_ok = true;
    tabel[0].tulis_ok = true;
    tabel[0].isi = nullptr;
    cwd[0] = '/';
    cwd[1] = '\0';

    user_root = false;                           // setelah boot, mulai sebagai user biasa
    file_contoh_siap = false;                    // file contoh baru dibuat setelah masuk
}

// "/" ditampilkan sebagai "~". Tanda # = root, $ = user biasa
void vfs_print_prompt() {
    if (user_root) VGADriver::print_colored("root@kernel", VGA_COLOR_LIGHT_RED);   // root = merah
    else VGADriver::print_colored("nyawit@kernel", VGA_COLOR_LIGHT_GREEN);         // user = hijau
    VGADriver::print(":");
    VGADriver::print_colored(k_strcmp(cwd, "/") == 0 ? "~" : cwd, VGA_COLOR_LIGHT_BLUE);
    VGADriver::print(user_root ? "# " : "$ ");
}

// login saat OS baru menyala. Ketik "user" atau "root <sandi>".
bool vfs_login(char* in) {
    char buf[64];
    int len = k_strlen(in);
    if (len > 63) len = 63;
    salin(buf, in, len);
    buf[len] = '\0';

    char* nama = buf;
    while (*nama == ' ') nama++;
    char* sandi = nullptr;
    char* p = nama;
    while (*p != '\0' && *p != ' ') p++;             // nama berhenti di spasi
    if (*p == ' ') {
        *p++ = '\0';
        while (*p == ' ') p++;
        if (*p != '\0') sandi = p;                   // sisanya = sandi
    }

    if (k_strcmp(nama, "user") == 0) {
        user_root = false;
        siapkan_file_contoh();
        VGADriver::println("Login berhasil sebagai user.");
        return true;
    }
    if (k_strcmp(nama, "root") == 0 && sandi != nullptr && k_strcmp(sandi, SANDI_ROOT) == 0) {
        user_root = true;
        siapkan_file_contoh();
        VGADriver::println("Login berhasil sebagai root.");
        return true;
    }
    VGADriver::println("Login gagal. Ketik: user   atau   root <sandi>");
    return false;
}

// ---------- perintah CLI ----------

static void cmd_ls(const char* path) {
    int d = cari(path);
    if (d < 0) { salah(E_NONE); return; }
    if (!tabel[d].folder) { salah(E_BUKAN_FOLDER); return; }

    int jumlah = 0;
    for (int j = 1; j < MAX_ENTRY; j++) {
        if (!tabel[j].ada) continue;
        char ibu[MAX_PATH];
        induk(tabel[j].path, ibu);
        if (k_strcmp(ibu, path) != 0) continue;    // hanya isi folder ini

        int n = k_strlen(tabel[j].path);           // ambil nama terakhir saja
        while (n > 0 && tabel[j].path[n - 1] != '/') n--;
        const char* nama = tabel[j].path + n;
        // warna nama file untuk user biasa: merah = tidak boleh dibaca, kuning = baca saja
        if (tabel[j].folder || user_root) VGADriver::print(nama);
        else if (!tabel[j].baca_ok) VGADriver::print_colored(nama, VGA_COLOR_LIGHT_RED);
        else if (!tabel[j].tulis_ok) VGADriver::print_colored(nama, VGA_COLOR_LIGHT_BROWN);
        else VGADriver::print(nama);
        if (tabel[j].folder) {
            VGADriver::println("/");
        } else {                                   // file: tampilkan izinnya, contoh [rw]
            VGADriver::print("  [");
            VGADriver::print(tabel[j].baca_ok ? "r" : "-");
            VGADriver::print(tabel[j].tulis_ok ? "w" : "-");
            VGADriver::println("]");
        }
        jumlah++;
    }
    if (jumlah == 0) VGADriver::println("(kosong)");
}

// echo teks > file     (tanpa '>' hanya mencetak teks ke layar)
static void cmd_echo(char* s) {
    while (*s == ' ') s++;

    char* file = nullptr;
    for (char* p = s; *p != '\0'; p++) {
        if (*p == '>') { *p = '\0'; file = p + 1; break; }
    }
    int len = k_strlen(s);
    while (len > 0 && s[len - 1] == ' ') s[--len] = '\0';
    if (len >= 2 && s[0] == '"' && s[len - 1] == '"') {   // buang tanda kutip
        s[len - 1] = '\0';
        s++;
        len -= 2;
    }
    if (file == nullptr) { VGADriver::println(s); return; }

    while (*file == ' ') file++;
    char* e = file;
    while (*e != '\0' && *e != ' ') e++;
    *e = '\0';                                            // nama file berhenti di spasi
    char path[64];
    if (*file == '\0' || !buat_path(file, path)) { salah(E_PENUH); return; }

    s[len] = '\n';
    int rc = tulis(path, s, len + 1);
    if (rc != OK) salah(rc);
}

static bool kata(const char* cmd, const char* w) {
    int n = k_strlen(w);
    for (int i = 0; i < n; i++) {
        if (cmd[i] != w[i]) return false;
    }
    return cmd[n] == '\0' || cmd[n] == ' ';
}

bool vfs_handle_command(char* cmd) {
    if (kata(cmd, "echo")) { cmd_echo(cmd + 4); return true; }

    // pecah perintah per spasi: c = perintah, a = argumen pertama, b = sisanya (teks)
    char buf[128];
    int len = k_strlen(cmd);
    if (len > 127) len = 127;
    salin(buf, cmd, len);
    buf[len] = '\0';

    char* c = buf;
    char* a = nullptr;
    char* b = nullptr;
    char* p = buf;
    while (*p != '\0' && *p != ' ') p++;              // lewati nama perintah
    if (*p == ' ') {
        *p++ = '\0';
        while (*p == ' ') p++;
        if (*p != '\0') {
            a = p;
            while (*p != '\0' && *p != ' ') p++;      // lewati argumen pertama
            if (*p == ' ') {
                *p++ = '\0';
                while (*p == ' ') p++;
                if (*p != '\0') b = p;                // sisanya = teks
            }
        }
    }

    char path[64];
    int rc = OK;

    if (k_strcmp(c, "pwd") == 0) {
        VGADriver::println(cwd);
        return true;
    }
    if (k_strcmp(c, "vfstest") == 0) {
        cmd_test_fs();
        return true;
    }
    if (k_strcmp(c, "izintest") == 0) {
        cmd_test_izin();
        return true;
    }
    if (k_strcmp(c, "su") == 0) {
        if (a != nullptr && k_strcmp(a, "user") == 0) {
            user_root = false;
            siapkan_file_contoh();
            VGADriver::println("Sekarang kamu masuk sebagai user.");
        } else if (a != nullptr && k_strcmp(a, "root") == 0) {
            if (b != nullptr && k_strcmp(b, SANDI_ROOT) == 0) {
                user_root = true;
                siapkan_file_contoh();
                VGADriver::println("Sekarang kamu masuk sebagai root.");
            } else {
                VGADriver::println("Sandi salah atau belum diisi. Contoh: su root <sandi>");
            }
        } else {
            VGADriver::println("Pilih user: su user  atau  su root <sandi>");
        }
        return true;
    }
    if (k_strcmp(c, "ls") == 0) {
        if (a == nullptr) cmd_ls(cwd);
        else if (buat_path(a, path)) cmd_ls(path);
        else salah(E_PENUH);
        return true;
    }
    if (k_strcmp(c, "cd") == 0) {
        if (a == nullptr) rc = pindah("/");                       // cd saja = ke root
        else if (k_strcmp(a, "..") == 0) { induk(cwd, path); rc = pindah(path); }
        else if (!buat_path(a, path)) rc = E_PENUH;
        else rc = pindah(path);
    } else if (k_strcmp(c, "mkdir") == 0 || k_strcmp(c, "touch") == 0 ||
               k_strcmp(c, "rm") == 0 || k_strcmp(c, "cat") == 0) {
        if (a == nullptr) {                                       // nama file/folder belum diketik
            VGADriver::print(c[0] == 'm' ? "Nama folder belum diisi. Contoh: " : "Nama file belum diisi. Contoh: ");
            VGADriver::print(c);
            VGADriver::println(c[0] == 'm' ? " tugas" : " catatan.txt");
            return true;
        }
        if (!buat_path(a, path)) { salah(E_PENUH); return true; }
        if (c[0] == 'm') {
            rc = buat(path, true);
        } else if (c[0] == 't') {
            rc = (cari(path) >= 0) ? OK : buat(path, false);      // kalau sudah ada, biarkan
        } else if (c[0] == 'r') {
            rc = hapus(path);
        } else {
            int f = 0;
            rc = baca(path, &f);
            if (rc == OK) {
                if (tabel[f].isi[0] == '\0') VGADriver::println("(file masih kosong, write dulu..)");
                else VGADriver::print(tabel[f].isi);
            }
        }
    } else if (k_strcmp(c, "write") == 0 || k_strcmp(c, "append") == 0) {
        if (a == nullptr || b == nullptr) {
            VGADriver::print("Nama file dan tulisannya harus diisi. Contoh: ");
            VGADriver::print(c);
            VGADriver::println(" catatan.txt halo dunia");
            return true;
        }
        if (!buat_path(a, path)) { salah(E_PENUH); return true; }

        int n = k_strlen(b);
        while (n > 0 && b[n - 1] == ' ') b[--n] = '\0';
        if (n >= 2 && b[0] == '"' && b[n - 1] == '"') {           // buang tanda kutip
            b[n - 1] = '\0';
            b++;
            n -= 2;
        }
        b[n] = '\n';                                              // tiap tulisan diakhiri baris baru
        rc = (c[0] == 'w') ? tulis(path, b, n + 1) : tambah(path, b, n + 1);
    } else {
        return false;                                              // bukan perintah VFS
    }

    if (rc != OK) salah(rc);
    return true;
}

// ---------- tes otomatis (Hasil Tes Fase 4) ----------

static void cek(const char* teks, int rc, int harapan) {
    VGADriver::print_colored(rc == harapan ? " [LULUS] " : " [GAGAL] ",
                             rc == harapan ? VGA_COLOR_LIGHT_GREEN : VGA_COLOR_LIGHT_RED);
    VGADriver::print(teks);
    VGADriver::print(" -> ");
    VGADriver::println(PESAN[rc]);
}

void cmd_test_fs() {
    int f;
    bool lama = user_root;
    user_root = true;                       // tes CRUD dijalankan sebagai root
    VGADriver::print_colored("\n== TES VFS ==\n", VGA_COLOR_LIGHT_CYAN);

    cek("mkdir /uji", buat("/uji", true), OK);
    cek("touch /uji/a.txt", buat("/uji/a.txt", false), OK);
    cek("write /uji/a.txt halo", tulis("/uji/a.txt", "halo\n", 5), OK);
    cek("append /uji/a.txt dunia", tambah("/uji/a.txt", "dunia\n", 6), OK);
    int rc = baca("/uji/a.txt", &f);
    cek("cat /uji/a.txt", rc, OK);
    if (rc == OK) VGADriver::print(tabel[f].isi);
    cek("mkdir /uji (sudah ada)", buat("/uji", true), E_ADA);
    cek("cat /uji (folder)", baca("/uji", &f), E_FOLDER);
    cek("append /nada (tidak ada)", tambah("/nada", "x", 1), E_NONE);
    cek("rm /uji (belum kosong)", hapus("/uji"), E_ISI);
    cek("rm /uji/a.txt", hapus("/uji/a.txt"), OK);
    cek("rm /uji", hapus("/uji"), OK);
    cek("cat /uji/a.txt (sudah dihapus)", baca("/uji/a.txt", &f), E_NONE);
    VGADriver::putchar('\n');
    user_root = lama;
}

// ---------- tes hak akses ----------
// Yang diizinkan harus berhasil (OK), yang tidak diizinkan harus ditolak (Akses ditolak).

static void cmd_test_izin() {
    int f;
    bool lama = user_root;
    VGADriver::print_colored("\n== TES HAK AKSES ==\n", VGA_COLOR_LIGHT_CYAN);

    user_root = true;                                  // siapkan bahan tes sebagai root
    buat("/izin.txt", false);
    tulis("/izin.txt", "data\n", 5);
    set_izin("/izin.txt", true, false);                // izin r: baca saja

    user_root = false;                                 // sekarang jadi user biasa
    cek("user baca (izin r)", baca("/izin.txt", &f), OK);
    cek("user tulis (izin r)", tulis("/izin.txt", "x\n", 2), E_DITOLAK);
    cek("user tambah (izin r)", tambah("/izin.txt", "x\n", 2), E_DITOLAK);
    cek("user hapus (izin r)", hapus("/izin.txt"), E_DITOLAK);

    user_root = true;
    set_izin("/izin.txt", false, false);               // kunci total
    user_root = false;
    cek("user baca (terkunci)", baca("/izin.txt", &f), E_DITOLAK);

    user_root = true;                                  // root boleh semuanya
    cek("root baca (terkunci)", baca("/izin.txt", &f), OK);
    cek("root tulis (terkunci)", tulis("/izin.txt", "ok\n", 3), OK);
    cek("root hapus (terkunci)", hapus("/izin.txt"), OK);

    user_root = lama;
    VGADriver::putchar('\n');
}
