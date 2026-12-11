// RUN: %vgcc -DTEST=1 %s -o %t.ll && %vgopt %t.ll -o %t.vg.ll && %vglink
// %t.vg.ll -o %t && not --crash %t RUN: %vgcc -DTEST=2 %s -o %t.ll && %vgopt
// %t.ll -o %t.vg.ll && %vglink %t.vg.ll -o %t && %t RUN: %vgcc -DTEST=3 %s -o
// %t.ll && %vgopt %t.ll -o %t.vg.ll && %vglink %t.vg.ll -o %t && %t RUN: %vgcc
// -DTEST=4 %s -o %t.ll && %vgopt %t.ll -o %t.vg.ll && %vglink %t.vg.ll -o %t &&
// %t RUN: %vgcc -DTEST=5 %s -o %t.ll && %vgopt %t.ll -o %t.vg.ll && %vglink
// %t.vg.ll -o %t && %t RUN: %vgcc -DTEST=6 %s -o %t.ll && %vgopt %t.ll -o
// %t.vg.ll && %vglink %t.vg.ll -o %t && %t RUN: %vgcc -DTEST=7 %s -o %t.ll &&
// %vgopt %t.ll -o %t.vg.ll && %vglink %t.vg.ll -o %t && not --crash %t RUN:
// %vgcc -DTEST=8 %s -o %t.ll && %vgopt %t.ll -o %t.vg.ll && %vglink %t.vg.ll -o
// %t && %t RUN: %vgcc -DTEST=9 %s -o %t.ll && %vgopt %t.ll -o %t.vg.ll &&
// %vglink %t.vg.ll -o %t && %t

/*
 * Usage
 *  Run and verify all tests:
 *  	build/bin/llvm-lit -a tests/t2.c
 *  Run a single test:
 *  	scripts/vg.sh -o0 -t1
 *  Other options:
 *    clang -std=c2y -O0 -Xclang -disable-O0-optnone -DTEST=1
 * -fno-stack-protector -S -emit-llvm tests/t2.c -o t2.ll clang -std=c2y -O1
 * -DTEST=1 -fno-stack-protector -S -emit-llvm tests/t2.c -o t2.ll
 *
 *
 * Known Limitations
 * These tests do NOT result in a failure/overflow detection.
 * test5() - overflow thru a lib call
 * test6() - overflow thru a ptr alias
 * test8() - overflow inside a struct
 * test9() - overflow past a canary
 *
 */

#include <stdio.h>
#include <time.h>

// Keeps each test in its own stack frame at -O1 and above.
// Build with -DNOINLINE= to turn this off.
#ifndef NOINLINE
#define NOINLINE __attribute__((noinline))
#endif

// For performance measurements
#ifndef ITERS
#define ITERS 1000000
#endif

#ifndef TEST
#error "Select a test with -DTEST=<n>, e.g. clang -DTEST=1 t2.c"
#endif

#if TEST < 1 || TEST > 13
#error "TEST must be between 1 and 13"
#endif

#if TEST == 1
// Classic overflow
// - Last byte of buf2 overflows to buf1
// - Expected output: exit 134 (VarGuard catches it)
NOINLINE void test1(void) {
  char buf1[8];
  char buf2[8];
  for (int i = 0; i <= sizeof(buf1); i++) {
    buf1[i] = 'A';
  }
  char c = buf2[0];
}
#endif

#if TEST == 2
// No overflow
// - Expected output: exit 0
NOINLINE void test2(void) {
  char buf1[8];
  char buf2[8];
  for (int i = 0; i < sizeof(buf2); i++) {
    buf2[i] = 'A';
  }
  char c = buf2[0];
}
#endif

#if TEST == 3
// Harmless overflow into padding
// - Writes beyond buf2 BUT doesn't overflow into buf1,
//   writes into padding instead
// - 5-byte array in 8-byte alignment -> 3 bytes of padding
// - Direct out-of-bounds write (the compiler sees the bug)
// - Expected output: exit 0
NOINLINE void test3(void) {
  char buf1[8];
  char buf2[5];
  buf2[5] = 'A';
}
#endif

#if TEST == 4
// Reverse overflow
// - Writes beyond buf2 but overflows off the other end,
//   not touching buf1
// - Direct out-of-bounds write (the compiler sees the bug)
// - Expected output: exit 0
NOINLINE void test4(void) {
  char buf1[8];
  char buf2[8];
  buf2[-1] = 'A';
}
#endif

#if TEST == 5
// Overflow through a library call - memset
// - memset writes one byte past the end of buf2 (the
//   compiler sees the bug)
// - The out-of-bounds write happens inside memset, not as a
//   store in this function
// - Expected output: exit 0 (known limitation)
NOINLINE void test5(void) {
  char buf1[8];
  char buf2[8];
  memset(buf2, 'A', sizeof(buf2) + 1);
}
#endif

#if TEST == 6
// Overflow through a pointer alias
// - Same bug as test1, but writes go through a pointer to
//   buf2 instead of indexing buf2 directly
// - Expected output: exit 0 (known limitation)
NOINLINE void test6(void) {
  char buf1[8];
  char buf2[8];
  char *p = buf2;
  for (int i = 0; i <= sizeof(buf2); i++) {
    p[i] = 'A';
  }
}
#endif

#if TEST == 7
// Integer array overflow
// - Same as test1, but with an int array
// - Expected output: exit 134
NOINLINE void test7(void) {
  int buf1[4];
  int buf2[4];
  for (int i = 0; i <= 4; i++) {
    buf2[i] = 'A';
  }
}
#endif

#if TEST == 8
// Overflow inside a struct
// - Write to coursename field overflows into id field
//   inside the same struct (the compiler sees the bug)
// - Expected output: exit 0 (known limitation)
NOINLINE void test8(void) {
  struct {
    char coursename[8];
    int id;
  } s;
  s.coursename[8] = 'A';
}
#endif

#if TEST == 9
// Overflow past a canary
// - buf2 (8 bytes) + its canary (8 bytes) = 16 bytes, so
//   buf2[16] lands in buf1, past the canary
// - Direct write (the compiler sees the bug)
// - Expected output: exit 0 (known limitation)
NOINLINE void test9(void) {
  char buf1[8];
  char buf2[8];
  buf2[16] = 'A';
}
#endif

#if TEST == 10
// Classic overflow, but read the other buffer
// - Last byte of buf2 overflows to buf1,
//   but only buf1 is read (no overflow detected)
// - Expected output: exit 0
NOINLINE void test10(void) {
  char buf1[8];
  char buf2[8];
  for (int i = 0; i <= sizeof(buf1); i++) {
    buf1[i] = 'A';
  }
  char c = buf1[0];
}
#endif

#if TEST == 11
// No overflow, but read the other buffer
// - Expected output: exit 0
NOINLINE void test11(void) {
  char buf1[8];
  char buf2[8];
  for (int i = 0; i < sizeof(buf2); i++) {
    buf2[i] = 'A';
  }
  char c = buf1[0];
}
#endif

#if TEST == 12
// One write, many reads
// - Expected behaviour: ONE check inserted
//   at the first read
// - Expected output: exit 0
NOINLINE void test12(void) {
  char buf1[8];
  char buf2[8];
  for (int i = 0; i < sizeof(buf1); i++) {
    buf1[i] = 'A';
  }
  char x = buf2[0];
  char y = buf2[1];
  char z = buf2[2];
}
#endif

#if TEST == 13
// Write, many reads; write, many reads
// - Expected behaviour: TWO checks inserted
//   one before each read that occcurs after
//   a dangerous write
NOINLINE void test13(void) {
  char buf1[8];
  char buf2[8];
  for (int i = 0; i < sizeof(buf1); i++) {
    buf1[i] = 'A';
  }
  char x = buf2[0];
  char y = buf2[1];
  char z = buf2[2];

  for (int i = 0; i < sizeof(buf1); i++) {
    buf1[i] = 'A';
  }
  char u = buf2[0];
  char v = buf2[1];
  char w = buf2[2];
}
#endif

#define CAT(a, b) a##b
#define XCAT(a, b) CAT(a, b)

int main(void) {
  // clock_t start = clock();

  for (int i = 0; i < ITERS; i++) {
    XCAT(test, TEST)(); // expands to testN() when built with -DTEST=N
  }

  // clock_t end = clock();
  // double ms = (end - start) * 1000.0 / CLOCKS_PER_SEC;
  // printf("test%d: %d calls, %.3f ms\n", TEST, ITERS, ms);
}
