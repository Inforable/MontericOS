#include "header/user/command.h"
#include "header/user/syscall.h"

struct command commands[] = {
    {"cd", cmd_cd, "Change current working directory", "cd <directory>"},
    {"ls", cmd_ls, "List entries in current directory", "ls [-a] [directory]"},
    {"mkdir", cmd_mkdir, "Create a new directory", "mkdir <directory_name>"},
    {"cat", cmd_cat, "Display file content", "cat <file_name>"},
    {"find", cmd_find, "Search for files/directories by name", "find <name>"},
    {"rm", cmd_rm, "Remove a file or directory", "rm <file_name>"},
    // {"mv", cmd_mv, "Move or rename files/directories", "mv <source> <destination>"},
    {"clear", cmd_clear, "Clear the console screen", "clear"},
    {"cp", cmd_cp, "Copy files or folders", "cp [-i/r/v] <source> <dest>"},
    {"exec", cmd_exec, "Execute a program from filesystem", "exec <program_name>"},
    {"kill", cmd_kill, "Terminate process by PID", "kill <pid>"},
    {"help", cmd_help, "Display help information for commands", "help [command_name]"},
    {NULL, NULL, NULL, NULL}
};

/**
 * @brief Normalizes file paths by handling multiple slashes and trailing slashes
 * @param path Path to normalize
 * @return Pointer to the normalized path (same buffer as input)
 */
char* normalize_path(char* path) {
    if (!path || !*path) return path;
    
    // Handle multiple consecutive slashes
    char* read = path;
    char* write = path;
    bool last_was_slash = false;
    
    while (*read) {
        if (*read == '/') {
            if (!last_was_slash) {
                *write++ = *read;
            }
            last_was_slash = true;
        } else {
            *write++ = *read;
            last_was_slash = false;
        }
        read++;
    }
    
    // Null-terminate the string
    *write = '\0';
    
    // Remove trailing slash, but keep "/" as is
    size_t len = strlen(path);
    if (len > 1 && path[len-1] == '/') {
        path[len-1] = '\0';
    }
    
    return path;
}

// Basic command processor
// Command processor function to process built-in commands like cd
void process_command(char cmd_line[]) {
    // Parse the command into arguments (simple space-separated argument parser)
    char *argv[MAX_ARGS];
    int argc = 0;
    char *token = strtok(cmd_line, " ");
    
    while (token != NULL) {
        argv[argc++] = token;
        token = strtok(NULL, " ");
    }

    if (argc == 0) return;
    
    // Find and execute the command
    struct command *cmd = commands;
    while (cmd->name != NULL) {
        if (strcmp(cmd->name, argv[0]) == 0) {
            // Command found, execute it
            cmd->func(argc - 1, &argv[1]);
            return;
        }
        cmd++;
    }
    
    // Command not found
    set_text_color(stdout, BIOS_WHITE);
    fputs("Unknown command: ", stdout);
    fputs(argv[0], stdout);
    fputs("\nType 'help' for a list of commands.\n", stdout);
}