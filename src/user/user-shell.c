#include <stdint.h>
#include <stdbool.h>
#include "header/stdlib/stdio.h"
#include "header/stdlib/string.h"
#include "header/user/command.h"
#include "header/user/syscall.h"

struct CMOSTime;

struct CMOSDate;


// Global shell state
struct ShellState state = {
    .hostname = "montericOS@2025",
    .colon = ":",
    .shell = "$ ",
    .hostname_len = 15, // Length of "montericOS@2025"
    .colon_len = 1,     // Length of ":"
    .shell_len = 2,     // Length of "$ "
    .prompt_size = 0,
    .current_dir_inode = ROOT_INODE, // Root inode is 2
    .path_to_print = "/"             // Start at root directory
};

void syscall(uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx)
{
    __asm__ volatile("mov %0, %%ebx" : /* <Empty> */ : "r"(ebx));
    __asm__ volatile("mov %0, %%ecx" : /* <Empty> */ : "r"(ecx));
    __asm__ volatile("mov %0, %%edx" : /* <Empty> */ : "r"(edx));
    __asm__ volatile("mov %0, %%eax" : /* <Empty> */ : "r"(eax));
    __asm__ volatile("int $0x30");
}

// Helper function to display prompt using fields from state
void display_prompt(void)
{
    syscall(SYS_PUTSTRING, (uint32_t)state.hostname, state.hostname_len, BIOS_LIGHT_MAGENTA);
    syscall(SYS_PUTSTRING, (uint32_t)state.colon, state.colon_len, BIOS_LIGHT_GREEN);
    syscall(SYS_PUTSTRING, (uint32_t)state.path_to_print, strlen(state.path_to_print), BIOS_LIGHT_CYAN);
    syscall(SYS_PUTSTRING, (uint32_t)state.shell, state.shell_len, BIOS_LIGHT_GREEN);
}

// Helper function to clear command buffer
void clear_command(void)
{
    state.prompt_size = 0;
    memset(state.prompt_val, 0, MAX_LINE_LENGTH);
}

void exit(int status)
{
    syscall(SYS_EXIT, status, 0, 0);
    while (1)
        ; // Safety loop (seharusnya tidak pernah tercapai)
}

/**
 * Create new process from executable file
 * @param name Process name
 * @param name_len Length of process name
 * @param executable_buf Buffer containing executable
 * @param buf_size Size of executable buffer
 * @return Process creation result code
 */
int32_t create_process(char *name, void *executable_buf, uint32_t buf_size)
{
    static struct EXT2DriverRequest request;
    request.name = name;
    request.name_len = strlen(name);
    request.buf = executable_buf;
    request.buffer_size = buf_size;

    int8_t result;
    syscall(SYS_CREATE, (uint32_t)&request, (uint32_t)&result, 0);
    return (int32_t)result;
}

/**
 * Terminate process by PID
 * @param pid Process ID to terminate
 * @return 0 if success, -1 if failed
 */
int32_t terminate_process(uint32_t pid)
{
    int8_t result;
    syscall(SYS_TERMINATE, (uint32_t)&pid, (uint32_t)&result, 0);
    return (int32_t)result;
}

// /**
//  * Get process information
//  * @param info_buffer Buffer to store process info
//  * @param max_count Maximum processes to retrieve
//  * @param actual_count Actual count retrieved
//  * @return 0 if success, negative if failed
//  */
// int32_t get_process_info(struct ProcessInfo *info_buffer, uint32_t max_count, uint32_t *actual_count)
// {   
//     int8_t result;
//     syscall(SYS_SHOW, (uint32_t)info_buffer, (uint32_t)&result, 0);
//     return result;
// }

int main(void)
{
    // Display initial prompt
    display_prompt();

    // Enable keyboard input
    syscall(SYS_ACTIVATE_KEYBOARD, 0, 0, 0);

    while (true)
    {
        char c;
        syscall(SYS_GET_KEYBOARD, (uint32_t)&c, 1, 0);

        if (c == '\n')
        {
            // Terminate command string
            state.prompt_val[state.prompt_size] = '\0';

            // Process the command
            syscall(SYS_PUTCHAR, (uint32_t)'\n', BIOS_WHITE, 0);
            process_command(state.prompt_val);

            // Reset for next command
            clear_command();

            // Show prompt again
            display_prompt();
        }
        else if (c == '\b')
        {
            // Handle backspace
            if (state.prompt_size > 0)
            {
                state.prompt_size--;
                char bs_seq[] = "\b \b";
                syscall(SYS_PUTSTRING, (uint32_t)bs_seq, 3, BIOS_WHITE);
            }
        }
        else if (c != 0)
        {
            // Echo character and add to buffer
            syscall(SYS_PUTSTRING, (uint32_t)&c, 1, BIOS_WHITE);

            if (state.prompt_size < MAX_LINE_LENGTH - 1)
            {
                state.prompt_val[state.prompt_size++] = c;
            }
        }
    }

    return 0;
}