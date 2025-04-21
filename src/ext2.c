#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "header/driver/disk.h"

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

// Convert inode number to block group descriptor index
void read_inode(struct EXT2Inode *node, uint32_t inode) {
    struct BlockBuffer buf;
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    uint32_t block_num = 2 + bgd_index * BLOCKS_PER_GROUP + (local_index / INODES_PER_TABLE); // offset from superblock
    
    read_blocks(&buf, block_num, 1);
    struct EXT2Inode *table = (struct EXT2Inode *) buf.buf;
    *node = table[local_index % INODES_PER_TABLE];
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

// Internal helper to find entry by name in a given directory inode
static struct EXT2DirectoryEntry *find_entry(uint32_t parent_inode, const char *name, uint8_t name_len) {
    struct EXT2Inode node;
    read_inode(&node, parent_inode);

    if ((node.i_mode & EXT2_S_IFDIR) == 0)
        return NULL;

    struct BlockBuffer buf;
    read_blocks(&buf, node.i_block[0], 1);

    uint32_t offset = 0;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = get_directory_entry(buf.buf, offset);
        char *entry_name = get_entry_name(entry);
        if (entry->inode != 0 && entry->name_len == name_len && memcmp(entry_name, name, name_len) == 0) {
            return entry;
        }
        offset += entry->rec_len;
    }

    return NULL;
}

// Read a file from EXT2 file system
int8_t read(struct EXT2DriverRequest request) {
    struct EXT2DirectoryEntry *entry = find_entry(request.parent_inode, request.name, request.name_len);
    if (entry == NULL) return 2; // file not found

    struct EXT2Inode file_inode;
    read_inode(&file_inode, entry->inode);

    if ((file_inode.i_mode & EXT2_S_IFREG) == 0) return 1; // not a file
    if (file_inode.i_size > request.buffer_size) return -1; // buffer too small

    read_blocks(request.buf, file_inode.i_block[0], file_inode.i_blocks); // read content
    return 0;
}

// Read a directory from EXT2 file system
int8_t read_directory(struct EXT2DriverRequest *request) {
    struct EXT2DirectoryEntry *entry = find_entry(request->parent_inode, request->name, request->name_len);
    if (entry == NULL) return 2; // directory not found

    struct EXT2Inode dir_inode;
    read_inode(&dir_inode, entry->inode);

    if ((dir_inode.i_mode & EXT2_S_IFDIR) == 0) return 1; // not a directory

    read_blocks(request->buf, dir_inode.i_block[0], dir_inode.i_blocks); // read directory entries
    return 0;
}

uint32_t inode_to_bgd(uint32_t inode) {
    return (inode - 1) / INODES_PER_GROUP;
}

uint32_t inode_to_local(uint32_t inode) {
    return (inode - 1) % INODES_PER_GROUP;
}

struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset) {
    return (struct EXT2DirectoryEntry *) ((uint8_t *) ptr + offset);
}

char *get_entry_name(void *entry) {
    return (char *) ((uint8_t *) entry + sizeof(struct EXT2DirectoryEntry));
}
