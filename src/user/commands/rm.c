#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/filesystem/ext2.h"
#include "header/stdlib/string.h"
#include <stdbool.h>

#define MAX_PATH_LENGTH 256
#define MAX_ENTRIES 64

typedef struct {
    bool recursive;
    bool force;
    bool interactive;
    bool verbose;
} RmFlags;

// Forward declarations
int delete_entry(const char *path, RmFlags *flags);
int delete_directory_recursive(const char *path, RmFlags *flags);

// Get user confirmation
bool get_user_confirmation(const char *path) {
    fputs("rm: remove '", stdout);
    fputs(path, stdout);
    fputs("'? (y/n) ", stdout);
    
    char response;
    syscall(SYS_GET_KEYBOARD, (uint32_t)&response, 0, 0);
    fputs("\n", stdout);
    
    return (response == 'y' || response == 'Y');
}

// List directory contents
int delete_list_directory(const char *path, struct EXT2DirectoryEntry *entries, int max_entries) {
    uint32_t dir_inode = navigate_to_path(path, state.current_dir_inode, false);
    if (dir_inode == 0) return -1;
    
    uint8_t dir_data[4096];
    struct EXT2DriverRequest req = {
        .buf = dir_data,
        .buffer_size = sizeof(dir_data),
        .parent_inode = dir_inode
    };
    
    int8_t result;
    syscall(SYS_LIST_DIR, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result != 0) return -1;
    
    int count = 0;
    uint32_t offset = 0;
    
    while (count < max_entries) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(dir_data + offset);
        if (entry->rec_len == 0) break;
        
        if (entry->inode != 0) {
            char *name;
            syscall(SYS_GET_ENTRY_NAME, (uint32_t)entry, (uint32_t)&name, 0);
            
            // Skip . and ..
            if (!(entry->name_len == 1 && name[0] == '.') && 
                !(entry->name_len == 2 && name[0] == '.' && name[1] == '.')) {
                
                // Copy entry
                entries[count] = *entry;
                count++;
            }
        }
        
        offset += entry->rec_len;
        if (offset >= sizeof(dir_data)) break;
    }
    
    return count;
}

// Delete a directory recursively
int delete_directory_recursive(const char *path, RmFlags *flags) {
    if (!flags->recursive) {
        set_text_color(stderr, BIOS_RED);
        fputs("rm: cannot remove '", stderr);
        fputs(path, stderr);
        fputs("': Is a directory\n", stderr);
        return 1;
    }
    
    // Prompt in interactive mode
    if (flags->interactive && !flags->force) {
        if (!get_user_confirmation(path)) {
            return 0;
        }
    }
    
    // List directory entries
    struct EXT2DirectoryEntry entries[MAX_ENTRIES];
    int entry_count = delete_list_directory(path, entries, MAX_ENTRIES);
    
    if (entry_count < 0) {
        if (flags->force) {
            // With force flag, just try to delete this directory directly
            // without checking its contents
            char parent_path[MAX_PATH_LENGTH];
            get_parent_path(path, parent_path);
            
            uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
            if (parent_inode == 0) {
                return 0; // Force flag, so ignore errors
            }
            
            char *dir_name = get_filename_from_path(path);
            
            struct EXT2DriverRequest request = {
                .buf = NULL,
                .buffer_size = 0,
                .parent_inode = parent_inode,
                .name = dir_name,
                .name_len = strlen(dir_name),
                .is_directory = true
            };
            
            int8_t result;
            syscall(SYS_DELETE, (uint32_t)&request, (uint32_t)&result, 0);
            
            // With force flag, ignore the result
            return 0;
        }
        
        set_text_color(stderr, BIOS_RED);
        fputs("rm: cannot access '", stderr);
        fputs(path, stderr);
        fputs("': No such file or directory\n", stderr);
        return 1;
    }
    
    // Delete each entry in the directory
    int error_count = 0;
    for (int i = 0; i < entry_count; i++) {
        char name[256];
        char *entry_name;
        syscall(SYS_GET_ENTRY_NAME, (uint32_t)&entries[i], (uint32_t)&entry_name, 0);
        
        strncpy(name, entry_name, entries[i].name_len);
        name[entries[i].name_len] = '\0';
        
        char full_path[MAX_PATH_LENGTH];
        strcpy(full_path, path);
        if (full_path[strlen(full_path)-1] != '/') {
            strcat(full_path, "/");
        }
        strcat(full_path, name);
        
        if (entries[i].file_type & EXT2_FT_DIR) {
            // Recursively delete subdirectory
            error_count += delete_directory_recursive(full_path, flags);
        } else {
            // Delete file
            error_count += delete_entry(full_path, flags);
        }
    }
    
    // Now delete the empty directory
    char parent_path[MAX_PATH_LENGTH];
    get_parent_path(path, parent_path);
    
    uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
    if (parent_inode == 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("rm: cannot remove '", stderr);
        fputs(path, stderr);
        fputs("': No such file or directory\n", stderr);
        return 1;
    }
    
    char *dir_name = get_filename_from_path(path);
    
    struct EXT2DriverRequest request = {
        .buf = NULL,
        .buffer_size = 0,
        .parent_inode = parent_inode,
        .name = dir_name,
        .name_len = strlen(dir_name),
        .is_directory = true
    };
    
    int8_t result;
    syscall(SYS_DELETE, (uint32_t)&request, (uint32_t)&result, 0);
    
    if (result != 0 && !flags->force) {
        set_text_color(stderr, BIOS_RED);
        fputs("rm: cannot remove '", stderr);
        fputs(path, stderr);
        fputs("': Directory not empty or permission denied\n", stderr);
        error_count++;
    } else if (flags->verbose) {
        fputs("removed directory '", stdout);
        fputs(path, stdout);
        fputs("'\n", stdout);
    }
    
    return error_count;
}

// Delete a single entry (file or empty directory)
int delete_entry(const char *path, RmFlags *flags) {
    char parent_path[MAX_PATH_LENGTH];
    get_parent_path(path, parent_path);
    
    uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
    if (parent_inode == 0) {
        if (!flags->force) {
            set_text_color(stderr, BIOS_RED);
            fputs("rm: cannot remove '", stderr);
            fputs(path, stderr);
            fputs("': No such file or directory\n", stderr);
        }
        return 1;
    }
    
    char *filename = get_filename_from_path(path);
    
    // Check if it's a directory
    bool is_dir = is_directory(parent_inode, filename, strlen(filename));
    
    if (is_dir) {
        return delete_directory_recursive(path, flags);
    }
    
    // Interactive mode prompt
    if (flags->interactive && !flags->force) {
        if (!get_user_confirmation(path)) {
            return 0;
        }
    }
    
    // Delete the file
    struct EXT2DriverRequest request = {
        .buf = NULL,
        .buffer_size = 0,
        .parent_inode = parent_inode,
        .name = filename,
        .name_len = strlen(filename),
        .is_directory = false
    };
    
    int8_t result;
    syscall(SYS_DELETE, (uint32_t)&request, (uint32_t)&result, 0);
    
    if (result != 0 && !flags->force) {
        set_text_color(stderr, BIOS_RED);
        fputs("rm: cannot remove '", stderr);
        fputs(path, stderr);
        fputs("': Permission denied\n", stderr);
        return 1;
    } else if (flags->verbose && result == 0) {
        fputs("removed '", stdout);
        fputs(path, stdout);
        fputs("'\n", stdout);
    }
    
    return (result != 0);
}

// Main rm command implementation
int cmd_rm(int argc, char **argv) {
    if (argc < 1) {
        fputs("Usage: rm [OPTION] <file>...\n", stderr);
        return 1;
    }
    
    RmFlags flags = {
        .recursive = false,
        .force = false,
        .interactive = false,
        .verbose = false
    };
    
    // Parse options
    int arg_index = 0;
    
    while (arg_index < argc && argv[arg_index][0] == '-') {
        char *opt = argv[arg_index];
        for (int i = 1; opt[i] != '\0'; i++) {
            switch (opt[i]) {
                case 'r': 
                case 'R': 
                    flags.recursive = true; 
                    break;
                case 'f': 
                    flags.force = true; 
                    flags.interactive = false;  // -f overrides -i
                    break;
                case 'i': 
                    if (!flags.force)  // Only set if -f not specified
                        flags.interactive = true; 
                    break;
                case 'v': 
                    flags.verbose = true; 
                    break;
                default:
                    set_text_color(stderr, BIOS_RED);
                    fputs("rm: invalid option -- '", stderr);
                    char ch_str[2] = {0};
                    ch_str[0] = opt[i]; 
                    ch_str[1] = '\0';
                    fputs(ch_str, stderr);
                    fputs("'\n", stderr);
                    return 1;
            }
        }
        arg_index++;
    }
    
    // Check if there are files to remove
    if (arg_index >= argc) {
        if (!flags.force) {
            fputs("rm: missing operand\n", stderr);
        }
        return 1;
    }
    
    // Process each file
    int errors = 0;
    
    while (arg_index < argc) {
        errors += delete_entry(argv[arg_index], &flags);
        arg_index++;
    }
    
    return (errors > 0) ? 1 : 0;
}