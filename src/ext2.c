#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"

const uint8_t fs_signature[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};

static struct EXT2Superblock superblock;

bool is_empty_storage(void) {
    struct BlockBuffer buf;
    read_block(&buf, BOOT_SECTOR, 1);
    return memcmp(buf.buf, fs_signature, BLOCK_SIZE) != 0;
}

void create_ext2(void) {
    struct BlockBuffer buf;
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, fs_signature, BLOCK_SIZE);
    write_block(&buf, BOOT_SECTOR, 1);

    // init superblock
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 1;

    memcmp(buf.buf, &superblock, sizeof(struct EXT2Superblock));
    write_block(&buf, 1, 1);

    // init root inode
    uint32_t root_inode = allocate_node();
    struct EXT2Inode root;
    memset(&root, 0, sizeof(struct EXT2Inode));
    root.i_mode = EXT2_S_IFDIR;
    root.i_size = 0;
    root.i_blocks = 1;

    // init directory table
    init_directory_table(&root, root_inode, root_inode);

    // save root inode
    sync_node(&root, root_inode);
}

void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2();
    } else {
        struct BlockBuffer buf;
        read_block(&buf, 1, 1);
        memcpy(&superblock, buf.buf, sizeof(struct EXT2Superblock));
    }
}

int8_t read(struct EXT2DriverRequest request) {
    struct EXT2Inode parent;
    read_inode(&parent, request.parent_inode);

    struct BlockBuffer buf;
    for (uint32_t i = 0; i < parent.i_blocks; i++) {
        read_block(&buf, parent.i_block[i], 1);
        uint32_t offset = 0;
        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = get_directory_entry(buf.buf, offset);
            char *entry_name = get_entry_name(entry);
            if (entry->inode != 0 && strncmp(entry_name, request.name, request.name_len) == 0) {
                struct EXT2Inode file;
                read_inode(&file, entry->inode);
                if ((file.i_mode & EXT2_S_IFDIR) != 0) {
                    return 1; // not a file
                } 
                if (request.buffer_size < file.i_size) {
                    return -1; // not enough buffer
                }
                for (uint32_t j = 0; j < file.i_blocks; j++)
                    read_blocks((struct BlockBuffer *)((uint8_t *)request.buf + j * BLOCK_SIZE), file.i_block[j], 1);
                return 0;
            }
            offset += entry->rec_len;
        }
    }
    return 2; // not found
}

int8_t read_directory(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent;
    read_inode(&parent, request->parent_inode);

    struct BlockBuffer buf;
    for (uint32_t i = 0; i < parent.i_blocks; i++) {
        read_block(&buf, parent.i_block[i], 1);
        uint32_t offset = 0;
        while (offset < BLOCK_SIZE) {
            struct EXT2DirectoryEntry *entry = get_directory_entry(buf.buf, offset);
            char *entry_name = get_entry_name(entry);
            if (entry->inode != 0 && strncmp(entry_name, request->name, request->name_len) == 0) {
                struct EXT2Inode dir;
                read_inode(&dir, entry->inode);
                if ((dir.i_mode & EXT2_S_IFDIR) == 0) {
                    return 1; // not a directory
                }
                for (uint32_t j = 0; j < dir.i_blocks; j++)
                    read_blocks((struct BlockBuffer *)((uint8_t *)request->buf + j * BLOCK_SIZE), dir.i_block[j], 1);
                return 0;
            }
            offset += entry->rec_len;
        }
    }
    return 2; // not found
}