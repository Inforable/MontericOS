#include "header/filesystem/ext2.h"
#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"

#define COLOR_DIR BIOS_LIGHT_BLUE
#define COLOR_FILE BIOS_WHITE
#define COLOR_HIDDEN BIOS_DARK_GRAY

int cmd_ls(int argc, char **argv) {
    char *path = ".";
    bool show_hidden = false;

    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0) {
            show_hidden = true;
        } else if (argv[i][0] != '-') {
            path = argv[i];
        }
    }

    uint32_t dir_inode = navigate_to_path(path, state.current_dir_inode, false);
    if (dir_inode == 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("ls: cannot access '", stderr);
        fputs(path, stderr);
        fputs("': No such directory\n", stderr);
        return 1;
    }

    struct EXT2Inode dir_inode_info;
    struct EXT2DriverRequest inode_req = {
        .buf = &dir_inode_info,
        .parent_inode = dir_inode,
        .buffer_size = sizeof(dir_inode_info),
        .name = path,
        .name_len = strlen(path),
        .is_directory = true
    };
    
    int8_t result;
    syscall(SYS_READ_DIR, (uint32_t)&inode_req, (uint32_t)&result, 0);
    
    if (result != 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("Error reading directory information\n", stderr);
        return 1;
    }

    uint8_t dir_data[DISK_SIZE];
    struct EXT2DriverRequest list_req = {
        .buf = dir_data,
        .parent_inode = dir_inode,
        .buffer_size = sizeof(dir_data)
    };

    syscall(SYS_LIST_DIR, (uint32_t)&list_req, (uint32_t)&result, 0);
    if (result != 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("Error reading directory contents\n", stderr);
        return 1;
    }

    uint32_t offset = 0;
    int entries_shown = 0;

    while (offset < dir_inode_info.i_size) {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry*)(dir_data + offset);
        
        if (entry->rec_len == 0) break;
        if (entry->inode == 0) {
            offset += entry->rec_len;
            continue;
        }

        char *name;
        char name_buf[MAX_LINE_LENGTH];
        syscall(SYS_GET_ENTRY_NAME, (uint32_t)entry, (uint32_t)&name, 0);

        memcpy(name_buf, name, entry->name_len);
        name_buf[entry->name_len] = '\0';

        if (!show_hidden && name_buf[0] == '.') {
            offset += entry->rec_len;
            continue;
        }

        uint8_t color;
        if (name_buf[0] == '.') {
            color = COLOR_HIDDEN;
        } else if (entry->file_type == EXT2_FT_DIR) {
            color = COLOR_DIR;
        } else {
            color = COLOR_FILE;
        }

        set_text_color(stdout, color);
        fputs(name_buf, stdout);
        fputs("  ", stdout);

        entries_shown++;
        if (entries_shown % 5 == 0) {
            fputs("\n", stdout);
        }

        offset += entry->rec_len;
    }

    if (entries_shown % 5 != 0) {
        fputs("\n", stdout);
    }

    return 0;
}