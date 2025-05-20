#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "header/driver/disk.h"

static struct EXT2Superblock superblock; // Static for superBlock
static struct EXT2BlockGroupDescriptorTable bgdt; // Static for Block Group Descriptor Table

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

// Mengecek apakah storage kosong atau tidak
bool is_empty_storage(void) {
    struct BlockBuffer buf;
    read_blocks(&buf, BOOT_SECTOR, 1);

    // Membandingkan seluruh isi boot sector dengan fs_signature
    return memcmp(buf.buf, fs_signature, BLOCK_SIZE) != 0;
}

// Inisialisasi directory table untuk root . dan ..
void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    memset(node->i_block, 0, sizeof(node->i_block));

    uint8_t dir_block[BLOCK_SIZE];
    memset(dir_block, 0, BLOCK_SIZE);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)dir_block;
    entry->inode = inode;
    entry->name_len = 1; // "."
    entry->file_type = EXT2_FT_DIR;
    entry->rec_len = 12 + entry->name_len;
    if (entry->rec_len % 4 != 0) {
        entry->rec_len += 4 - (entry->rec_len % 4);
    }
    memcpy(dir_block + 12, ".", 1);

    struct EXT2DirectoryEntry *entry2 = (struct EXT2DirectoryEntry *)(dir_block + entry->rec_len);
    entry2->inode = parent_inode;
    entry2->name_len = 2; // ".."
    entry2->file_type = EXT2_FT_DIR;
    entry2->rec_len = BLOCK_SIZE - entry->rec_len;
    memcpy((uint8_t*)entry2 + 12, "..", 2);
}

// Create ext
void create_ext2(void) {
    struct BlockBuffer buf;

    // Menulis fs_signature ke boot sector (blok 0)
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, fs_signature, BLOCK_SIZE);
    write_blocks(&buf, BOOT_SECTOR, 1);

    // Inisialisasi Superblock
    memset(&superblock, 0, sizeof(superblock)); // clear superblock
    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;
    superblock.s_r_blocks_count = 0; // Kemungkinan ga dipake
    uint32_t blocks_used_per_group = 1 + 1 + INODES_TABLE_BLOCK_COUNT; // 18
    superblock.s_free_blocks_count = superblock.s_blocks_count - (blocks_used_per_group * GROUPS_COUNT + 4);
    superblock.s_free_inodes_count = superblock.s_inodes_count - 1;
    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 2;
    uint32_t blockPerGroup = 1024;
    superblock.s_blocks_per_group = blockPerGroup;
    superblock.s_frags_per_group = 0; // Kemungkinan ga dipake
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_prealloc_blocks = 0; //  prealloc block
    superblock.s_prealloc_dir_blocks = 0; // prealloc dir block

    // Menulis superblock ke block 1
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &superblock, sizeof(superblock));
    write_blocks(&buf, 1, 1);

    // Inisialisasi BGDT
    memset(&bgdt, 0, sizeof(bgdt));
    for (uint32_t i = 0; i < GROUPS_COUNT; i++) {
        bgdt.table[i].bg_block_bitmap = 3 + i * blockPerGroup;
        bgdt.table[i].bg_inode_bitmap = bgdt.table[i].bg_block_bitmap + 1;
        bgdt.table[i].bg_inode_table = bgdt.table[i].bg_inode_bitmap + 1;

        if (i == 0) { // Untuk block group 0
            bgdt.table[i].bg_free_blocks_count = blockPerGroup - 22;
            bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP - 1;
            bgdt.table[i].bg_used_dirs_count = 1;
        } else { // untuk block group 1 - 7
            bgdt.table[i].bg_free_blocks_count = blockPerGroup - blocks_used_per_group;
            bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP;
            bgdt.table[i].bg_used_dirs_count = 0;
        }

        bgdt.table[i].bg_pad = 0; // padding 0 karena structnya sizenya udah 32
        memset(bgdt.table[i].bg_reserved, 0, sizeof(bgdt.table[i].bg_reserved));
    }

    // Menulis BGDT ke block 2
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &bgdt, sizeof(bgdt));
    write_blocks(&buf, 2, 1);

    // Inisialisasi block bitmap, inode bitmap, dan root directory
    for (uint32_t i = 0; i < GROUPS_COUNT; i++) {
        // Inisialisasi block bitmap
        memset(buf.buf, 0, BLOCK_SIZE);

        uint32_t used_blocks = blocks_used_per_group;
        if (i == 0) {
            used_blocks += 4;
        }
        for (uint32_t b = 0; b < used_blocks; b++) {
            uint32_t byte_index = b / 8;
            uint8_t bit_index = b % 8;
            buf.buf[byte_index] |= (1 << bit_index);
        }
        write_blocks(&buf, bgdt.table[i].bg_block_bitmap, 1);

        // Inisialisasi inode bitmap
        memset(&buf, 0, BLOCK_SIZE);
        if (i == 0) {
            buf.buf[0] = 0x02; // untuk block group 1 yang inode kedua udah dipakai
        }
        write_blocks(&buf, bgdt.table[i].bg_inode_bitmap, 1);

        // Inisialisasi root inode dan direktori di block group 0
        if (i == 0) {
            struct EXT2Inode root_inode;
            memset(&root_inode, 0, sizeof(root_inode));
            root_inode.i_mode = EXT2_S_IFDIR;
            root_inode.i_size = BLOCK_SIZE;
            root_inode.i_blocks = 1;
            root_inode.i_block[0] = bgdt.table[i].bg_inode_table + INODES_TABLE_BLOCK_COUNT; // letak blocknya tepat setelah table inode

            memset(buf.buf, 0, BLOCK_SIZE);
            memcpy(buf.buf, &root_inode, sizeof(root_inode));
            write_blocks(&buf, bgdt.table[i].bg_inode_table, 1);

            // Membuat direktori root dengan entry '.' dan '..'
            memset(buf.buf, 0, BLOCK_SIZE);
            init_directory_table(&root_inode, 2, 2);
            write_blocks(&buf, root_inode.i_block[0], 1);
        }
    }

    // // update (sebenarnya udah di state di awal sih)
    // superblock.s_free_blocks_count = superblock.s_blocks_count - (19 * GROUPS_COUNT + 4);
    // superblock.s_free_inodes_count = superblock.s_inodes_count - 1;  // inode root sudah dipakai di group 0

    // memset(&buf, 0, sizeof(buf));
    // memcpy(buf.buf, &superblock, sizeof(superblock));
    // write_blocks(&buf, 1, 1);
}

// Inisialisasi sistem
void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2(); // kalau kosong, buat filesystem baru
    } else {
        struct BlockBuffer buf;

        // Baca SuperBlock
        read_blocks(&buf, 1, 1); // Ini baca dari block 1
        memcpy(&superblock, buf.buf, sizeof(struct EXT2Superblock));

        // Baca Group Descriptor Table (BGDT)
        read_blocks(&buf, 2, 1);
        memcpy(&bgdt, buf.buf, sizeof(struct EXT2BlockGroupDescriptorTable));
    }
}