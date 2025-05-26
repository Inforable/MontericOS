#include "header/user/command.h"
#include "header/stdlib/string.h"

int cmd_help(int argc, char **argv) {
    set_text_color(stdout, BIOS_WHITE);
    if (argc == 1) {
        struct command *cmd = commands;
        while (cmd->name != NULL) {
            if (strcmp(cmd->name, argv[0]) == 0) {
                fputs("Command: ", stdout);
                fputs(cmd->name, stdout);
                fputs("\n", stdout);
                
                fputs("Description: ", stdout);
                fputs(cmd->description, stdout);
                fputs("\n", stdout);
                
                fputs("Usage: ", stdout);
                fputs(cmd->usage, stdout);
                fputs("\n", stdout);
                return 0;
            }
            cmd++;
        }
        set_text_color(stderr, BIOS_RED);
        fputs("help: unknown command '", stderr);
        fputs(argv[0], stderr);
        fputs("'\n", stderr);
        return 1;
    }
    
    // Show all commands
    fputs("Available commands:\n\n", stdout);
    
    struct command *cmd = commands;
    while (cmd->name != NULL) {
        // Display command with basic formatting
        fputs("  ", stdout);
        fputs(cmd->name, stdout);
        
        // Add spacing based on name length
        int spaces = 10 - strlen(cmd->name);
        if (spaces < 2) spaces = 2;
        
        // Output padding spaces
        for (int i = 0; i < spaces; i++) {
            fputs(" ", stdout);
        }
        
        fputs(cmd->description, stdout);
        fputs("\n", stdout);
        cmd++;
    }
    
    fputs("\nUse 'help <command>' for more information on a specific command.\n", stdout);
    return 0;
}