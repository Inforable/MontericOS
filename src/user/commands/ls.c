#include "header/filesystem/ext2.h"
#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"

#define COLOR_DIR BIOS_LIGHT_BLUE
#define COLOR_FILE BIOS_WHITE
#define COLOR_HIDDEN BIOS_DARK_GRAY

int cmd_ls(int argc, char **argv)
{
    char *path = ".";
    bool show_hidden = false;
    for (int i = 0; i < argc; i++)
    {
        if (strcmp(argv[i], "-a") == 0)
        {
            show_hidden = true;
        }
        else if (strcmp(argv[i], ".") != 0)
        {
            path = argv[i];
        }
    }

    struct EXT2Inode dir_inode;
    struct EXT2DriverRequest dot_req = {
        .buf = &dir_inode,
        .parent_inode = state.current_dir_inode,
        .name = path,
        .name_len = strlen(path),
        .buffer_size = sizeof(dir_inode),
        .is_directory = true};

    int8_t result;
    syscall(SYS_READ_DIR, (uint32_t)&dot_req, (uint32_t)&result, 0);

    if (result != 0)
    {
        set_text_color(stderr, BIOS_RED);
        fputs("Error accessing directory\n", stderr);
        return 1;
    }

    uint8_t dir_data[4096]; // baca pake filesize dalam KB

    struct EXT2DriverRequest list_req = {
        .buf = dir_data,
        .parent_inode = state.current_dir_inode,
        .buffer_size = sizeof(dir_data)};

    syscall(SYS_LIST_DIR, (uint32_t)&list_req, (uint32_t)&result, 0);

    if (result != 0)
    {
        set_text_color(stderr, BIOS_RED);
        fputs("Error reading directory\n", stderr);
        return 1;
    }

    uint32_t offset = 0;
    int entries_shown = 0;

    while (offset < dir_inode.i_size)
    {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(dir_data + offset);

        if (entry->rec_len == 0)
            break; // Only break on invalid rec_len

        if (entry->inode == 0)
        {
            // Skip deleted entries but continue looking
            offset += entry->rec_len;
            continue;
        }

        char *name;
        char name_buf[256];
        syscall(SYS_GET_ENTRY_NAME, (uint32_t)entry, (uint32_t)&name, 0);

        memcpy(name_buf, name, entry->name_len);
        name_buf[entry->name_len] = '\0'; // Null-terminate the name

        if (!show_hidden && name_buf[0] == '.')
        {
            offset += entry->rec_len;
            continue;
        }

        uint8_t color;
        if (name_buf[0] == '.')
        {
            color = COLOR_HIDDEN;
        }
        else if (entry->file_type == EXT2_FT_DIR)
        {
            color = COLOR_DIR;
        }
        else
        {
            color = COLOR_FILE;
        }

        set_text_color(stdout, color);
        fputs(name_buf, stdout);
        fputs("  ", stdout);

        entries_shown++;
        if (entries_shown % 5 == 0)
        {
            fputs("\n", stdout);
        }

        offset += entry->rec_len;
    }

    if (entries_shown % 5 != 0)
    {
        fputs("\n", stdout);
    }

    return 0;
}