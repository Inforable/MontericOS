#include "header/user/command.h"
#include "header/user/syscall.h"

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

    // Check if the command is "cd" and call cmd_cd
    // if (argc > 0 && strcmp(argv[0], "cd") == 0) {
    //     // Process the cd command
    //     if (cmd_cd(argc - 1, &argv[1]) != 0) {
    //         char error_msg[28] = "Failed to change directory\n";
    //         fputs(error_msg, stderr);
    //     }
    // }
    //else 
    if (argc > 0 && strcmp(argv[0], "ls") == 0) {
        if (cmd_ls(argc - 1, &argv[1]) != 0) {
            char error_msg[28] = "Failed to list directory\n";
            fputs(error_msg, stderr);
        }
    }
    else if (argc > 0 && strcmp(argv[0], "clear") == 0) {
        cmd_clear(argc - 1, &argv[1]);
    }
    else if (argc > 0 && strcmp(argv[0], "mkdir") == 0) {
        // Process the cd command
        if (cmd_mkdir(argc - 1, &argv[1]) != 0) {
            char error_msg[26] = "Failed to make directory\n";
            fputs(error_msg, stderr);
        }
    }

    else if (argc > 0 && strcmp(argv[0], "cat") == 0) {
        // Process the cat command
        if (cmd_cat(argc - 1, &argv[1]) != 0) {
            char error_msg[31] = "Failed to display file content\n";
            fputs(error_msg, stderr);
        }
    }

    else {
        // Default echo for unrecognized commands
        char echo[] = "Command: ";
        fputs(echo, stdout);
        fputs(cmd_line, stdout);
        fputs("\n", stdout);
    }
}