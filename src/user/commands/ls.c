#include "header/filesystem/ext2.h"
#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"

// Colors for different file types
#define COLOR_DIR      BIOS_LIGHT_BLUE
#define COLOR_FILE     BIOS_WHITE
#define COLOR_HIDDEN   BIOS_DARK_GRAY

int cmd_ls(int argc, char **argv) {
    // Check for -a flag
    bool show_hidden = false;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0) {
            show_hidden = true;
            break;
        }
    }

    // Step 1: Get current directory inode using "."
    struct EXT2Inode dir_inode;
    struct EXT2DriverRequest dot_req = {
        .buf = &dir_inode,
        .parent_inode = state.current_dir_inode,
        .name = ".",
        .name_len = 1,
        .buffer_size = sizeof(dir_inode)
    };
    
    int8_t result;
    syscall(1, (uint32_t)&dot_req, (uint32_t)&result, 0);
    
    if (result != 0) {
        syscall(6, (uint32_t)"Error accessing directory\n", 26, BIOS_RED);
        return 1;
    }
    
    // Step 2: Read directory contents
    uint8_t dir_data[4096];
    struct EXT2DriverRequest read_req = {
        .buf = dir_data,
        .parent_inode = state.current_dir_inode,
        .name = ".",
        .name_len = 1,
        .buffer_size = sizeof(dir_data)
    };
    
    syscall(0, (uint32_t)&read_req, (uint32_t)&result, 0);
    
    if (result != 0) {
        syscall(6, (uint32_t)"Error reading directory\n", 24, BIOS_RED);
        return 1;
    }
    
    // Step 3: Display directory entries in a simple list
    uint32_t offset = 0;
    int entries_shown = 0;
    
    while (offset < dir_inode.i_size) {
        struct EXT2DirectoryEntry* entry = (struct EXT2DirectoryEntry*)(dir_data + offset);
        if (entry->inode == 0) break;
        
        char* name;
        syscall(9, (uint32_t)entry, (uint32_t)&name, 0);
        
        // Skip hidden files if not showing them
        if (!show_hidden && name[0] == '.' && 
            !(entry->name_len == 1 || (entry->name_len == 2 && name[1] == '.'))) {
            offset += entry->rec_len;
            continue;
        }
        
        // Choose color based on file type
        uint8_t color;
        if (entry->file_type == EXT2_FT_DIR) {
            color = COLOR_DIR;
        } else if (name[0] == '.') {
            color = COLOR_HIDDEN;
        } else {
            color = COLOR_FILE;
        }
        
        // Print the entry
        syscall(6, (uint32_t)name, entry->name_len, color);
        syscall(6, (uint32_t)"  ", 2, BIOS_WHITE);
        
        // New line every 5 entries
        entries_shown++;
        if (entries_shown % 5 == 0) {
            syscall(6, (uint32_t)"\n", 1, BIOS_WHITE);
        }
        
        offset += entry->rec_len;
    }
    
    // Add final newline if needed
    if (entries_shown == 0) {
        syscall(6, (uint32_t)"Directory is empty\n", 19, BIOS_WHITE);
    } else if (entries_shown % 5 != 0) {
        syscall(6, (uint32_t)"\n", 1, BIOS_WHITE);
    }
    
    return 0;
}