#include "header/user/command.h"
#include "header/user/syscall.h"

// Actual definitions
uint32_t current_dir_inode = 2;  // Start at root
char current_path[256] = "/";    // Start at root path

// File system operations using syscalls
int user_read_file(struct EXT2DriverRequest *req) {
    int8_t result;
    syscall(0, (uint32_t)req, (uint32_t)&result, 0);
    return result;
}

int user_read_directory(struct EXT2DriverRequest *req) {
    int8_t result;
    syscall(1, (uint32_t)req, (uint32_t)&result, 0);
    return result;
}

int user_write_file(struct EXT2DriverRequest *req) {
    int8_t result;
    syscall(2, (uint32_t)req, (uint32_t)&result, 0);
    return result;
}

int user_delete_file(struct EXT2DriverRequest *req) {
    int8_t result;
    syscall(3, (uint32_t)req, (uint32_t)&result, 0);
    return result;
}

// Command line parsing function
void parse_line(char* line, char** argv, int* argc) {
    *argc = 0;
    char* token = line;
    bool in_token = false;
    
    for (int i = 0; line[i] != '\0'; i++) {
        if (line[i] == ' ' || line[i] == '\t') {
            if (in_token) {
                line[i] = '\0';  // Terminate token
                in_token = false;
            }
        } else {
            if (!in_token) {
                token = &line[i];
                argv[*argc] = token;
                (*argc)++;
                in_token = true;
                
                if (*argc >= MAX_ARGS) {
                    break;
                }
            }
        }
    }
}

// Input line reading function
void get_line(char* buffer, int max_length) {
    int i = 0;
    char c;
    
    syscall(7, 0, 0, 0); // Activate keyboard input
    
    while (i < max_length - 1) {
        // Get keyboard input
        syscall(4, (uint32_t)&c, 1, 0);
        
        // Check for Enter key
        if (c == '\r' || c == '\n') {
            fputs("\n", stdout);
            break;
        }
        
        // Check for backspace
        if (c == '\b' || c == 127) {
            if (i > 0) {
                i--;
                fputs("\b \b", stdout);
            }
            continue;
        }
        
        // Add regular character to buffer
        buffer[i++] = c;
        
        // Echo the character
        char echo[2] = {c, '\0'};
        fputs(echo, stdout);
    }
    
    buffer[i] = '\0';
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

    // Check if the command is "cd" and call cmd_cd
    if (argc > 0 && strcmp(argv[0], "cd") == 0) {
        // Process the cd command
        if (cmd_cd(argc - 1, &argv[1]) != 0) {
            char error_msg[28] = "Failed to change directory\n";
            fputs(error_msg, stderr);
        }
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