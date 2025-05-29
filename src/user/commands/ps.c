#include "header/process/process.h"
#include "header/stdlib/string.h"
#include "header/user/command.h"

char* getStateString(enum PROCESS_STATE state) {
    switch (state) {
        case Inactive: return "Inactive";
        case Active: return "Active";
        case Waiting: return "Waiting";
        default: return "Unknown";
    }
}

void pid_to_str(int pid, char *buffer) {
    // Handle simple case for PS command
    if (pid < 0 || pid > 99) {
        strcpy(buffer, "??");
        return;
    }
    
    // Format as 2 digits
    buffer[0] = '0' + (pid / 10);
    buffer[1] = '0' + (pid % 10);
    buffer[2] = '\0';
}

// Convert integer to string
void int_to_str(int value, char *buffer) {
    // Handle 0 specially
    if (value == 0) {
        buffer[0] = '0';
        buffer[1] = '\0';
        return;
    }
    
    // Handle negative numbers
    int is_negative = 0;
    if (value < 0) {
        is_negative = 1;
        value = -value;  // Make positive
    }
    
    // Find end position by converting digits
    int i = 0;
    while (value > 0) {
        buffer[i++] = '0' + (value % 10);
        value /= 10;
    }
    
    // Add negative sign if needed
    if (is_negative) {
        buffer[i++] = '-';
    }
    
    // Null terminate
    buffer[i] = '\0';
    
    // Reverse the string in place
    int start = 0;
    int end = i - 1;
    while (start < end) {
        char temp = buffer[start];
        buffer[start] = buffer[end];
        buffer[end] = temp;
        start++;
        end--;
    }
}

int cmd_ps(int argc, char **argv) {
    
    if (argc > 0)
    {
        char error_msg[13] = "Usage: ps\n";
        fputs(error_msg, stderr);
        return 1;
    }
    (void)argv;

    struct ProcessInfo info_buffer[PROCESS_COUNT_MAX];
    uint32_t actual_count = 0;

    // Get process information
    int32_t result = PROCESS_COUNT_MAX;
    syscall(SYS_SHOW, (uint32_t)info_buffer, (uint32_t)&result, (uint32_t)&actual_count);
    
    if (result != 0) {
        fputs("Error retrieving process information\n", stderr);
        return 1;
    }

    set_text_color(stdout, BIOS_WHITE);
    fputs("PID   Name       State     Exit Code  Memory Usage\n", stdout);
    fputs("-----------------------------------------------\n", stdout);

    // Print each process info
    for (uint32_t i = 0; i < actual_count; i++) {
        char pid_str[3]; // 2 digits + null terminator
        pid_to_str(info_buffer[i].pid, pid_str);

        fputs(pid_str, stdout);
        fputs("   ", stdout);
        fputs(info_buffer[i].process_name, stdout);
        fputs("   ", stdout);
        fputs(getStateString(info_buffer[i].state), stdout);
        fputs("   ", stdout);
        
        char exit_code_str[12]; // Can handle 32-bit integers
        int_to_str(info_buffer[i].exit_code, exit_code_str);
        fputs(exit_code_str, stdout);
        
        fputs("   ", stdout);
        char memory_usage_str[12];
        int_to_str(info_buffer[i].memory_usage, memory_usage_str);
        fputs(memory_usage_str, stdout);

        fputs("\n", stdout);
    }

    return 0;
}