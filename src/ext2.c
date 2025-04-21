#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"

// Signature filesystem write to boot sector
const uint8_t fs_signature[BLOCK_SIZE] = {
    'C','o','u','r','s','e',' ',' ',' ',' ',' ',' ',' ',' ',' ',' ',
    'D','e','s','i','g','n','e','d',' ','b','y',' ',' ',' ',' ',' ',
    'L','a','b',' ','S','i','s','t','e','r',' ','I','T','B',' ',' ',
    'M','a','d','e',' ','w','i','t','h',' ','<','3',' ',' ',' ',' ',
    '-','-','-','-','-','-','-','-','-','-','-','2','0','2','5','\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};

// Superblock struct 
static struct EXT2Superblock superblock;

// Getter superblock
const struct EXT2Superblock *get_superblock() {
    return &superblock;
}

// Check if storage is empty
bool is_empty_storage(void) {
    struct BlockBuffer buf;
    read_blocks(&buf, BOOT_SECTOR, 1);
    return memcmp(buf.buf, fs_signature, BLOCK_SIZE) != 0;
}

// Create EXT2 filesystem
void create_ext2(void) {
    struct BlockBuffer buf;

    // 1. write fs_signature to boot sector
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, fs_signature, BLOCK_SIZE);
    write_blocks(&buf, BOOT_SECTOR, 1);

    // 2. Inizialization superblock
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 1;

    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &superblock, sizeof(struct EXT2Superblock));
    write_blocks(&buf, 1, 1);

    // 3. Allocate block for inode table
    uint32_t root_inode = allocate_node();
    struct EXT2Inode root;
    memset(&root, 0, sizeof(struct EXT2Inode));
    root.i_mode = EXT2_S_IFDIR;
    root.i_size = 0;
    root.i_blocks = 1;
    root.i_block[0] = allocate_block();  // Alokasi 1 blok untuk isi direktori

    // 4. Inizialization inode table
    init_directory_table(&root, root_inode, root_inode);

    // 5. Write inode table to disk
    sync_node(&root, root_inode);
}

// Initialize filesystem
void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2();
    } else {
        struct BlockBuffer buf;
        read_blocks(&buf, 1, 1);  // Superblock ada di blok ke-1
        memcpy(&superblock, buf.buf, sizeof(struct EXT2Superblock));
    }
}

// Allocate a new block
uint32_t allocate_block(void) {
    return 2; // Dummy implementation, should be replaced with actual allocation logic
}

// Allocate a new inode
uint32_t allocate_node(void) { return 1; }

// Initialize directory table
void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    (void)node;
    (void)inode;
    (void)parent_inode;
}

// Sync a node
void sync_node(struct EXT2Inode *node, uint32_t inode) {
    (void)node;
    (void)inode;
}