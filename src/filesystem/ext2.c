#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "header/driver/disk.h"

static struct EXT2Superblock superblock; // Static for superBlock
static struct EXT2BlockGroupDescriptorTable bgdt; // Static for Block Group Descriptor Table
static struct BlockBuffer buf;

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
    memset(&buf, 0, BLOCK_SIZE);
    read_blocks(&buf, BOOT_SECTOR, 1);

    // Membandingkan seluruh isi boot sector dengan fs_signature
    return memcmp(buf.buf, fs_signature, BLOCK_SIZE) != 0;
}

// Menghitung panjang record directory entry (rec_len)
uint16_t get_entry_record_len(uint8_t name_len) {
    uint16_t len = sizeof(struct EXT2DirectoryEntry) + name_len;
    // Pembulatan ke 4 byte boundary
    if (len % 4 != 0) {
        len += (4 - (len % 4));
    }
    return len;
}

// Mengembalikan pointer ke nama file pada directory entry
char *get_entry_name(void *entry) {
    return (char *)entry + sizeof(struct EXT2DirectoryEntry);
}

// Mengembalikan pointer ke directory entry berikutnya
struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry) {
    return (struct EXT2DirectoryEntry *)((char *)entry + entry->rec_len);
}

// Create ext
void create_ext2(void) {
    // 1. Menulis fs_signature ke boot sector (blok 0)
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, fs_signature, BLOCK_SIZE);
    write_blocks(&buf, BOOT_SECTOR, 1);

    // 2. Inisialisasi superblock (block 1)
    memset(&superblock, 0, sizeof(superblock));
    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE; // 8192
    superblock.s_r_blocks_count = 0;

    //uint32_t blocksPerGroup = 1024;
    uint32_t blocks_used_per_group = 1 /* block bitmap */
                                   + 1 /* inode bitmap */
                                   + INODES_TABLE_BLOCK_COUNT; // inode table blocks

    superblock.s_free_blocks_count = superblock.s_blocks_count - (blocks_used_per_group * GROUPS_COUNT + 4);
    superblock.s_free_inodes_count = superblock.s_inodes_count - 1; // inode 1 dipakai root

    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 2; // Buat root inode
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_frags_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_prealloc_blocks = 0;
    superblock.s_prealloc_dir_blocks = 0;

    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &superblock, sizeof(superblock));
    write_blocks(&buf, 1, 1);

    // 3. Inisialisasi BGDT (block 2)
    memset(&bgdt, 0, sizeof(bgdt));
    for (uint32_t i = 0; i < GROUPS_COUNT; i++) {
        uint32_t base_block = 3 + i * BLOCKS_PER_GROUP;
        bgdt.table[i].bg_block_bitmap = base_block;
        bgdt.table[i].bg_inode_bitmap = base_block + 1;
        bgdt.table[i].bg_inode_table = base_block + 2;

        if (i == 0) {
            // Block group 0 ada tambahan superblock dan bgdt, total 22 blocks digunakan
            bgdt.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - 22;
            bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP - 1;
            bgdt.table[i].bg_used_dirs_count = 1;
        } else {
            bgdt.table[i].bg_free_blocks_count = BLOCKS_PER_GROUP - blocks_used_per_group;
            bgdt.table[i].bg_free_inodes_count = INODES_PER_GROUP;
            bgdt.table[i].bg_used_dirs_count = 0;
        }

        bgdt.table[i].bg_pad = 0;
        memset(bgdt.table[i].bg_reserved, 0, sizeof(bgdt.table[i].bg_reserved));
    }

    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &bgdt, sizeof(bgdt));
    write_blocks(&buf, 2, 1);

    // 4. Inisialisasi block bitmap dan inode bitmap untuk tiap group
    for (uint32_t i = 0; i < GROUPS_COUNT; i++) {
        // Block bitmap
        memset(buf.buf, 0, BLOCK_SIZE);

        uint32_t reserved_blocks = blocks_used_per_group;
        if (i == 0) reserved_blocks += 4; // tambahan superblock + bgdt di group 0

        for (uint32_t b = 0; b < reserved_blocks; b++) {
            uint32_t byte_index = b / 8;
            uint8_t bit_index = b % 8;
            buf.buf[byte_index] |= (1 << bit_index);
        }
        write_blocks(&buf, bgdt.table[i].bg_block_bitmap, 1);

        // Inode bitmap
        memset(buf.buf, 0, BLOCK_SIZE);
        if (i == 0) {
            buf.buf[0] |= 0x02; // inode 2 (root) dipakai
        }
        write_blocks(&buf, bgdt.table[i].bg_inode_bitmap, 1);
    }

    // 5. Inisialisasi inode table group 0 (root inode)
    for (uint32_t j = 0; j < INODES_TABLE_BLOCK_COUNT; j++) {
        memset(buf.buf, 0, BLOCK_SIZE);
        if (j == 0) {
            struct EXT2Inode *inode_ptr = (struct EXT2Inode *)(buf.buf + INODE_SIZE * 1); // inode ke-2 (index 1)

            inode_ptr->i_mode = EXT2_S_IFDIR;
            inode_ptr->i_size = BLOCK_SIZE;
            inode_ptr->i_blocks = 2;
            inode_ptr->i_block[0] = bgdt.table[0].bg_inode_table + INODES_TABLE_BLOCK_COUNT; // blok data root directory
            // field lainnya sudah zero oleh memset
        }
        write_blocks(&buf, bgdt.table[0].bg_inode_table + j, 1);
    }

    // 6. Inisialisasi direktori root ('.' dan '..')
    memset(buf.buf, 0, BLOCK_SIZE);
    struct EXT2DirectoryEntry *dot = (struct EXT2DirectoryEntry *)buf.buf;

    dot->inode = 2;
    dot->rec_len = get_entry_record_len(1);
    dot->name_len = 1;
    dot->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(dot), ".", 1);

    struct EXT2DirectoryEntry *dotdot = get_next_directory_entry(dot);
    dotdot->inode = 2;
    dotdot->rec_len = BLOCK_SIZE - dot->rec_len;
    dotdot->name_len = 2;
    dotdot->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(dotdot), "..", 2);

    uint32_t root_dir_block = bgdt.table[0].bg_inode_table + INODES_TABLE_BLOCK_COUNT;
    write_blocks(&buf, root_dir_block, 1);
}

// Inisialisasi sistem
void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2(); // kalau kosong, buat filesystem baru
    } else {
        // Baca SuperBlock
        read_blocks(&buf, 1, 1); // Ini baca dari block 1
        memcpy(&superblock, buf.buf, sizeof(struct EXT2Superblock));

        // Baca Group Descriptor Table (BGDT)
        read_blocks(&buf, 2, 1);
        memcpy(&bgdt, buf.buf, sizeof(struct EXT2BlockGroupDescriptorTable));
    }
}

// Menghitung indeks bgd
uint32_t inode_to_bgd(uint32_t inode) {
    return (inode - 1) / INODES_PER_GROUP;
}

// Menghitung indeks lokal inode
uint32_t inode_to_local(uint32_t inode) {
    return (inode - 1) % INODES_PER_GROUP;
}

// Membaca inode dari disk berdasarkan nomor inode
void read_inode(uint32_t inode_num, struct EXT2Inode *inode_out) {
    // Menghitung index block group dan posisi lokal inode
    uint32_t bgd_index = inode_to_bgd(inode_num);
    uint32_t local_index = inode_to_local(inode_num);

    // Mendapatkan block awal dari inode table
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;

    // Membaca satu block inode table
    struct BlockBuffer temporaryBuf;
    memset(&temporaryBuf, 0, BLOCK_SIZE);
    read_blocks(&temporaryBuf, inode_table_block + (local_index / INODES_PER_TABLE), 1);

    struct EXT2Inode *inode_table = (struct EXT2Inode *)temporaryBuf.buf;

    // meng-copy inode target ke output
    *inode_out = inode_table[local_index % INODES_PER_TABLE];
}

// Read directory
int8_t read_directory(struct EXT2DriverRequest* request) {
    // Validasi pointer request, buffer dan panjang nama harus valid
    if (!request || !request->buf || request->name_len == 0) {
        return -1; // Invalid request
    }

    // Validasi nomor inode parent harus valid (tidak 0 dan tidak melebihi max inode)
    uint32_t parent_inode_num = request->parent_inode;
    if (parent_inode_num == 0 || parent_inode_num > INODES_PER_GROUP * GROUPS_COUNT) {
        return -1; // Invalid parent folder
    }

    // Membaca inode parent
    struct EXT2Inode parent_inode;
    read_inode(parent_inode_num, &parent_inode);

    // Validasi inode parent harus folder
    if ((parent_inode.i_mode & EXT2_S_IFDIR) == 0) {
        return 1; // bukan folder
    }

    // Membaca block data direktori (blok pertama) ke buf
    memset(&buf, 0, BLOCK_SIZE);
    read_blocks(&buf, parent_inode.i_block[0],1);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)buf.buf;

    // Iterasi semua entry
    while ((uint8_t *)entry < buf.buf + BLOCK_SIZE && entry->inode != 0) {
        char *entry_name = get_entry_name(entry);

        if (entry->name_len == request->name_len && memcmp(entry_name, request->name, request->name_len) == 0) {
            if (entry->file_type != EXT2_FT_DIR) {
                return 1; // bukan sebagai folder
            }

            // Membaca inode folder entry
            struct EXT2Inode dir_inode;
            read_inode(entry->inode, &dir_inode);

            // Menyalin isi inode ke buffer
            memcpy(request->buf, &dir_inode, sizeof(struct EXT2Inode));
            return 0; // Sukses
        }
        entry = get_next_directory_entry(entry);
    }
    return 2; // Tidak ditemukan folder
}

// Read File
int8_t read(struct EXT2DriverRequest request) {
    // Validasi request
    if (/*!request.buf ||*/ request.buffer_size == 0 || request.name_len == 0) {
        return -1; 
    }

    // Validasi parent inode
    if (request.parent_inode == 0 || request.parent_inode > INODES_PER_GROUP * GROUPS_COUNT) {
        return -1;
    }

    // Membaca inode parent
    struct EXT2Inode parent_inode;
    read_inode(request.parent_inode, &parent_inode);

    if ((parent_inode.i_mode & EXT2_S_IFDIR) == 0) {
        return -1;
    }

    // Membaca isi block directory parent
    memset(&buf, 0, BLOCK_SIZE);
    read_blocks(&buf, parent_inode.i_block[0], 1);
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)buf.buf;

    // Melakukan iterasi ke semua entry direktori
    while ((uint8_t *)entry < buf.buf + BLOCK_SIZE && entry->inode != 0) {
        char *entry_name = get_entry_name(entry);

        if (entry->name_len == request.name_len && memcmp(entry_name, request.name, request.name_len) == 0) {
            // Ditemukan entry, cek apakah file
            if (entry->file_type != EXT2_FT_REG_FILE) {
                return 1;
            }

            // Baca inode file
            struct EXT2Inode file_inode;
            read_inode(entry->inode, &file_inode);

            // Mengecek apakah buffer cukup
            if (request.buffer_size < file_inode.i_size) {
                return 2;
            }

            // Baca data dari direct block
            uint8_t *dst = (uint8_t *)request.buf;
            uint32_t remaining = file_inode.i_size;

            for (uint32_t i = 0; i < 12 && remaining > 0; i++) {
                if (file_inode.i_block[i] == 0) {
                    break;
                }
                read_blocks(&buf, file_inode.i_block[i], 1);

                uint32_t to_copy = remaining < BLOCK_SIZE ? remaining : BLOCK_SIZE;
                memcpy(dst, buf.buf, to_copy);

                dst += to_copy;
                remaining -= to_copy;
            }
            return 0;
        }
        entry = get_next_directory_entry(entry);
    }
    return 2;
}

// Mengalokasikan inode kosong dengan mencari bitmap kosong 
uint32_t allocate_node(void) {
    struct BlockBuffer temporaryBuf;

    // Menghitung jumlah block group, inodes per group dan total dari inode
    uint32_t groups_count = superblock.s_blocks_count / superblock.s_blocks_per_group;
    uint32_t inodes_per_group = superblock.s_inodes_per_group;
    uint32_t total_inodes = superblock.s_inodes_count;

    // Itereasi tiap block group
    for (uint32_t i = 0; i < groups_count; i++) {
        // Membaca block inode bitmap dari block group
        memset(&temporaryBuf, 0, BLOCK_SIZE);
        uint32_t inode_bitmap_block = bgdt.table[i].bg_inode_bitmap;
        read_blocks(&temporaryBuf, inode_bitmap_block, 1);

        // Menghitung jumlah inode valid
        uint32_t remaining_inodes = total_inodes - i * inodes_per_group;
        uint32_t inodes_this_group = (remaining_inodes < inodes_per_group) ? remaining_inodes : inodes_per_group;

        // Mencari bit kosong pada inode bitmap
        for (uint32_t j = 0; j < inodes_this_group; j++) {
            uint32_t byte_index = j / 8;
            uint32_t bit_index = j % 8;

            if ((temporaryBuf.buf[byte_index] & (1 << bit_index)) == 0) {
                // Menandai bit inode ini sudah dipakai
                temporaryBuf.buf[byte_index] |= (1 << bit_index);
                write_blocks(&temporaryBuf, inode_bitmap_block, 1);

                // Menghitung nomor inode global
                uint32_t inode_global_num = i * inodes_per_group + j + 1;

                // Update free inode count di bgdt
                bgdt.table[i].bg_free_inodes_count--;
                memset(&temporaryBuf, 0, BLOCK_SIZE);
                memcpy(temporaryBuf.buf, &bgdt, sizeof(bgdt));
                write_blocks(&temporaryBuf, 2, 1);

                // Update free inode count di superblock
                memset(&temporaryBuf, 0, BLOCK_SIZE);
                memcpy(temporaryBuf.buf, &superblock, sizeof(superblock));
                write_blocks(&temporaryBuf, 1, 1);

                return inode_global_num;
            }
        }
    }
    return 0; // Semua inode sudah terpakai
}

void allocate_node_blocks(void *data, struct EXT2Inode *inode, uint32_t inode_num) {
    uint32_t blocks_needed = (inode->i_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    uint32_t blocks_allocated = 0;

    uint32_t bgd_index = inode_to_bgd(inode_num);
    struct BlockBuffer bitmap_buf;

    // Membaca block bitmap
    read_blocks(&bitmap_buf, bgdt.table[bgd_index].bg_block_bitmap, 1);

    // 21 block sudah digunakan
    uint32_t metadata_block_limit = 22;
    
    for (uint32_t i = 0; i < BLOCKS_PER_GROUP && blocks_allocated < blocks_needed; i++) {
        // Skip blok metadata hanya untuk group 0
        if (i < metadata_block_limit) {
            if (bgd_index == 0) {
                continue; // jangan alokasikan blok metadata
            }
        }

        uint32_t byte_idx = i / 8;
        uint8_t bit_idx = i % 8;

        if (!(bitmap_buf.buf[byte_idx] & (1 << bit_idx))) {
            // Tandai blok sebagai terpakai di bitmap
            bitmap_buf.buf[byte_idx] |= (1 << bit_idx);

            uint32_t block_num = bgd_index * BLOCKS_PER_GROUP + i;
            inode->i_block[blocks_allocated++] = block_num;

            // Tulis data jika ada
            if (data) {
                uint32_t offset_in_source_data = (blocks_allocated - 1) * BLOCK_SIZE; // Offset di dalam buffer 'data' milik caller
                uint32_t bytes_to_write_this_block = inode->i_size - offset_in_source_data;
                if (bytes_to_write_this_block > BLOCK_SIZE) {
                    bytes_to_write_this_block = BLOCK_SIZE;
                }

                // Bersihkan buffer global
                memset(buf.buf, 0, BLOCK_SIZE);
                // Salin data
                memcpy(buf.buf, (uint8_t *)data + offset_in_source_data, bytes_to_write_this_block);
                // Panggil write_blocks dengan pointer ke struct BlockBuffer global
                write_blocks(&buf, block_num, 1);
            }
        }
    }

    write_blocks(&bitmap_buf, bgdt.table[bgd_index].bg_block_bitmap, 1);

    // Update free block count di BGDT dan superblock, tulis ulang ke disk
    bgdt.table[bgd_index].bg_free_blocks_count -= blocks_allocated;
    superblock.s_free_blocks_count -= blocks_allocated;

    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &bgdt, sizeof(bgdt));
    write_blocks(&buf, 2, 1);  // BGDT ke block 2

    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, &superblock, sizeof(superblock));
    write_blocks(&buf, 1, 1);  // superblock ke block 1

    // Reset sisa i_block ke 0 supaya tidak ada blok sampah
    for (uint32_t j = blocks_allocated; j < 15; j++) {
        inode->i_block[j] = 0;
    }
}

// Menyimpan inode yang sudah di-update ke disk
void sync_node(struct EXT2Inode *inode, uint32_t inode_num) {
    uint32_t bgd_idx = inode_to_bgd(inode_num);
    uint32_t local_idx = inode_to_local(inode_num);

    struct BlockBuffer temporaryBuf;
    memset(&temporaryBuf, 0, BLOCK_SIZE);

    read_blocks(&temporaryBuf, bgdt.table[bgd_idx].bg_inode_table + (local_idx / INODES_PER_TABLE), 1);
    
    struct EXT2Inode *inode_table = (struct EXT2Inode *)temporaryBuf.buf;
    inode_table[local_idx % INODES_PER_TABLE] = *inode;

    write_blocks(&temporaryBuf, bgdt.table[bgd_idx].bg_inode_table + (local_idx / INODES_PER_TABLE), 1);
}

void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    memset(buf.buf, 0, BLOCK_SIZE);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)buf.buf;
    entry->inode = inode;
    entry->rec_len = get_entry_record_len(1);
    entry->name_len = 1;
    entry->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(entry), ".", 1);

    struct EXT2DirectoryEntry *entry2 = (struct EXT2DirectoryEntry *)(buf.buf + entry->rec_len);
    entry2->inode = parent_inode;
    entry2->rec_len = BLOCK_SIZE - entry->rec_len;
    entry2->name_len = 2;
    entry2->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(entry2), "..", 2);

    write_blocks(&buf, node->i_block[0], 1);
}


int8_t write(struct EXT2DriverRequest *request) {
    // Validasi request
    if (!request || !request->name || request->name_len == 0 || !request->buf) {
        return -1; // invalid request;
    }

    if (!request->is_directory && request->buffer_size > 0 && !request->buf) {
        return -1; // buffer untuk file tidak ada
    }

    // Validasi parent inode
    if (request->parent_inode == 0 || request->parent_inode > INODES_PER_GROUP * GROUPS_COUNT) {
        return 2; // Invalid parent folder
    }

    struct EXT2Inode parent_inode;
    read_inode(request->parent_inode, &parent_inode);
    if ((parent_inode.i_mode & EXT2_S_IFDIR) == 0) {
        return 2; // parent bukan direktori
    }

    // Mengecek apakah entry dengan nama sama sudah ada atau belum
    // Note: ini read sama read_directory akan memberikan return error jika request->buf == NULL atau saat request->buffer_size = 0
    int8_t exists = read_directory(request);
    if (exists == 0) {
        return 1; // Sudah ada entry dengan nama sama
    }

    exists = read(*request);
    if (exists == 0) {
        return 1; // Sudah ada entry dengan nama sama
    }

    // Alokasi inode baru
    uint32_t new_inode_num = allocate_node();
    if (new_inode_num == 0) {
        return -1; // Gagal alokasi inode
    }

    // Membaca inode baru yang dialokasikan
    struct EXT2Inode new_inode;
    memset(&new_inode, 0, sizeof(struct EXT2Inode));
    read_inode(new_inode_num, &new_inode);

    // Set mode dan ukuran inode sesuai file/direktori
    if (request->is_directory) {
        new_inode.i_mode = EXT2_S_IFDIR;
        new_inode.i_size = BLOCK_SIZE;
        new_inode.i_blocks = 1;

        // Alokasi block dan inisialisasi isi direktori
        allocate_node_blocks(NULL, &new_inode, new_inode_num);
        if (new_inode.i_block[0] == 0) { // Gagal alokasi blok
            // TODO : Implementasi dealokasi inode
            return -1; // Gagal alokasi blok untuk direktori
        }
        init_directory_table(&new_inode, new_inode_num, request->parent_inode);
    } else {
        new_inode.i_mode = EXT2_S_IFREG;
        new_inode.i_size = request->buffer_size;
        new_inode.i_blocks = (request->buffer_size + BLOCK_SIZE - 1) /BLOCK_SIZE;

        if (new_inode.i_size == 0) {
            new_inode.i_blocks = 0; // File kosong tidak memakai blok data
        } else {
            new_inode.i_blocks = (new_inode.i_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
        }

        if (new_inode.i_blocks > 0) {
            allocate_node_blocks(request->buf, &new_inode, new_inode_num);
        }
    }

    // Sinkronisasi inode baru ke disk
    sync_node(&new_inode, new_inode_num);

    struct BlockBuffer dir_buf;
    read_blocks(&dir_buf, parent_inode.i_block[0], 1);

    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry;

    while (offset < BLOCK_SIZE) {
        entry = (struct EXT2DirectoryEntry *)(dir_buf.buf + offset);

        if (offset + entry->rec_len == BLOCK_SIZE) {
            break;
        }

        offset += entry->rec_len;
    }

    uint16_t new_entry_len = get_entry_record_len(request->name_len);

    uint16_t original_rec_len = entry->rec_len; // Ini yang recordnya masih nyisa banyak
    uint16_t actual_entry_len = get_entry_record_len(entry->name_len); // Ini size aslinya

    if (original_rec_len < actual_entry_len + new_entry_len){
        return 3; // Penuh
    }

    uint16_t remaining = original_rec_len - actual_entry_len;
    entry->rec_len = actual_entry_len;

    // Membuat entry baru setelah entry terakhir
    struct EXT2DirectoryEntry *new_entry = (struct EXT2DirectoryEntry *)(dir_buf.buf + offset + actual_entry_len);

    // Set isi entry baru
    new_entry->inode = new_inode_num;
    new_entry->rec_len = remaining;
    new_entry->name_len = request->name_len;
    new_entry->file_type = request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE;

    memcpy((uint8_t *)new_entry + sizeof(struct EXT2DirectoryEntry), request->name, request->name_len);

    write_blocks(&dir_buf, parent_inode.i_block[0], 1);

    // Sinkronisasi inode direktori induk ke disk
    sync_node(&parent_inode, request->parent_inode);

    return 0; // Berhasil geng
}