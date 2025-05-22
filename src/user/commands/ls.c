#include "header/filesystem/ext2.h"
#include "header/user/command.h"
#include "header/user/syscall.h"

int cmd_ls(int argc, char **argv) {
    if (argc != 1) {
        return -1;
    }

    struct EXT2Inode node;
    read_inode(&node, 1);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *) node.i_block;
    for (int i = 0; i < node.i_size / sizeof(struct EXT2DirectoryEntry); i++) {
        if (entry[i].inode != 0) {
            char name[] = get_entry_name(&entry[i]);
            syscall(6, (uint32_t) name, entry[i].name_len, 0xF);
        }
    }

    return 0;
}