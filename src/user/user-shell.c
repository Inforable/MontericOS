#include <stdint.h>
#include <stdbool.h>
#include "header/stdlib/stdio.h"
#include "header/stdlib/string.h"
#include "header/user/command.h"
#include "header/user/syscall.h"

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
    __asm__ volatile("mov %0, %%ebx" : /* <Empty> */ : "r"(ebx));
    __asm__ volatile("mov %0, %%ecx" : /* <Empty> */ : "r"(ecx));
    __asm__ volatile("mov %0, %%edx" : /* <Empty> */ : "r"(edx));
    __asm__ volatile("mov %0, %%eax" : /* <Empty> */ : "r"(eax));
    __asm__ volatile("int $0x30");
}

int main(void) {
    char prompt[] = "montericOS@2025";
    char prompt2[] = "$ ";
    const int prompt_len = sizeof(prompt) - 1;
    const int prompt2_len = sizeof(prompt2) - 1;
    
    syscall(6, (uint32_t)prompt, prompt_len, BIOS_LIGHT_MAGENTA);
    syscall(6, (uint32_t)prompt2, prompt2_len, BIOS_LIGHT_GREEN);
    
    char cmd_line[MAX_LINE_LENGTH] = {0};
    int cmd_length = 0;

    syscall(7, 0, 0, 0);

    while (true) {
        char c;
        syscall(4, (uint32_t)&c, 1, 0);
        
        if (c == '\n') {
            cmd_line[cmd_length] = '\0';

            syscall(5, (uint32_t)'\n', BIOS_WHITE, 0);
            if (strcmp(cmd_line, "exit") == 0) {
                syscall(6, (uint32_t)"Exiting...\n", 12, BIOS_WHITE);
                cmd_length = 0;
                break;
            }
            syscall(6, (uint32_t)cmd_line, cmd_length, BIOS_WHITE);
            cmd_length = 0;
            syscall(5, (uint32_t)'\n', BIOS_WHITE, 0);

            syscall(6, (uint32_t)prompt, prompt_len, BIOS_LIGHT_MAGENTA);

            syscall(6, (uint32_t)prompt2, prompt2_len, BIOS_LIGHT_GREEN);
        } else if (c == '\b') {
            if (cmd_length > 0) {
                cmd_length--;
                char bs_seq[] = "\b \b";
                syscall(6, (uint32_t)bs_seq, 3, BIOS_WHITE);
            }
        } else if (c != 0) {
            syscall(6, (uint32_t)&c, 1, BIOS_WHITE);
            
            if (cmd_length < MAX_LINE_LENGTH - 1) {
                cmd_line[cmd_length++] = c;
            }
        }
    }
    
    return 0;
}