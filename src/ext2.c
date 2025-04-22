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

    // Write fs_signature to boot sector
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, fs_signature, BLOCK_SIZE);
    write_blocks(&buf, BOOT_SECTOR, 1);

    // Initialize superblock
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 1;
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &superblock, sizeof(struct EXT2Superblock));
    write_blocks(&buf, 1, 1);

    // Clear block bitmap (block 3)
    memset(buf.buf, 0, BLOCK_SIZE);
    write_blocks(&buf, 3, 1);

    // Initialize root directory
    uint32_t root_inode = 1;
    struct EXT2Inode root;
    memset(&root, 0, sizeof(struct EXT2Inode));
    root.i_mode = EXT2_S_IFDIR;
    root.i_size = 0;
    root.i_blocks = 1;
    root.i_block[0] = allocate_block();

    init_directory_table(&root, root_inode, root_inode);
    sync_node(&root, root_inode);
}

// initialize filesystem
void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2();
    } else {
        struct BlockBuffer buf;
        read_blocks(&buf, 1, 1);
        memcpy(&superblock, buf.buf, sizeof(struct EXT2Superblock));
    }
}

// Allocate a free block using First Fit strategy
uint32_t allocate_block(void) {
    struct BlockBuffer bitmap;
    read_blocks(&bitmap, 3, 1);  // Assume block bitmap is at block 3

    for (uint32_t i = 0; i < BLOCK_SIZE; i++) {
        if (bitmap.buf[i] != 0xFF) {
            for (uint8_t b = 0; b < 8; b++) {
                if (!(bitmap.buf[i] & (1 << b))) {
                    bitmap.buf[i] |= (1 << b); // Mark block as used
                    write_blocks(&bitmap, 3, 1); // Write bitmap back
                    return i * 8 + b + 4; // Block ID starts after superblock, bgd, and bitmap
                }
            }
        }
    }
    return 0; // No free block found
}

// Allocate a new inode
uint32_t allocate_node(void) {
    static uint32_t id = 2;
    return id++;
}

// Initialize the directory table for a new folder
void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    struct BlockBuffer buf;
    memset(&buf, 0, BLOCK_SIZE);

    struct EXT2DirectoryEntry *dot = (struct EXT2DirectoryEntry *) buf.buf;
    dot->inode = inode;
    dot->name_len = 1;
    dot->rec_len = get_entry_record_len(1);
    dot->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(dot), ".", 1);

    struct EXT2DirectoryEntry *dotdot = (struct EXT2DirectoryEntry *) ((uint8_t *) dot + dot->rec_len);
    dotdot->inode = parent_inode;
    dotdot->name_len = 2;
    dotdot->rec_len = BLOCK_SIZE - dot->rec_len;
    dotdot->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(dotdot), "..", 2);

    write_blocks(&buf, node->i_block[0], 1);
}

// Sync inode to disk
void sync_node(struct EXT2Inode *node, uint32_t inode) {
    struct BlockBuffer buf;
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    uint32_t block_id = 2 + bgd_index * BLOCKS_PER_GROUP + (local_index / INODES_PER_TABLE);

    read_blocks(&buf, block_id, 1);
    struct EXT2Inode *table = (struct EXT2Inode *) buf.buf;
    table[local_index % INODES_PER_TABLE] = *node;
    write_blocks(&buf, block_id, 1);
}

void deallocate_blocks(void *loc, uint32_t blocks) {
    struct BlockBuffer bitmap;
    read_blocks(&bitmap, 3, 1); // assume bitmap is at block 3

    uint32_t *locations = (uint32_t *)loc;
    for (uint32_t i = 0; i < blocks; i++) {
        uint32_t block_id = locations[i];
        if (block_id >= 4) { // block 0-3 reserved
            uint32_t byte = (block_id - 4) / 8;
            uint8_t bit = (block_id - 4) % 8;
            bitmap.buf[byte] &= ~(1 << bit); // mark as free
        }
    }

    write_blocks(&bitmap, 3, 1);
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

// 
uint32_t inode_to_bgd(uint32_t inode) {
    return (inode - 1) / INODES_PER_GROUP;
}

// 
uint32_t inode_to_local(uint32_t inode) {
    return (inode - 1) % INODES_PER_GROUP;
}

// Get directory entry from a given offset
struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset) {
    return (struct EXT2DirectoryEntry *) ((uint8_t *) ptr + offset);
}

// Get next directory entry
char *get_entry_name(void *entry) {
    return (char *) ((uint8_t *) entry + sizeof(struct EXT2DirectoryEntry));
}

uint16_t get_entry_record_len(uint8_t name_len) {
    uint16_t base = sizeof(struct EXT2DirectoryEntry) + name_len;
    // align ke kelipatan 4
    return (base + 3) & ~3;
}

int8_t write(struct EXT2DriverRequest *request) {
    // Load parent directory inode
    struct EXT2Inode parent_inode;
    read_inode(&parent_inode, request->parent_inode);

    // Ensure the parent is a directory
    if ((parent_inode.i_mode & EXT2_S_IFDIR) == 0) return 2;

    // Read the directory block of the parent
    struct BlockBuffer dir_buf;
    read_blocks(&dir_buf, parent_inode.i_block[0], 1);

    // Traverse existing entries to check for duplicates and find insertion offset
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *last_entry = NULL;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = get_directory_entry(dir_buf.buf, offset);

        // Stop if unused entry is found
        if (entry->inode == 0) break;

        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request->name_len &&
            memcmp(entry_name, request->name, request->name_len) == 0) {
            return 1; // Entry already exists
        }

        last_entry = entry;
        offset += entry->rec_len;
    }

    // If there was a previous entry, reduce its rec_len to fit the new entry
    if (last_entry != NULL) {
        last_entry->rec_len = get_entry_record_len(last_entry->name_len);
    }

    // Allocate a new inode and initialize its data
    uint32_t new_inode_id = allocate_node();
    struct EXT2Inode new_inode;
    memset(&new_inode, 0, sizeof(struct EXT2Inode));

    new_inode.i_size = request->buffer_size;
    new_inode.i_blocks = 1; // only 1 block for now
    new_inode.i_mode = request->is_directory ? EXT2_S_IFDIR : EXT2_S_IFREG;
    new_inode.i_block[0] = allocate_block();

    // Write the actual file content into the block
    write_blocks(request->buf, new_inode.i_block[0], 1);

    // Save the inode to disk
    sync_node(&new_inode, new_inode_id);

    // Create a new directory entry
    struct EXT2DirectoryEntry *new_entry = get_directory_entry(dir_buf.buf, offset);
    new_entry->inode = new_inode_id;
    new_entry->name_len = request->name_len;
    new_entry->rec_len = BLOCK_SIZE - offset;
    new_entry->file_type = request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE;

    // Copy the filename into the entry
    memcpy(get_entry_name(new_entry), request->name, request->name_len);

    // Write updated directory block back to disk
    write_blocks(&dir_buf, parent_inode.i_block[0], 1);

    return 0;
}

// Delete a file or empty folder from the file system
int8_t delete(struct EXT2DriverRequest request) {
    // Step 1: Load parent inode
    struct EXT2Inode parent_inode;
    read_inode(&parent_inode, request.parent_inode);

    // Ensure parent is a directory
    if ((parent_inode.i_mode & EXT2_S_IFDIR) == 0) return -1;

    // Step 2: Load parent directory entries
    struct BlockBuffer dir_buf;
    read_blocks(&dir_buf, parent_inode.i_block[0], 1);

    // Step 3: Find the entry in the directory
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *prev = NULL;
    struct EXT2DirectoryEntry *target = NULL;

    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = get_directory_entry(dir_buf.buf, offset);
        char *entry_name = get_entry_name(entry);

        if (entry->inode != 0 && entry->name_len == request.name_len &&
            memcmp(entry_name, request.name, request.name_len) == 0) {
            target = entry;
            break;
        }

        prev = entry;
        offset += entry->rec_len;
    }

    if (target == NULL) return 1; // Entry not found

    // Step 4: Read the inode to determine file type
    struct EXT2Inode node;
    read_inode(&node, target->inode);

    // Step 5: If folder, ensure it's empty
    if ((node.i_mode & EXT2_S_IFDIR) != 0) {
        struct BlockBuffer buf;
        read_blocks(&buf, node.i_block[0], 1);
        struct EXT2DirectoryEntry *first = get_directory_entry(buf.buf, 0);
        struct EXT2DirectoryEntry *second = get_directory_entry(buf.buf, first->rec_len);
        if (second->rec_len + first->rec_len < BLOCK_SIZE) return 2; // Directory is not empty
    }

    // Step 6: Deallocate blocks
    deallocate_blocks(node.i_block, node.i_blocks);

    // Step 7: Remove the entry from directory
    if (prev != NULL) {
        prev->rec_len += target->rec_len; // Merge space
    } else {
        target->inode = 0;
        target->file_type = 0;
    }

    // Step 8: Write updated directory table
    write_blocks(&dir_buf, parent_inode.i_block[0], 1);

    return 0; // Success
}

// Allocate multiple blocks including indirect block support
void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t prefered_bgd) {
    (void) prefered_bgd; // Unused for now
    uint8_t *data = (uint8_t *) ptr;
    uint32_t blocks_needed = node->i_blocks;

    // Direct blocks (0–11)
    for (uint32_t i = 0; i < blocks_needed && i < 12; i++) {
        uint32_t block_id = allocate_block();
        node->i_block[i] = block_id;
        write_blocks(data + i * BLOCK_SIZE, block_id, 1);
    }

    // Indirect block (i_block[12])
    if (blocks_needed > 12) {
        uint32_t indirect_block = allocate_block();
        node->i_block[12] = indirect_block;

        uint32_t indirect_data[128];
        for (uint32_t i = 12; i < blocks_needed && i < 140; i++) {
            uint32_t block_id = allocate_block();
            indirect_data[i - 12] = block_id;
            write_blocks(data + i * BLOCK_SIZE, block_id, 1);
        }

        struct BlockBuffer buf;
        memcpy(buf.buf, indirect_data, sizeof(indirect_data));
        write_blocks(&buf, indirect_block, 1);
    }
}

// Deallocate indirect blocks recursively (level 1 only)
uint32_t deallocate_block(uint32_t *locations, uint32_t blocks, struct BlockBuffer *bitmap, uint32_t depth, uint32_t *last_bgd, bool bgd_loaded) {
    (void) bgd_loaded; // Unused for now
    if (depth == 0) {
        // Direct blocks
        for (uint32_t i = 0; i < blocks; i++) {
            uint32_t id = locations[i];
            if (id >= 4) {
                uint32_t byte = (id - 4) / 8;
                uint8_t bit = (id - 4) % 8;
                bitmap->buf[byte] &= ~(1 << bit);
            }
        }
    } else if (depth == 1) {
        // Indirect block (i_block[12])
        struct BlockBuffer indirect_buf;
        read_blocks(&indirect_buf, *locations, 1);
        uint32_t *ptrs = (uint32_t *) indirect_buf.buf;
        for (uint32_t i = 0; i < 128 && i < blocks - 12; i++) {
            uint32_t id = ptrs[i];
            if (id >= 4) {
                uint32_t byte = (id - 4) / 8;
                uint8_t bit = (id - 4) % 8;
                bitmap->buf[byte] &= ~(1 << bit);
            }
        }
        // Free the indirect block itself
        if (*locations >= 4) {
            uint32_t byte = (*locations - 4) / 8;
            uint8_t bit = (*locations - 4) % 8;
            bitmap->buf[byte] &= ~(1 << bit);
        }
    }
    return *last_bgd;
}