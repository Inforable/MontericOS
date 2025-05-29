#include "header/user/command.h"
#include "header/user/syscall.h"

extern char* normalize_path(char* path);

int cmd_cd(int argc, char **argv) {
    if (argc > 1) {
        set_text_color(stderr, BIOS_RED);
        fputs("cd: usage: cd <directory>\n", stderr);
        return 1;
    }

    if (argc == 0) {
        state.current_dir_inode = ROOT_INODE;
        strcpy(state.path_to_print, "/");
        return 0;
    }

    if (argv[0][0] == '/') {
        state.current_dir_inode = ROOT_INODE;
        strcpy(state.path_to_print, "/");
        
        if (strlen(argv[0]) == 1) {
            return 0;
        }
    }

    char* path_to_process = (argv[0][0] == '/') ? argv[0] + 1 : argv[0];

    char path_copy[MAX_LINE_LENGTH];
    strcpy(path_copy, path_to_process);
    
    char *component = strtok(path_copy, "/");
    while (component != NULL) {
        if (strcmp(component, ".") == 0) {

        } 
        else if (strcmp(component, "..") == 0) {
            if (state.current_dir_inode == ROOT_INODE) {
            }
            else {
                struct EXT2DirectoryEntry entry_info;
                struct EXT2DriverRequest info_req = {
                    .buf = &entry_info,
                    .buffer_size = sizeof(entry_info),
                    .parent_inode = state.current_dir_inode,
                    .name = "..",
                    .name_len = 2
                };
                
                int8_t result;
                syscall(SYS_GET_DIR_ENTRY, (uint32_t)&info_req, (uint32_t)&result, 0);
                
                if (result != 0) {
                    set_text_color(stderr, BIOS_RED);
                    fputs("cd: Could not access parent directory\n", stderr);
                    return 1;
                }

                state.current_dir_inode = entry_info.inode;

                char* last_slash = strrchr(state.path_to_print, '/');
                if (last_slash != state.path_to_print) {
                    *last_slash = '\0';
                } else {
                    state.path_to_print[1] = '\0';
                }
            }
        }
        else {
            struct EXT2DirectoryEntry entry_info;
            struct EXT2DriverRequest info_req = {
                .buf = &entry_info,
                .buffer_size = sizeof(entry_info),
                .parent_inode = state.current_dir_inode,
                .name = component,
                .name_len = strlen(component)
            };
            
            int8_t result;
            syscall(SYS_GET_DIR_ENTRY, (uint32_t)&info_req, (uint32_t)&result, 0);
            
            if (result != 0) {
                set_text_color(stderr, BIOS_RED);
                fputs("cd: No such directory: ", stderr);
                fputs(component, stderr);
                fputs("\n", stderr);
                return 1;
            }
            
            if ((entry_info.file_type & EXT2_FT_DIR) == 0) {
                set_text_color(stderr, BIOS_RED);
                fputs("cd: Not a directory: ", stderr);
                fputs(component, stderr);
                fputs("\n", stderr);
                return 1;
            }

            state.current_dir_inode = entry_info.inode;

            if (state.path_to_print[strlen(state.path_to_print) - 1] != '/') {
                strcat(state.path_to_print, "/");
            }
            strcat(state.path_to_print, component);
        }
        
        component = strtok(NULL, "/");
    }
    return 0;
}