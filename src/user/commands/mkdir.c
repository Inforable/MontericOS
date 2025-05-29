#include "header/user/command.h"
#include "header/user/syscall.h"

int cmd_mkdir(int argc, char **argv) {
    if (argc < 1) {
        set_text_color(stderr, BIOS_RED);
        fputs("Usage: mkdir <folder_name>\n", stderr);
        return -1;
    }

    char parent_path[MAX_LINE_LENGTH];
    get_parent_path(argv[0], parent_path);

    char* dir_name = get_filename_from_path(argv[0]);

    if (strcmp(dir_name, "..") == 0 || strcmp(dir_name, "/") == 0 || strcmp(dir_name, ".") == 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("mkdir: Invalid directory name\n", stderr);
        return -1;
    }

    char c;
    for (int i = 0; (c = dir_name[i]) != '\0'; i++) {
        if (c == '\\' || c == '/') {
            set_text_color(stderr, BIOS_RED);
            fputs("mkdir: Name cannot contain \\ or /\n", stderr);
            return -1;
        }
    }

    uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
    if (parent_inode == 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("mkdir: Invalid path - parent directory not found\n", stderr);
        return 1;
    }

    struct BlockBuffer buf;
    struct EXT2DriverRequest req = {
        .buf = &buf,
        .buffer_size = sizeof(buf),
        .parent_inode = parent_inode,
        .name = dir_name,
        .name_len = strlen(dir_name),
        .is_directory = true,
    };

    int8_t result;
    syscall(SYS_READ_DIR, (uint32_t)&req, (uint32_t)&result, 0); // check if exists first

    if (result == 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("mkdir: Directory already exists: ", stderr);
        fputs(dir_name, stderr);
        fputs("\n", stderr);
        return 1;
    }

    syscall(SYS_WRITE, (uint32_t)&req, (uint32_t)&result, 0);

    if (result != 0) {
        set_text_color(stderr, BIOS_RED);
        if (result == -1) {
            fputs("mkdir: Failed to create directory: ", stderr);
        } else if (result == 2) {
            fputs("mkdir: Invalid directory, cannot create: ", stderr);
        }
        fputs(dir_name, stderr);
        fputs("\n", stderr);
        return 1;
    }

    return 0;
}