#ifndef DEADLOCK_HPP
#define DEADLOCK_HPP

#include <stdint.h>
#include <stddef.h>
#include "sync.hpp"

// Dua thread mengunci mutexA & mutexB dengan urutan terbalik -> circular wait
void test_deadlock_demo();

// Pencegahan deadlock dengan lock ordering: keduanya mengunci mutexA lalu mutexB
void test_deadlock_fix();

#endif