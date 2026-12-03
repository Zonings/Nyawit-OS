#ifndef VFS_HPP
#define VFS_HPP

#include "../kernel/kernel.hpp"

// #7 Virtual File System sederhana
// File dan folder disimpan di RAM. Isi file diambil dengan k_malloc().

void init_vfs();
bool vfs_handle_command(char* cmd);   // true kalau perintah milik VFS
void vfs_print_prompt();
void cmd_test_fs();

#endif

