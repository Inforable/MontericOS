#ifndef __SYSCALL_H__
#define __SYSCALL_H__

#include <stdint.h>

#define ROOT_INODE 2
#define MAX_LINE_LENGTH 256
#define DISK_SIZE 4096

struct ShellState {
    char hostname[16];        // "montericOS@2025"
    char colon[2];            // ":"
    char shell[3];            // "$ "
    uint8_t hostname_len;     // Length of hostname
    uint8_t colon_len;        // Length of colon
    uint8_t shell_len;        // Length of shell prompt
    
    char prompt_val[MAX_LINE_LENGTH];  // Buffer for command input
    int prompt_size;                   // Current length of command input

    uint32_t current_dir_inode;        // Current directory inode
    char path_to_print[256];           // Current path string
};

extern struct ShellState state;

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx);

#endif // __SYSCALL_H__