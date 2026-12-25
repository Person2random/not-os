#ifndef SYSCALLS_H
#define SYSCALLS_H
#include "idt/idt.h"
void handle_syscall(struct interrupt_frame *frame);

#include <stdint.h>

// Syscall 1: Exit current thread
static inline __attribute__((noreturn)) void sys_exit(void) {
    uint64_t syscall_num = 1;

    asm volatile (
        "int $0x80"
        : "+a" (syscall_num)
        :
        : "r10", "r11", "memory"
    );

    // Prevent compiler warning for noreturn in case int 0x80 ever returns
    for (;;) {
        asm volatile ("pause");
    }
}

// Syscall 2: Read 1 byte from fd into *out_ch
// Returns status from read_c (>= 0 on success, < 0 on error)
static inline int64_t sys_read(uint64_t fd, char *out_ch) {
    uint64_t syscall_num = 2;
    register int64_t status asm("r10");
    register uint64_t ch asm("r11");

    asm volatile (
        "int $0x80"
        : "+a" (syscall_num),   // rax = 2
          "=r" (status),        // r10 = status
          "=r" (ch)             // r11 = byte read
        : "D" (fd)              // rdi = arg1 (fd)
        : "memory"
    );

    if (status >= 0 && out_ch != 0) {
        *out_ch = (char)ch;
    }

    return status;
}

// Syscall 3: Write 1 byte (ch) to fd
// Returns status from write_c (>= 0 on success, < 0 on error)
static inline int64_t sys_write(uint64_t fd, char ch) {
    uint64_t syscall_num = 3;
    uint64_t c = (uint8_t)ch;
    register int64_t status asm("r10");

    asm volatile (
        "int $0x80"
        : "+a" (syscall_num),   // rax = 3
          "=r" (status)         // r10 = status
        : "D" (fd),             // rdi = arg1 (fd)
          "S" (c)               // rsi = arg2 (ch)
        : "r11", "memory"
    );

    return status;
}


#endif
