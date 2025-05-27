#include "header/user/command.h"
#include "header/user/syscall.h"

struct command commands[] = {
    {"cd", cmd_cd, "Change current working directory", "cd <directory>"},
    {"ls", cmd_ls, "List entries in current directory", "ls [-a] [directory]"},
    {"mkdir", cmd_mkdir, "Create a new directory", "mkdir <directory_name>"},
    {"cat", cmd_cat, "Display file content", "cat <file_name>"},
    {"find", cmd_find, "Search for files/directories by name", "find <name>"},
    {"mv", cmd_mv, "Move or rename files/directories", "mv <source> <destination>"},
    {"clear", cmd_clear, "Clear the console screen", "clear"},
    {"help", cmd_help, "Display help information for commands", "help [command_name]"},
    {NULL, NULL, NULL, NULL}
};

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