#ifndef __SYSCALL_H__
#define __SYSCALL_H__

#include <stdint.h>

// Move eax, ebx, ecx, edx, and user stack pointer to CPU register
void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

#endif // __SYSCALL_H__