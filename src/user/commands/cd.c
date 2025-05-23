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

    // Check for absolute path
    if (argv[0][0] == '/') {
        // Absolute path - start from root
        state.current_dir_inode = ROOT_INODE;
        strcpy(state.path_to_print, "/");
        
        // Skip leading slash
        if (strlen(argv[0]) > 1) {
            return process_path_components(argv[0] + 1);
        }
        return 0;
    }
    
    // Process relative path with components
    return process_path_components(argv[0]);
}

// Helper function to process path components
int process_path_components(char *path) {
    char path_copy[256];
    strcpy(path_copy, path);
    
    char *component = strtok(path_copy, "/");
    while (component != NULL) {
        // Process this path component
        if (strcmp(component, ".") == 0) {
            // Current directory - do nothing
        } 
        else if (strcmp(component, "..") == 0) {
            // Parent directory
            if (state.current_dir_inode == ROOT_INODE) {
                // Already at root, do nothing
            }
            else {
                // Look for ".." entry
                struct EXT2DirectoryEntry entry_info;
                struct EXT2DriverRequest info_req = {
                    .buf = &entry_info,
                    .buffer_size = sizeof(entry_info),
                    .parent_inode = state.current_dir_inode,
                    .name = "..",
                    .name_len = 2
                };
                
                int8_t result;
                syscall(11, (uint32_t)&info_req, (uint32_t)&result, 0);
                
                if (result != 0) {
                    set_text_color(stderr, BIOS_RED);
                    fputs("cd: Could not access parent directory\n", stderr);
                    return 1;
                }
                
                // Update current directory to parent
                state.current_dir_inode = entry_info.inode;
                
                // Update path by removing last component
                char* last_slash = strrchr(state.path_to_print, '/');
                if (last_slash != state.path_to_print) {
                    *last_slash = '\0'; // Truncate at last slash
                } else {
                    state.path_to_print[1] = '\0'; // Keep root slash
                }
            }
        }
        else {
            // Regular directory
            struct EXT2DirectoryEntry entry_info;
            struct EXT2DriverRequest info_req = {
                .buf = &entry_info,
                .buffer_size = sizeof(entry_info),
                .parent_inode = state.current_dir_inode,
                .name = component,
                .name_len = strlen(component)
            };
            
            int8_t result;
            syscall(11, (uint32_t)&info_req, (uint32_t)&result, 0);
            
            if (result != 0) {
                set_text_color(stderr, BIOS_RED);
                fputs("cd: No such directory: ", stderr);
                fputs(component, stderr);
                fputs("\n", stderr);
                return 1;
            }
            
            // Check if it's a directory
            if ((entry_info.file_type & EXT2_FT_DIR) == 0) {
                set_text_color(stderr, BIOS_RED);
                fputs("cd: Not a directory: ", stderr);
                fputs(component, stderr);
                fputs("\n", stderr);
                return 1;
            }
            
            // Update current directory
            state.current_dir_inode = entry_info.inode;
            
            // Update path
            if (state.path_to_print[strlen(state.path_to_print) - 1] != '/') {
                strcat(state.path_to_print, "/");
            }
            strcat(state.path_to_print, component);
        }
        
        component = strtok(NULL, "/");
    }
    
    return 0;
}