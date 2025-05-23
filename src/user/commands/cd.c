#include "header/user/command.h"
#include "header/user/syscall.h"

int cmd_cd(int argc, char **argv) {
    if (argc > 1) {
        set_text_color(stderr, BIOS_RED);
        fputs("cd: usage: cd <directory>\n", stderr);
        return 1;
    }
    if (argc == 0) {
        state.current_dir_inode = ROOT_INODE; // Root directory
        strcpy(state.path_to_print, "/");
        return 0;
    } 
    else if (strcmp(argv[0], ".") == 0){
        return 0; // diem
    }

    else if (strcmp(argv[0], "..") == 0) {
        if (state.current_dir_inode == ROOT_INODE) {
            return 0; // Already at root
        }
        
        // Look for ".." entry in current directory
        struct EXT2DirectoryEntry entry_info;
        struct EXT2DriverRequest info_req = {
            .buf            = &entry_info,
            .buffer_size    = sizeof(entry_info), 
            .parent_inode   = state.current_dir_inode,
            .name           = "..",
            .name_len       = 2
        };

        // Get the parent directory entry
        int8_t result;
        syscall(11, (uint32_t)&info_req, (uint32_t)&result, 0);
        
        if (result == 0) {
            // Success - update current directory to parent
            state.current_dir_inode = entry_info.inode;
            
            // Update path by removing the last directory component
            char* last_slash = strrchr(state.path_to_print, '/');
            if (last_slash != state.path_to_print) {
                *last_slash = '\0'; // Truncate at last slash
            } else {
                state.path_to_print[1] = '\0'; // Keep root slash
            }
            
            return 0;
        }
        
        set_text_color(stderr, BIOS_RED);
        fputs("cd: Could not find parent directory\n", stderr);
        return 1;
    }

    // Regular directory change
    struct EXT2Inode target_inode;
    struct EXT2DriverRequest req = {
        .buf            = &target_inode,
        .buffer_size    = sizeof(target_inode),
        .parent_inode   = state.current_dir_inode,
        .name           = argv[0],
        .name_len       = strlen(argv[0]),
        .is_directory   = true,
    };

    // Call read_directory via syscall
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

    // If we get here, the directory was found!
    // Update current directory inode and path
    struct EXT2DirectoryEntry entry_info;
    struct EXT2DriverRequest info_req = {
        .buf            = &entry_info,
        .buffer_size    = sizeof(entry_info), 
        .parent_inode   = state.current_dir_inode,
        .name           = argv[0],
        .name_len       = strlen(argv[0])
    };

    // Get the directory entry to find its inode
    syscall(11, (uint32_t)&info_req, (uint32_t)&result, 0); // New syscall for get_entry_info

    if (result == 0) {
        // Success - update current directory
        state.current_dir_inode = entry_info.inode;
        
        // Update path
        if (state.path_to_print[strlen(state.path_to_print) - 1] != '/') {
            strcat(state.path_to_print, "/");
        }
        strcat(state.path_to_print, argv[0]);
        return 0;
    }

    set_text_color(stderr, BIOS_RED);
    char errmsg[] = "cd: Internal error in cd command\n";
    fputs(errmsg, stderr);
    return 1;
}