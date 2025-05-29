#ifndef __SYSCALL_H__
#define __SYSCALL_H__

#include <stdint.h>

#define ROOT_INODE 2
#define MAX_LINE_LENGTH 256
#define DISK_SIZE 4096

// System Call Definition
#define SYS_READ 0                // Read File
#define SYS_READ_DIR 1            // Read Directory
#define SYS_WRITE 2               // Write
#define SYS_DELETE 3              // Delete
#define SYS_GET_KEYBOARD 4        // Get Keyboard Input
#define SYS_PUTCHAR 5             // Putchar
#define SYS_PUTSTRING 6           // Putstring
#define SYS_ACTIVATE_KEYBOARD 7   // Activate Keyboard
#define SYS_DEACTIVATE_KEYBOARD 8 // Deactivate Keyboard
#define SYS_GET_ENTRY_NAME 9      // Get Entry Name
#define SYS_CLS 10                // Clear Screen
#define SYS_GET_DIR_ENTRY 11      // Get Directory Entry
#define SYS_LIST_DIR 12           // List Directory
#define SYS_EXIT 60               // Exit Process (PASTIN SAMA KAYAK crt0.s!!)
#define SYS_CREATE 61             // Create Process
#define SYS_TERMINATE 62          // Terminate Process Based on PID
#define SYS_SHOW 63               // Show Process Information
#define SYS_GET_TIME 64
#define SYS_GET_DATE 65
#define SYS_GET_PROCESS_NAME 66 // Get Process Name by PID
#define SYS_SHOW_COCK 69
#define SYS_SPEAKER_PLAY 70 // Play Speaker Tone
#define SYS_SPEAKER_STOP 71 // Stop Speaker
#define SYS_SPEAKER_BEEP 72 // Speaker Beep

/*!! JANGAN LUPA SAMAIN JUGA DI INTERRUPT.H !!*/

struct ShellState
{
    char hostname[16];    // "montericOS@2025"
    char colon[2];        // ":"
    char shell[3];        // "$ "
    uint8_t hostname_len; // Length of hostname
    uint8_t colon_len;    // Length of colon
    uint8_t shell_len;    // Length of shell prompt

    char prompt_val[MAX_LINE_LENGTH]; // Buffer for command input
    int prompt_size;                  // Current length of command input

    uint32_t current_dir_inode; // Current directory inode
    char path_to_print[256];    // Current path string
};

extern struct ShellState state;

static inline void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx)
{
    __asm__ volatile("mov %0, %%ebx" : /* <Empty> */ : "r"(ebx));
    __asm__ volatile("mov %0, %%ecx" : /* <Empty> */ : "r"(ecx));
    __asm__ volatile("mov %0, %%edx" : /* <Empty> */ : "r"(edx));
    __asm__ volatile("mov %0, %%eax" : /* <Empty> */ : "r"(eax));
    __asm__ volatile("int $0x30");
}

#endif // __SYSCALL_H__