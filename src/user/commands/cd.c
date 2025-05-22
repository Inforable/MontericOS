#include "header/user/command.h"
#include "header/user/syscall.h"

int cmd_cd(int argc, char **argv) {
    if (argc > 1) {
        set_text_color(stderr, BIOS_RED);
        fputs("cd: usage: cd <directory>\n", stderr);
        return 1;
    }
    if (strcmp(argv[0], ".") == 0 || argc == 0) {
        state.current_dir_inode = ROOT_INODE; // Root directory
        strcpy(state.path_to_print, "/");
        return 0;
    }

    if (strcmp(argv[0], "..") == 0) {
        if (state.current_dir_inode == ROOT_INODE) {
            return 0; // Already at root
        }

        struct BlockBuffer buf;
        struct EXT2DriverRequest req = {
            .buf            = &buf,
            .buffer_size    = sizeof(buf),
            .parent_inode   = state.current_dir_inode,
            .name           = ".",
            .name_len       = 1,
        };

        // Replace direct call with syscall
        int8_t result;
        syscall(1, (uint32_t)&req, (uint32_t)&result, 0);
        
        if (result != 0) {
            set_text_color(stderr, BIOS_RED);
            fputs("Error reading state.current directory\n", stderr);
            return 1;
        }

        // Find .. entry using filesystem buffer operations
        uint32_t offset = 0;
        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry* entry = (struct EXT2DirectoryEntry*)((uint8_t*)buf.buf + offset);
            char* entry_name = (char*)((uint8_t*)entry + sizeof(struct EXT2DirectoryEntry));

            if (entry->name_len == 2 && entry_name[0] == '.' && entry_name[1] == '.') {
                state.current_dir_inode = entry->inode;

                char* last_slash = strrchr(state.path_to_print, '/');
                if (last_slash != state.path_to_print) {
                    *last_slash = '\0'; // Truncate at last slash
                } else {
                    state.path_to_print[1] = '\0'; // Keep root slash
                }

                return 0;
            }

            offset += entry->rec_len;
            if (entry->rec_len == 0) break; // No infinite loop
        }

        set_text_color(stderr, BIOS_RED);
        fputs("Could not find parent directory\n", stderr);
        return 1;
    }

    // Regular directory change
    struct BlockBuffer buf;
    struct EXT2DriverRequest req = {
        .buf            = &buf,
        .buffer_size    = sizeof(buf),
        .parent_inode   = state.current_dir_inode,
        .name           = argv[0],
        .name_len       = strlen(argv[0]),
    };

    // Replace direct call with syscall
    int8_t result;
    syscall(1, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result != 0) {
        if (result == 1) {
            set_text_color(stderr, BIOS_RED);
            fputs("cd: not a directory: ", stderr);
        } else if (result == 2) {
            set_text_color(stderr, BIOS_RED);
            fputs("cd: no such directory: ", stderr);
        }
        fputs(argv[0], stderr);
        fputs("\n", stderr);
        return 1;
    }

    // Find the directory entry using direct buffer operations
    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry* entry = (struct EXT2DirectoryEntry*)((uint8_t*)buf.buf + offset);
        char* entry_name = (char*)((uint8_t*)entry + sizeof(struct EXT2DirectoryEntry));

        if (entry->name_len == req.name_len &&
            memcmp(entry_name, req.name, req.name_len) == 0) {
            state.current_dir_inode = entry->inode;
            if (state.path_to_print[strlen(state.path_to_print) - 1] != '/') {
                strcat(state.path_to_print, "/");
            }
            strcat(state.path_to_print, argv[0]);
            return 0;
        }

        offset += entry->rec_len;
        if (entry->rec_len == 0) break; // No infinite loop
    }

    set_text_color(stderr, BIOS_RED);
    fputs("cd: Internal error in cd command\n", stderr);
    return 1;
}