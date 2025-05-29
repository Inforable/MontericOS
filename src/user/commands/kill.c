#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"
#include "header/stdlib/stdio.h"

int cmd_kill(int argc, char** argv) {
    if (argc < 1) {
        fputs("Usage: kill <pid>\n", stderr);
        return 1;
    }
    
    char* pid_str = argv[0];
    
    // Convert string to integer (simple atoi implementation)
    uint32_t pid = 0;
    bool valid_number = true;
    
    // Check if string is empty
    if (pid_str[0] == '\0') {
        fputs("Error: PID cannot be empty\n", stderr);
        return 1;
    }
    
    // Convert string to number
    for (int i = 0; pid_str[i] != '\0'; i++) {
        if (pid_str[i] >= '0' && pid_str[i] <= '9') {
            pid = pid * 10 + (pid_str[i] - '0');
        } else {
            valid_number = false;
            break;
        }
    }
    
    if (!valid_number) {
        fputs("Error: Invalid PID format. PID must be a number\n", stderr);
        return 1;
    }
    
    if (pid == 0) {
        fputs("Error: Cannot kill PID 0 (invalid PID)\n", stderr);
        return 1;
    }
    
    // Terminate the process using SYS_TERMINATE syscall
    int8_t result;
    char pid_name[16];
    syscall(SYS_GET_PROCESS_NAME, pid, (uint32_t)&pid_name, (uint32_t)&result);
    syscall(SYS_TERMINATE, pid, (uint32_t)&result, 0);

    if (result == 0) {
        set_text_color(stdout, BIOS_WHITE);
        fputs("Process ", stdout);
        fputs(pid_name, stdout);
        fputs(" terminated successfully\n", stdout); 
        return 0;
    } else {
        fputs("Error: Failed to terminate process ", stderr);
        fputs(pid_name, stderr);
        fputs(" (PID not found or access denied)\n", stderr);
        return 1;
    }
}