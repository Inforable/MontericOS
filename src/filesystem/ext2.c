#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "header/driver/disk.h"

static struct EXT2Superblock superblock; // Static for superBlock
static struct EXT2BlockGroupDescriptorTable bgdt; // Static for Block Group Descriptor Table
// static struct BlockBuffer buf;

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

// Mengembalikan pointer ke nama file pada directory entry
char *get_entry_name(void *entry) {
    return (char *)entry + sizeof(struct EXT2DirectoryEntry);
}

struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset) {
	return (struct EXT2DirectoryEntry *)((uint8_t *)ptr + offset);
};

// Mengembalikan pointer ke directory entry berikutnya
struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry) {
    return (struct EXT2DirectoryEntry *)((char *)entry + entry->rec_len);
}

// Menghitung panjang record directory entry (rec_len)
uint16_t get_entry_record_len(uint8_t name_len) {
    // EXT2 spec: rec_len is 8 (header) + name_len, rounded up to 4-byte boundary
    return ((8 + name_len + 3) & ~3);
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
    struct BlockBuffer tempBuf;
    memset(tempBuf.buf, 0, BLOCK_SIZE);
    read_blocks(tempBuf.buf, inode_table_block + (local_index / INODES_PER_TABLE), 1);

    struct EXT2Inode *inode_table = (struct EXT2Inode *)tempBuf.buf;

    // meng-copy inode target ke output
    *inode_out = inode_table[local_index % INODES_PER_TABLE];
}

void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    struct BlockBuffer tempBuf;
    memset(tempBuf.buf, 0, BLOCK_SIZE);

    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)tempBuf.buf;
    entry->inode = inode;
    entry->rec_len = get_entry_record_len(1);
    entry->name_len = 1;
    entry->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(entry), ".", 1);

    struct EXT2DirectoryEntry *entry2 = (struct EXT2DirectoryEntry *)(tempBuf.buf + entry->rec_len);
    entry2->inode = parent_inode;
    entry2->rec_len = BLOCK_SIZE - entry->rec_len;
    entry2->name_len = 2;
    entry2->file_type = EXT2_FT_DIR;
    memcpy(get_entry_name(entry2), "..", 2);

    write_blocks(tempBuf.buf, node->i_block[0], 1);

    // update metadata
    uint32_t bgd_index = inode_to_bgd(inode);
    superblock.s_free_inodes_count--;
    bgdt.table[bgd_index].bg_free_inodes_count--;
    bgdt.table[bgd_index].bg_used_dirs_count++;

    // update inode yang dioper
    node->i_blocks = (BLOCK_SIZE / 512);
    node->i_size = BLOCK_SIZE;

    sync_node(node, inode);
}

// HARUS 0-BASED INDEXING
void write_to_bitmap(struct BlockBuffer *bitmap, uint32_t local_block){
    uint8_t bitmap_byte = local_block / 8;
	uint8_t data_byte = bitmap->buf[bitmap_byte];
	uint8_t bitmap_bit = (local_block % 8);
	data_byte |= (0x1 << bitmap_bit);
	bitmap->buf[bitmap_byte] = data_byte;
}

// HARUS 0-BASED INDEXING
void mark_block_free(struct BlockBuffer *bitmap, uint32_t local_block){
    uint8_t bitmap_byte = local_block / 8;
	uint8_t bitmap_bit = local_block % 8;
	bitmap->buf[bitmap_byte] &= ~(1 << bitmap_bit);
}

// HARUS 0-BASED INDEXING
void mark_inode_free(struct BlockBuffer *bitmap, uint32_t local_inode){
	uint32_t idx  = local_inode;
	uint32_t byte = idx / 8;
	uint8_t  bit  = idx % 8;
	uint8_t mask = ~(1u << bit);
	bitmap->buf[byte] &= mask;
}

bool if_dir_exist(uint32_t inode){
	if (inode > INODES_PER_GROUP*GROUPS_COUNT
    || inode == 0) return false;

	uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_idx = inode_to_local(inode); // Ini 0-based lokal indeks
    uint32_t i_table_entry_offset = local_idx / INODES_PER_TABLE; // Offset blok dalam tabel inode grup ini
    uint32_t i_t_inode_entry = local_idx % INODES_PER_TABLE; // Indeks inode

	struct BlockBuffer inode_table;
    memset(inode_table.buf, 0, BLOCK_SIZE);

	read_blocks(inode_table.buf, bgdt.table[bgd_index].bg_inode_table + i_table_entry_offset, 1);
	
	struct EXT2Inode* inode_table_ptr = (struct EXT2Inode*) inode_table.buf;
	inode_table_ptr += i_t_inode_entry;

	return ((inode_table_ptr->i_mode & 0xF000) == EXT2_S_IFDIR);
}

/**
 * Mencari entri direktori dalam satu blok data.
 * Mengembalikan nomor inode jika ditemukan, atau 0 jika tidak.
 * Mengupdate is_valid_file jika nama cocok tetapi tipe file EXT2_FT_UNKNOWN.
 */
uint32_t search_entries_in_block(
    struct BlockBuffer *data_block, 
    struct EXT2DriverRequest* request, 
    bool *is_valid_file){
    if (!data_block || !request || !is_valid_file) {
        return 0;
    }

    uint32_t byte_idx = 0;
    struct EXT2DirectoryEntry* entry;

    while (byte_idx < BLOCK_SIZE) {
        // Dapatkan pointer ke entri saat ini berdasarkan offset byte_idx dari awal buffer
        entry = (struct EXT2DirectoryEntry*) (data_block->buf + byte_idx);

        // Jika rec_len adalah 0, itu bisa menandakan akhir dari entri yang valid
        // atau blok yang tidak sepenuhnya terisi dan sisa byte di-nolkan.
        // Atau jika inode 0, entri tidak digunakan.
        if (entry->rec_len == 0) {
            break; // Keluar dari loop jika tidak ada entri valid lagi
        }

        if (entry->inode == 0) {
            // Ini adalah entri kosong, bisa jadi akhir dari daftar entri yang valid
            // atau entri yang sudah dihapus. Kita bisa lewati ini.
            byte_idx += entry->rec_len;
            continue;
        }

        // Pastikan name_len dari request cocok dengan name_len dari entri
        if (entry->name_len == request->name_len) {
            // Bandingkan nama file
            // dan mengembalikan char* ke nama file yang sebenarnya.
            if (memcmp(request->name, get_entry_name(entry), request->name_len) == 0) {
                // Nama cocok, sekarang periksa tipe file
                if ((request->is_directory && entry->file_type == EXT2_FT_DIR) ||
                    (!request->is_directory && entry->file_type == EXT2_FT_REG_FILE)) {
                    // Tipe file juga cocok
                    return entry->inode; // Kembalikan nomor inode
                } else if (entry->file_type == EXT2_FT_UNKNOWN) {
                    // Nama cocok, tapi tipe file tidak diketahui
                    // Set *is_valid_file ke false 
                    // atau ke nilai spesifik yang menandakan "unknown" jika tipe bool tidak cukup.
                    // Untuk bool, false biasanya menandakan masalah atau ketidakcocokan.
                    *is_valid_file = false; // Atau bisa juga nilai enum khusus jika bool tidak cukup
                    return entry->inode; // Kembalikan inode, pemanggil bisa cek is_valid_file
                }
                // Jika nama cocok tapi tipe tidak cocok (dan bukan UNKNOWN), lanjutkan pencarian
            }
        }

        // Pindah ke entri direktori berikutnya
        // Pastikan rec_len > 0 untuk menghindari infinite loop jika data korup
        if (entry->rec_len < sizeof(struct EXT2DirectoryEntry)) {
             // rec_len terlalu kecil, indikasi korupsi atau akhir yang tidak standar
            break;
        }
        byte_idx += entry->rec_len;
    }

    return 0; // Entri tidak ditemukan di blok ini
}

uint32_t find_entry_inode(struct EXT2DriverRequest* request, bool *is_valid_file){
    if (!request || !is_valid_file || request->parent_inode == 0) {
        if (is_valid_file) *is_valid_file = false;
        return 0; // Invalid request or parent inode
    }

    *is_valid_file = true; // Default assumption

    struct EXT2Inode parent_inode_data;
    read_inode(request->parent_inode, &parent_inode_data);

    // Jika parent bukan direktori atau tidak ada i_blocks (belum dialokasikan)
    if (((parent_inode_data.i_mode & 0xF000) != EXT2_S_IFDIR) || parent_inode_data.i_blocks == 0) {
        *is_valid_file = false;
        return 0;
    }

    struct BlockBuffer dir_block_buffer; // Buffer untuk membaca blok data direktori
    struct BlockBuffer indirect_block_buffer_1; // Buffer untuk membaca blok indirect tingkat 1
    struct BlockBuffer indirect_block_buffer_2; // Buffer untuk membaca blok indirect tingkat 2
    struct BlockBuffer indirect_block_buffer_3; // Buffer untuk membaca blok indirect tingkat 3

    memset(dir_block_buffer.buf ,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_1.buf,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_2.buf,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_3.buf,0x0,BLOCK_SIZE);

    uint32_t found_inode_num = 0;
    const uint32_t pointers_per_block = BLOCK_SIZE / sizeof(uint32_t);

    // 1. Direct Blocks
    for (int i = 0; i < EXT2_NDIR_BLOCKS; i++) {
        if (parent_inode_data.i_block[i] == 0) {
            continue; // Blok tidak dialokasikan
        }
        read_blocks(dir_block_buffer.buf, parent_inode_data.i_block[i], 1);
        found_inode_num = search_entries_in_block(&dir_block_buffer, request, is_valid_file);
        if (found_inode_num != 0) {
            return found_inode_num;
        }
    }

    // 2. Single Indirect Block (parent_inode_data.i_block[EXT2_IND_BLOCK] atau i_block[12])
    if (parent_inode_data.i_block[EXT2_IND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_1.buf, parent_inode_data.i_block[EXT2_IND_BLOCK], 1);
        uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;

        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl1_pointers[i] == 0) {
                continue;
            }
            read_blocks(dir_block_buffer.buf, lvl1_pointers[i], 1);
            found_inode_num = search_entries_in_block(&dir_block_buffer, request, is_valid_file);
            if (found_inode_num != 0) {
                return found_inode_num;
            }
        }
    }

    // 3. Double Indirect Block (parent_inode_data.i_block[EXT2_DIND_BLOCK] atau i_block[13])
    if (parent_inode_data.i_block[EXT2_DIND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_2.buf, parent_inode_data.i_block[EXT2_DIND_BLOCK], 1);
        uint32_t *lvl2_pointers = (uint32_t *)indirect_block_buffer_2.buf;

        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl2_pointers[i] == 0) {
                continue;
            }
            read_blocks(indirect_block_buffer_1.buf, lvl2_pointers[i], 1); // Baca blok indirect tingkat 1
            uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;

            for (uint32_t j = 0; j < pointers_per_block; j++) {
                if (lvl1_pointers[j] == 0) {
                    continue;
                }
                read_blocks(dir_block_buffer.buf, lvl1_pointers[j], 1); // Baca blok data
                found_inode_num = search_entries_in_block(&dir_block_buffer, request, is_valid_file);
                if (found_inode_num != 0) {
                    return found_inode_num;
                }
            }
        }
    }

    // 4. Triple Indirect Block (parent_inode_data.i_block[EXT2_TIND_BLOCK] atau i_block[14])
    if (parent_inode_data.i_block[EXT2_TIND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_3.buf, parent_inode_data.i_block[EXT2_TIND_BLOCK], 1);
        uint32_t *lvl3_pointers = (uint32_t *)indirect_block_buffer_3.buf;

        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl3_pointers[i] == 0) {
                continue;
            }
            read_blocks(indirect_block_buffer_2.buf, lvl3_pointers[i], 1); // Baca blok indirect tingkat 2
            uint32_t *lvl2_pointers = (uint32_t *)indirect_block_buffer_2.buf;

            for (uint32_t j = 0; j < pointers_per_block; j++) {
                if (lvl2_pointers[j] == 0) {
                    continue;
                }
                read_blocks(indirect_block_buffer_1.buf, lvl2_pointers[j], 1); // Baca blok indirect tingkat 1
                uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;

                for (uint32_t k = 0; k < pointers_per_block; k++) {
                    if (lvl1_pointers[k] == 0) {
                        continue;
                    }
                    read_blocks(dir_block_buffer.buf, lvl1_pointers[k], 1); // Baca blok data
                    found_inode_num = search_entries_in_block(&dir_block_buffer, request, is_valid_file);
                    if (found_inode_num != 0) {
                        return found_inode_num;
                    }
                }
            }
        }
    }

    *is_valid_file = false; // Jika sampai sini, berarti tidak ditemukan
    return 0; // Tidak ditemukan
}

uint8_t write_to_dir_table(
    uint32_t parent_inode,
    struct EXT2DirectoryEntry* new_entry,
    const char* new_entry_name            // String nama
) {
    if (parent_inode == 0 || !new_entry || !new_entry_name || new_entry->name_len == 0) {
        return 3; // Invalid parameters
    }

    struct EXT2Inode parent_inode_data;
    read_inode(parent_inode, &parent_inode_data);

    if (((parent_inode_data.i_mode & 0xF000) != EXT2_S_IFDIR)) {
        return 1; // Parent bukan direktori
    }
    // Jika parent_inode_data.i_blocks == 0, berarti direktori kosong dan belum punya blok data.
    // Ini kasus khusus yang perlu ditangani dengan alokasi blok pertama.
    // Untuk sekarang, kita asumsikan direktori setidaknya punya satu blok jika i_blocks > 0,
    // atau kita akan gagal jika i_blocks == 0 dan tidak ada logika alokasi.
    // Untuk penyederhanaan, jika i_blocks == 0, kita anggap tidak ada ruang (perlu alokasi baru).

    struct BlockBuffer dir_block_buffer; // Buffer untuk R/W blok data direktori
    
    // Buffer untuk blok-blok indirect (hanya untuk membaca, tidak dimodifikasi di sini)
    struct BlockBuffer indirect_block_buffer_1; 
    struct BlockBuffer indirect_block_buffer_2;
    struct BlockBuffer indirect_block_buffer_3;

    memset(dir_block_buffer.buf ,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_1.buf,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_2.buf,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_3.buf,0x0,BLOCK_SIZE);


    uint16_t required_len_for_new_entry = get_entry_record_len(new_entry->name_len);
    const uint32_t pointers_per_block = BLOCK_SIZE / sizeof(uint32_t);

    // Fungsi helper internal untuk mencoba menulis ke satu blok data
    // Mengembalikan true jika berhasil ditulis, false jika tidak ada ruang di blok ini.
    // block_num_on_disk adalah nomor blok absolut yang sedang diproses.
    bool try_write_in_data_block(uint32_t block_num_on_disk) {
        read_blocks(dir_block_buffer.buf, block_num_on_disk, 1);
        uint32_t byte_idx = 0;
        struct EXT2DirectoryEntry* current_disk_entry;

        while (byte_idx < BLOCK_SIZE) {
            current_disk_entry = (struct EXT2DirectoryEntry*)(dir_block_buffer.buf + byte_idx);

            if (current_disk_entry->inode == 0 || current_disk_entry->rec_len == 0) {
                // Jika inode 0, ini adalah entri kosong yang bisa dipakai jika rec_len cukup.
                // Atau ini adalah akhir dari daftar entri yang valid.
                // Jika rec_len cukup untuk new_entry, kita bisa pakai ini.
                // Ini adalah kasus penambahan di akhir atau penggunaan entri yang sudah dihapus (jika inode=0).
                if (current_disk_entry->rec_len == 0) { // Akhir blok atau blok kosong
                    if (BLOCK_SIZE - byte_idx >= required_len_for_new_entry) {
                         // Jika ini entri pertama (byte_idx=0) atau current_disk_entry->inode == 0
                         // dan current_disk_entry->rec_len mengindikasikan sisa blok
                         // Ini lebih kompleks, mari fokus pada splitting dulu.
                         // Untuk sekarang, jika inode == 0 dan rec_len == 0, anggap akhir.
                         break;
                    } else {
                        break; // Tidak cukup ruang di sisa blok
                    }
                }
                // Jika inode == 0 tapi rec_len != 0, ini adalah entri kosong yang bisa dipakai
                if (current_disk_entry->rec_len >= required_len_for_new_entry) {
                    // Cukup ruang, gunakan entri ini
                    current_disk_entry->inode     = new_entry->inode;
                    current_disk_entry->name_len  = new_entry->name_len;
                    current_disk_entry->file_type = new_entry->file_type;
                    // rec_len tetap sama (menggunakan seluruh ruang entri kosong ini)
                    // atau bisa disesuaikan jika ingin membuat entri kosong lagi setelahnya.
                    // Untuk sederhana, kita gunakan seluruhnya.
                    // Jika ingin lebih optimal, set rec_len ke required_len_for_new_entry
                    // dan buat entri kosong baru setelahnya jika ada sisa.
                    // current_disk_entry->rec_len = required_len_for_new_entry; // Jika ingin optimal
                    memset(get_entry_name(current_disk_entry), 0, 255); //kosongin dulu
                    memcpy(get_entry_name(current_disk_entry), new_entry_name, new_entry->name_len);
                    write_blocks(dir_block_buffer.buf, block_num_on_disk, 1);
                    return true; // Sukses
                }

            } else { // Entri yang digunakan (inode != 0)
                 uint16_t actual_len_of_current_entry = get_entry_record_len(current_disk_entry->name_len);
                // Cek apakah entri saat ini bisa di-split
                if ((current_disk_entry->rec_len - actual_len_of_current_entry) >= required_len_for_new_entry) {
                    uint16_t original_rec_len_of_current = current_disk_entry->rec_len;
                    current_disk_entry->rec_len = actual_len_of_current_entry; // Kecilkan entri saat ini

                    // Lokasi untuk entri baru
                    struct EXT2DirectoryEntry* new_disk_location =
                        (struct EXT2DirectoryEntry*)(dir_block_buffer.buf + byte_idx + current_disk_entry->rec_len);

                    new_disk_location->inode     = new_entry->inode;
                    new_disk_location->name_len  = new_entry->name_len;
                    new_disk_location->file_type = new_entry->file_type;
                    new_disk_location->rec_len   = original_rec_len_of_current - current_disk_entry->rec_len;
                    memcpy(get_entry_name(new_disk_location), new_entry_name, new_entry->name_len);

                    write_blocks(dir_block_buffer.buf, block_num_on_disk, 1);
                    return true; // Sukses
                }
            }
            
            // Pindah ke entri berikutnya
            // Pastikan rec_len valid untuk mencegah loop tak terbatas
            if (current_disk_entry->rec_len < sizeof(struct EXT2DirectoryEntry) && current_disk_entry->inode != 0) {
                return false; // Korupsi data, rec_len terlalu kecil
            }
            if (current_disk_entry->rec_len == 0 && current_disk_entry->inode != 0) { // Seharusnya tidak terjadi
                return false;
            }

            byte_idx += current_disk_entry->rec_len;
        }
        return false; // Tidak ada ruang di blok ini dengan metode splitting/reuse
    }

    // 1. Iterasi Direct Blocks
    for (int i = 0; i < EXT2_NDIR_BLOCKS; i++) {
        if (parent_inode_data.i_block[i] == 0) {
            // Jika kita mengizinkan alokasi blok baru, ini adalah kandidat.
            // Untuk sekarang, skip.
            continue;
        }
        if (try_write_in_data_block(parent_inode_data.i_block[i])) {
            sync_node(&parent_inode_data, parent_inode);
            return 0; // Sukses
        }
    }

    // 2. Iterasi Single Indirect Block
    if (parent_inode_data.i_block[EXT2_IND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_1.buf, parent_inode_data.i_block[EXT2_IND_BLOCK], 1);
        uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl1_pointers[i] == 0) continue;
            if (try_write_in_data_block(lvl1_pointers[i])) return 0;
        }
    }

    // 3. Iterasi Double Indirect Block
    if (parent_inode_data.i_block[EXT2_DIND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_2.buf, parent_inode_data.i_block[EXT2_DIND_BLOCK], 1);
        uint32_t *lvl2_pointers = (uint32_t *)indirect_block_buffer_2.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl2_pointers[i] == 0) continue;
            read_blocks(indirect_block_buffer_1.buf, lvl2_pointers[i], 1);
            uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;
            for (uint32_t j = 0; j < pointers_per_block; j++) {
                if (lvl1_pointers[j] == 0) continue;
                if (try_write_in_data_block(lvl1_pointers[j])) return 0;
            }
        }
    }

    // 4. Iterasi Triple Indirect Block
    if (parent_inode_data.i_block[EXT2_TIND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_3.buf, parent_inode_data.i_block[EXT2_TIND_BLOCK], 1);
        uint32_t *lvl3_pointers = (uint32_t *)indirect_block_buffer_3.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl3_pointers[i] == 0) continue;
            read_blocks(indirect_block_buffer_2.buf, lvl3_pointers[i], 1);
            uint32_t *lvl2_pointers = (uint32_t *)indirect_block_buffer_2.buf;
            for (uint32_t j = 0; j < pointers_per_block; j++) {
                if (lvl2_pointers[j] == 0) continue;
                read_blocks(indirect_block_buffer_1.buf, lvl2_pointers[j], 1);
                uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;
                for (uint32_t k = 0; k < pointers_per_block; k++) {
                    if (lvl1_pointers[k] == 0) continue;
                    if (try_write_in_data_block(lvl1_pointers[k])) return 0;
                }
            }
        }
    }

    // Jika sampai sini, tidak ada ruang ditemukan di blok yang sudah ada.
    // Di sini seharusnya ada logika untuk mengalokasikan blok baru jika diperlukan.
    return 2; // Tidak ada ruang ditemukan
}

static uint8_t search_and_mark_entry_deleted_in_block(
    struct BlockBuffer *data_block_buffer,
    uint32_t entry_inode_to_delete,
    uint32_t block_num_on_disk
) {
    if (!data_block_buffer) return 2;

    uint32_t byte_idx = 0;
    struct EXT2DirectoryEntry* current_entry;
    struct EXT2DirectoryEntry* prev_entry = NULL; // Untuk optimasi penggabungan nanti

    while (byte_idx < BLOCK_SIZE) {
        current_entry = (struct EXT2DirectoryEntry*)(data_block_buffer->buf + byte_idx);

        if (current_entry->rec_len == 0) { // Akhir dari entri valid di blok ini
            break;
        }

        // Cek apakah ini entri yang ingin dihapus (berdasarkan nomor inode)
        // dan pastikan itu bukan entri "." atau ".." yang biasanya tidak dihapus dengan cara ini.
        // (Meskipun, validitas penghapusan "." atau ".." harusnya dicegah di level yang lebih tinggi)
        if (current_entry->inode == entry_inode_to_delete) {

            if (prev_entry != NULL) {
                // Jika ada entri sebelumnya, kita bisa menggabungkan rec_len
                // Ini opsional, tapi bisa mengurangi fragmentasi.
                prev_entry->rec_len += current_entry->rec_len;
            }
            // Ditemukan! Kosongkan nomor inode untuk menandai sebagai tidak terpakai.
            // Nama dan field lain bisa dibiarkan, tapi inode=0 adalah penanda utama.
            current_entry->inode = 0;
            // Untuk sekarang, kita tidak melakukan penggabungan rec_len.
            // Entri ini akan menjadi "ruang kosong" yang bisa digunakan kembali oleh write_to_dir_table.

            // Tulis kembali blok yang sudah dimodifikasi ke disk
            write_blocks(data_block_buffer->buf, block_num_on_disk, 1);
            return 0; // Sukses dihapus
        }

        prev_entry = current_entry; // Simpan entri saat ini untuk iterasi berikutnya (jika ingin menggabungkan)
        if (current_entry->rec_len < sizeof(struct EXT2DirectoryEntry) && current_entry->inode != 0) {
            return 2; // Korupsi data, rec_len terlalu kecil
        }
        byte_idx += current_entry->rec_len;
    }
    return 1; // Tidak ditemukan di blok ini
}

uint8_t delete_dir_entry(uint32_t parent_inode, uint32_t entry_inode_to_delete) {
    if (parent_inode == 0 || entry_inode_to_delete == 0) {
        return 3; // Parameter tidak valid
    }

    struct EXT2Inode parent_inode_data;
    read_inode(parent_inode, &parent_inode_data);

    if (((parent_inode_data.i_mode & 0xF000) != EXT2_S_IFDIR)) {
        return 2; // Parent bukan direktori
    }
    if (parent_inode_data.i_blocks == 0) {
        return 1; // Direktori parent kosong, entri pasti tidak ada
    }

    struct BlockBuffer dir_block_buffer;
    struct BlockBuffer indirect_block_buffer_1;
    struct BlockBuffer indirect_block_buffer_2;
    struct BlockBuffer indirect_block_buffer_3;

    memset(dir_block_buffer.buf ,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_1.buf,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_2.buf,0x0,BLOCK_SIZE);
	memset(indirect_block_buffer_3.buf,0x0,BLOCK_SIZE);

    uint8_t delete_status;
    const uint32_t pointers_per_block = BLOCK_SIZE / sizeof(uint32_t);

    // 1. Iterasi Direct Blocks
    for (int i = 0; i < EXT2_NDIR_BLOCKS; i++) {
        if (parent_inode_data.i_block[i] == 0) continue;
        read_blocks(dir_block_buffer.buf, parent_inode_data.i_block[i], 1);
        delete_status = search_and_mark_entry_deleted_in_block(&dir_block_buffer, entry_inode_to_delete, parent_inode_data.i_block[i]);
        if (delete_status == 0) { // Sukses dihapus
            sync_node(&parent_inode_data, parent_inode);
            return 0;
        }
        if (delete_status == 2) return 3; // Error saat memproses blok
    }

    // 2. Iterasi Single Indirect Block
    if (parent_inode_data.i_block[EXT2_IND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_1.buf, parent_inode_data.i_block[EXT2_IND_BLOCK], 1);
        uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl1_pointers[i] == 0) continue;
            read_blocks(dir_block_buffer.buf, lvl1_pointers[i], 1);
            delete_status = search_and_mark_entry_deleted_in_block(&dir_block_buffer, entry_inode_to_delete, lvl1_pointers[i]);
            if (delete_status == 0) return 0;
            if (delete_status == 2) return 3;
        }
    }

    // 3. Iterasi Double Indirect Block
    if (parent_inode_data.i_block[EXT2_DIND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_2.buf, parent_inode_data.i_block[EXT2_DIND_BLOCK], 1);
        uint32_t *lvl2_pointers = (uint32_t *)indirect_block_buffer_2.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl2_pointers[i] == 0) continue;
            read_blocks(indirect_block_buffer_1.buf, lvl2_pointers[i], 1);
            uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;
            for (uint32_t j = 0; j < pointers_per_block; j++) {
                if (lvl1_pointers[j] == 0) continue;
                read_blocks(dir_block_buffer.buf, lvl1_pointers[j], 1);
                delete_status = search_and_mark_entry_deleted_in_block(&dir_block_buffer, entry_inode_to_delete, lvl1_pointers[j]);
                if (delete_status == 0) return 0;
                if (delete_status == 2) return 3;
            }
        }
    }

    // 4. Iterasi Triple Indirect Block
    if (parent_inode_data.i_block[EXT2_TIND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_3.buf, parent_inode_data.i_block[EXT2_TIND_BLOCK], 1);
        uint32_t *lvl3_pointers = (uint32_t *)indirect_block_buffer_3.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl3_pointers[i] == 0) continue;
            read_blocks(indirect_block_buffer_2.buf, lvl3_pointers[i], 1);
            uint32_t *lvl2_pointers = (uint32_t *)indirect_block_buffer_2.buf;
            for (uint32_t j = 0; j < pointers_per_block; j++) {
                if (lvl2_pointers[j] == 0) continue;
                read_blocks(indirect_block_buffer_1.buf, lvl2_pointers[j], 1);
                uint32_t *lvl1_pointers = (uint32_t *)indirect_block_buffer_1.buf;
                for (uint32_t k = 0; k < pointers_per_block; k++) {
                    if (lvl1_pointers[k] == 0) continue;
                    read_blocks(dir_block_buffer.buf, lvl1_pointers[k], 1);
                    delete_status = search_and_mark_entry_deleted_in_block(&dir_block_buffer, entry_inode_to_delete, lvl1_pointers[k]);
                    if (delete_status == 0) return 0;
                    if (delete_status == 2) return 3;
                }
            }
        }
    }

    return 1; // Entri tidak ditemukan
}

// Helper untuk mengupdate metadata inode saat blok data baru ditambahkan
static void update_inode_for_new_data_block(struct EXT2Inode *node) {
    if (node) {
        // i_size untuk direktori biasanya adalah kelipatan BLOCK_SIZE
        // atau total rec_len. Jika direktori tumbuh, i_size akan bertambah.
        // Asumsi sederhana: setiap data block baru menambah i_size sebesar BLOCK_SIZE.
        node->i_size += BLOCK_SIZE;
        node->i_blocks += (BLOCK_SIZE / 512);
    }
}

// Helper untuk mengupdate metadata inode saat blok indirect baru dialokasikan
static void update_inode_for_new_indirect_block(struct EXT2Inode *node) {
    if (node) {
        node->i_blocks += (BLOCK_SIZE / 512); // Hanya i_blocks yang bertambah
    }
}

/**
 * @brief Helper iteratif untuk mencari slot kosong dan menempatkan block_idx_to_add.
 * Mengalokasikan blok indirect baru jika perlu.
 * @param current_block_of_pointers_id ID blok yang berisi array pointer.
 * @param level Tingkat indireksi (0: menunjuk ke data, 1: SIND, 2: DIND, 3: TIND).
 * @param node Pointer ke inode yang diupdate.
 * @param block_idx_to_add ID blok data yang akan ditambahkan.
 * @param ptr_to_current_block_id Pointer ke field di inode atau blok indirect parent yang menunjuk ke current_block_of_pointers_id.
 * Digunakan untuk mengupdate jika current_block_of_pointers_id baru dialokasi.
 * @return 0 jika sukses, -1 jika gagal.
 */
static int8_t find_and_set_block_pointer(
    uint32_t current_block_of_pointers_id,
    int level,
    struct EXT2Inode *node,
    uint32_t block_idx_to_add,
    uint32_t *ptr_to_current_block_id // Pointer ke i_block[idx] atau entri di blok indirect parent
) {
    const uint32_t pointers_per_block = BLOCK_SIZE / sizeof(uint32_t);
    struct BlockBuffer buffer; // Buffer untuk R/W blok pointer

    bool current_block_was_allocated_now = false;

    if (current_block_of_pointers_id == 0) {
        current_block_of_pointers_id = allocate_block();
        if (current_block_of_pointers_id == 0) return -1; // Gagal alokasi

        *ptr_to_current_block_id = current_block_of_pointers_id; // Update pointer di parent
        update_inode_for_new_indirect_block(node);
        memset(buffer.buf, 0, BLOCK_SIZE); // Inisialisasi blok baru dengan nol
        current_block_was_allocated_now = true;
        // Tidak langsung write_blocks untuk buffer kosong, tunggu sampai ada isinya.
    } else {
        read_blocks(buffer.buf, current_block_of_pointers_id, 1);
    }

    uint32_t *pointers = (uint32_t *)buffer.buf;

    for (uint32_t i = 0; i < pointers_per_block; i++) {
        if (level == 0) { // Level ini menunjuk langsung ke blok data
            if (pointers[i] == 0) {
                pointers[i] = block_idx_to_add;
                write_blocks(buffer.buf, current_block_of_pointers_id, 1);
                update_inode_for_new_data_block(node);
                return 0; // Sukses
            }
        } else { // Level ini menunjuk ke blok indirect berikutnya
            // Panggil rekursif untuk level yang lebih dalam
            if (find_and_set_block_pointer(pointers[i], level - 1, node, block_idx_to_add, &pointers[i]) == 0) {
                // Jika panggilan berhasil dan mungkin memodifikasi pointers[i] (jika blok di level bawah baru dialokasi),
                // tulis kembali blok pointer saat ini jika belum ditulis (misalnya jika blok ini baru dialokasi).
                // Atau jika pointers[i] diubah oleh panggilan rekursif (karena ia mengirimkan &pointers[i]).
                // Perlu dipastikan blok pointer saat ini ditulis jika ada perubahan.
                // Jika current_block_was_allocated_now ATAU jika panggilan rekursif berhasil mengubah sesuatu di bawahnya.
                // Untuk sederhana, kita write jika current_block_was_allocated_now atau jika panggilan rekursif berhasil mengubah sesuatu di bawahnya.
                // Namun, karena kita mengirim &pointers[i], helper akan mengupdate array 'pointers' secara langsung.
                // Jadi, kita hanya perlu menulis buffer ini jika ada perubahan *di dalamnya*.
                // Perubahan di pointers[i] sudah terjadi di memori (array 'pointers').
                write_blocks(buffer.buf, current_block_of_pointers_id, 1);
                return 0; // Sukses
            }
        }
    }

    // Jika blok ini baru dialokasikan dan tidak ada slot yang terisi (seharusnya tidak terjadi jika level=0 karena pasti terisi),
    // tulis blok yang sudah di-memset (kosong) ke disk.
    if (current_block_was_allocated_now) {
        write_blocks(buffer.buf, current_block_of_pointers_id, 1);
    }

    return -1; // Tidak ada ruang di level ini
}

int8_t update_node_directory(struct EXT2Inode *node, uint32_t block_idx_to_add) {
    if (!node || block_idx_to_add == 0) {
        return -1; // Parameter tidak valid
    }

    // 1. Coba tambahkan ke Direct Blocks
    for (int i = 0; i < EXT2_NDIR_BLOCKS; i++) {
        if (node->i_block[i] == 0) {
            node->i_block[i] = block_idx_to_add;
            update_inode_for_new_data_block(node);
            // Caller bertanggung jawab untuk sync_node(node, inode_num) jika diperlukan
            return 0; // Sukses
        }
    }

    // 2. Coba tambahkan ke Single Indirect Block
    uint32_t current_sind_block_id = node->i_block[EXT2_IND_BLOCK]; // Salin nilainya
    if (find_and_set_block_pointer(current_sind_block_id, 0, node, block_idx_to_add, &current_sind_block_id) == 0) {
        node->i_block[EXT2_IND_BLOCK] = current_sind_block_id; // Salin kembali jika berubah
        // Tidak perlu write_blocks atau sync_node di sini, karena 'node' akan di-sync oleh pemanggil
        return 0; // Sukses
    }

    // 3. Coba tambahkan ke Double Indirect Block
    uint32_t current_dind_block_id = node->i_block[EXT2_DIND_BLOCK];
    if (find_and_set_block_pointer(current_dind_block_id, 1, node, block_idx_to_add, &current_dind_block_id) == 0) {
        node->i_block[EXT2_DIND_BLOCK] = current_dind_block_id;
        return 0; // Sukses
    }

    // 4. Coba tambahkan ke Triple Indirect Block
    uint32_t current_tind_block_id = node->i_block[EXT2_TIND_BLOCK];
    if (find_and_set_block_pointer(current_tind_block_id, 2, node, block_idx_to_add, &current_tind_block_id) == 0) {
        node->i_block[EXT2_TIND_BLOCK] = current_tind_block_id;
        return 0; // Sukses
    }

    return -1; // Tidak ada ruang ditemukan di semua level
}

struct EXT2DirectoryEntry new_entry(uint32_t inode, uint8_t name_len, uint8_t file_type){
    uint16_t rec_len = get_entry_record_len(name_len);
	struct EXT2DirectoryEntry ret;
	memset(&ret, 0x0, sizeof(struct EXT2DirectoryEntry));

	ret.inode = inode;
	ret.name_len = name_len;
	ret.file_type = file_type;
	ret.rec_len = rec_len;

	return ret;
}

// Mengecek apakah storage kosong atau tidak
bool is_empty_storage(void) {
    struct BlockBuffer tempBuf;
    memset(tempBuf.buf, 0, BLOCK_SIZE);
    read_blocks(tempBuf.buf, BOOT_SECTOR, 1);

    // Membandingkan seluruh isi boot sector dengan fs_signature
    return memcmp(tempBuf.buf, fs_signature, BLOCK_SIZE) != 0;
}

// Create ext
void create_ext2(void) {
    // 1. Menulis fs_signature ke boot sector (blok 0)
    struct BlockBuffer buf;
    memset(buf.buf, 0, BLOCK_SIZE);
    memcpy(buf.buf, fs_signature, BLOCK_SIZE);
    write_blocks(buf.buf, BOOT_SECTOR, 1);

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
    write_blocks(buf.buf, 1, 1);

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
    write_blocks(buf.buf, 2, 1);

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
        write_blocks(buf.buf, bgdt.table[i].bg_block_bitmap, 1);

        // Inode bitmap
        memset(buf.buf, 0, BLOCK_SIZE);
        if (i == 0) {
            buf.buf[0] |= 0x02; // inode 2 (root) dipakai
        }
        write_blocks(buf.buf, bgdt.table[i].bg_inode_bitmap, 1);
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
        write_blocks(buf.buf, bgdt.table[0].bg_inode_table + j, 1);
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
    write_blocks(buf.buf, root_dir_block, 1);
}

// Inisialisasi sistem
void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2(); // kalau kosong, buat filesystem baru
    } else {
        // Baca SuperBlock
        struct BlockBuffer buf;
        read_blocks(buf.buf, 1, 1); // Ini baca dari block 1
        memcpy(&superblock, buf.buf, sizeof(struct EXT2Superblock));

        // Baca Group Descriptor Table (BGDT)
        read_blocks(buf.buf, 2, 1);
        memcpy(&bgdt, buf.buf, sizeof(struct EXT2BlockGroupDescriptorTable));
    }
}

// Read directory
int8_t read_directory(struct EXT2DriverRequest* request) {
    // Validasi pointer request, buffer, dan panjang nama
    if (!request || !request->buf || request->name_len == 0 || request->buffer_size < sizeof(struct EXT2Inode)) {
        return -1; // Invalid request atau buffer tidak cukup
    }

    // Validasi nomor inode parent
    if (request->parent_inode == 0 || request->parent_inode > (INODES_PER_GROUP * GROUPS_COUNT)) {
        return -1; // Invalid parent inode number
    }

    bool entry_type_ok; // Akan diisi oleh find_entry_inode (via search_entries_in_block)
    uint32_t entry_inode_num = find_entry_inode(request, &entry_type_ok);

    if (entry_inode_num == 0) {
        return 2; // Tidak ditemukan (find_entry_inode mengembalikan 0 jika tidak ketemu)
    }

    if (!entry_type_ok) {
        // Nama ditemukan, tapi tipe tidak cocok (misalnya EXT2_FT_UNKNOWN atau tipe lain yang tidak diminta)
        return 1; // Tipe file tidak sesuai / bukan folder seperti yang diminta
    }

    // Entri ditemukan dan tipenya sesuai dengan request->is_directory
    struct EXT2Inode found_entry_inode_data;
    read_inode(entry_inode_num, &found_entry_inode_data);

    memcpy(request->buf, &found_entry_inode_data, sizeof(struct EXT2Inode));
    
    return 0; // Sukses
}

// Read File
int8_t read(struct EXT2DriverRequest request) {
    // 1. Validasi parameter request dasar
    if (/*!request.buf || */request.name == NULL || request.name_len == 0 || request.parent_inode == 0) {
        return -1; // Invalid request parameters
    }

    // 2. Persiapkan request untuk find_entry_inode dan cari inode file
    struct EXT2DriverRequest find_request_params;
    find_request_params.parent_inode = request.parent_inode;
    find_request_params.name = request.name;
    find_request_params.name_len = request.name_len;
    find_request_params.is_directory = false; // Kita mencari file reguler
    // find_request_params.buf dan buffer_size tidak digunakan oleh find_entry_inode untuk pencarian
    find_request_params.buf = NULL; 
    find_request_params.buffer_size = 0;

    bool is_type_correct_or_unknown; // Akan diisi oleh find_entry_inode
    uint32_t file_inode_num = find_entry_inode(&find_request_params, &is_type_correct_or_unknown);

    if (file_inode_num == 0) {
        return -2; // File tidak ditemukan
    }
    if (!is_type_correct_or_unknown) {
        // Nama ditemukan, tapi tipenya bukan file reguler (mungkin direktori atau EXT2_FT_UNKNOWN)
        return -3; // Bukan file reguler atau tipe tidak cocok
    }

    // 3. Baca metadata inode file
    struct EXT2Inode file_inode_data;
    read_inode(file_inode_num, &file_inode_data);

    // Pastikan itu benar-benar file reguler berdasarkan i_mode nya juga
    if ((file_inode_data.i_mode & 0xF000) != EXT2_S_IFREG) {
        return -3; // Bukan file reguler
    }

    // 4. Siapkan untuk membaca data file
    uint32_t bytes_copied_so_far = 0;
    // Baca hingga buffer penuh atau akhir file tercapai
    uint32_t total_bytes_to_read_from_file = file_inode_data.i_size;
    if (request.buffer_size < total_bytes_to_read_from_file) {
        total_bytes_to_read_from_file = request.buffer_size;
    }

    if (total_bytes_to_read_from_file == 0) {
        return 0; // Tidak ada yang perlu dibaca (file kosong atau buffer_size 0), sukses.
    }

    struct BlockBuffer data_block_buffer;       // Untuk membaca blok data file
    struct BlockBuffer indirect_block_buffer_1; // Untuk blok SIND
    struct BlockBuffer indirect_block_buffer_2; // Untuk blok DIND
    struct BlockBuffer indirect_block_buffer_3; // Untuk blok TIND

    const uint32_t pointers_per_block = BLOCK_SIZE / sizeof(uint32_t);

    // Fungsi helper internal untuk menyalin data dari blok yang dibaca
    // Mengembalikan true jika semua byte yang diminta sudah disalin, false jika belum.
    bool copy_data_from_current_block(const uint8_t* source_block_buf) {
        if (bytes_copied_so_far >= total_bytes_to_read_from_file) {
            return true; // Sudah selesai
        }
        uint32_t bytes_remaining_in_file_overall = total_bytes_to_read_from_file - bytes_copied_so_far;
        uint32_t bytes_to_copy_this_iteration = BLOCK_SIZE;
        if (bytes_to_copy_this_iteration > bytes_remaining_in_file_overall) {
            bytes_to_copy_this_iteration = bytes_remaining_in_file_overall;
        }

        memcpy((char*)request.buf + bytes_copied_so_far, source_block_buf, bytes_to_copy_this_iteration);
        bytes_copied_so_far += bytes_to_copy_this_iteration;
        
        return (bytes_copied_so_far >= total_bytes_to_read_from_file);
    }

    // A. Direct Blocks
    for (int i = 0; i < EXT2_NDIR_BLOCKS; i++) {
        if (file_inode_data.i_block[i] == 0) continue; // Blok tidak dialokasikan
        if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

        read_blocks(data_block_buffer.buf, file_inode_data.i_block[i], 1);
        if (copy_data_from_current_block(data_block_buffer.buf)) return 0;
    }

    // B. Single Indirect Block
    if (bytes_copied_so_far < total_bytes_to_read_from_file && file_inode_data.i_block[EXT2_IND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_1.buf, file_inode_data.i_block[EXT2_IND_BLOCK], 1);
        uint32_t *lvl1_ptrs = (uint32_t *)indirect_block_buffer_1.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl1_ptrs[i] == 0) continue;
            if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

            read_blocks(data_block_buffer.buf, lvl1_ptrs[i], 1);
            if (copy_data_from_current_block(data_block_buffer.buf)) return 0;
        }
    }

    // C. Double Indirect Block
    if (bytes_copied_so_far < total_bytes_to_read_from_file && file_inode_data.i_block[EXT2_DIND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_2.buf, file_inode_data.i_block[EXT2_DIND_BLOCK], 1);
        uint32_t *lvl2_ptrs = (uint32_t *)indirect_block_buffer_2.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl2_ptrs[i] == 0) continue;
            if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

            read_blocks(indirect_block_buffer_1.buf, lvl2_ptrs[i], 1); // Baca L1 indirect
            uint32_t *lvl1_ptrs = (uint32_t *)indirect_block_buffer_1.buf;
            for (uint32_t j = 0; j < pointers_per_block; j++) {
                if (lvl1_ptrs[j] == 0) continue;
                if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

                read_blocks(data_block_buffer.buf, lvl1_ptrs[j], 1);
                if (copy_data_from_current_block(data_block_buffer.buf)) return 0;
            }
            if (bytes_copied_so_far >= total_bytes_to_read_from_file) break; 
        }
    }

    // D. Triple Indirect Block
    if (bytes_copied_so_far < total_bytes_to_read_from_file && file_inode_data.i_block[EXT2_TIND_BLOCK] != 0) {
        read_blocks(indirect_block_buffer_3.buf, file_inode_data.i_block[EXT2_TIND_BLOCK], 1);
        uint32_t *lvl3_ptrs = (uint32_t *)indirect_block_buffer_3.buf;
        for (uint32_t i = 0; i < pointers_per_block; i++) {
            if (lvl3_ptrs[i] == 0) continue;
            if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

            read_blocks(indirect_block_buffer_2.buf, lvl3_ptrs[i], 1); // Baca L2 indirect
            uint32_t *lvl2_ptrs = (uint32_t *)indirect_block_buffer_2.buf;
            for (uint32_t j = 0; j < pointers_per_block; j++) {
                if (lvl2_ptrs[j] == 0) continue;
                if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

                read_blocks(indirect_block_buffer_1.buf, lvl2_ptrs[j], 1); // Baca L1 indirect
                uint32_t *lvl1_ptrs = (uint32_t *)indirect_block_buffer_1.buf;
                for (uint32_t k = 0; k < pointers_per_block; k++) {
                    if (lvl1_ptrs[k] == 0) continue;
                    if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;

                    read_blocks(data_block_buffer.buf, lvl1_ptrs[k], 1);
                    if (copy_data_from_current_block(data_block_buffer.buf)) return 0;
                }
                if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;
            }
            if (bytes_copied_so_far >= total_bytes_to_read_from_file) break;
        }
    }

    return 0; // Sukses, semua byte yang diminta (atau hingga EOF) telah dibaca
}

int8_t write(struct EXT2DriverRequest *request) {
    // 1. Validasi request dasar
    if (!request || !request->name || request->name_len == 0) {
        return -1; // Invalid request
    }
    if (!request->is_directory && request->buffer_size > 0 && !request->buf) {
        return -1; // Buffer untuk data file tidak ada padahal buffer_size > 0
    }

    // 2. Validasi parent inode
    if (request->parent_inode == 0 || request->parent_inode > (INODES_PER_GROUP * GROUPS_COUNT)) {
        return -2; // Invalid parent folder inode number
    }

    // Periksa apakah parent inode adalah direktori
    // Asumsi if_dir_exist mengembalikan true jika direktori dan ada, false sebaliknya.
    // Fungsi if_dir_exist Anda sebelumnya sudah membaca inode parent.
    // Untuk menghindari pembacaan ganda, kita bisa membaca inode parent sekali di sini.
    struct EXT2Inode parent_inode_data;
    read_inode(request->parent_inode, &parent_inode_data);
    if (((parent_inode_data.i_mode & 0xF000) != EXT2_S_IFDIR)) {
        return -2; // Parent bukan direktori
    }

    if (!if_dir_exist(request->parent_inode)) return -2;

    // 3. Mengecek apakah entry dengan nama sama sudah ada atau belum
    bool is_valid_file = true;
	uint32_t inode_req = find_entry_inode(request, &is_valid_file);

	if (inode_req != 0) return 1;

    // 4. Alokasi inode baru
    uint32_t new_inode_num = allocate_node();
    if (new_inode_num == 0) {
        return -1; // Gagal alokasi inode
    }

    // 5. Inisialisasi struct EXT2Inode baru di memori
    struct EXT2Inode new_inode_content; 
    memset(&new_inode_content, 0, sizeof(struct EXT2Inode));

    // 6. Set mode dan data untuk inode baru
    if (request->is_directory) {
        new_inode_content.i_mode = EXT2_S_IFDIR | 0755; 
        new_inode_content.i_size = BLOCK_SIZE;          
        new_inode_content.i_blocks = (BLOCK_SIZE / 512); 
        
        // Alokasi blok data untuk direktori dan inisialisasi
        // allocate_node_blocks akan mengisi new_inode_content.i_block[0]
        // Untuk direktori baru, data awal (NULL) tidak relevan, tapi fungsi butuh param.
        allocate_node_blocks(NULL, &new_inode_content, inode_to_bgd(new_inode_num)); 
        if (new_inode_content.i_block[0] == 0) {
            // Dealokasi node (karena gagal)
            deallocate_node(new_inode_num);
            return -1; 
        }
        init_directory_table(&new_inode_content, new_inode_num, request->parent_inode);
    } else { // File reguler
        new_inode_content.i_mode = EXT2_S_IFREG | 0644; 
        new_inode_content.i_size = request->buffer_size;

        if (new_inode_content.i_size == 0) {
            new_inode_content.i_blocks = 0;
        } else {
            new_inode_content.i_blocks = (new_inode_content.i_size + 511) / 512;
        }

        if (new_inode_content.i_blocks > 0 && request->buffer_size > 0) {
            uint32_t preferred_bgd_for_data = 0; // Default ke grup 0
            // Logika untuk mencari prefered_bgd bisa ditempatkan di sini jika diperlukan
            // uint32_t max_free = 0;
            // for(uint32_t i = 0; i < GROUPS_COUNT; i++){
            //   if(max_free < bgdt.table[i].bg_free_blocks_count){
            //     max_free = bgdt.table[i].bg_free_blocks_count;
            //     preferred_bgd_for_data = i;
            //   }
            // }
            // Untuk sementara, kita bisa gunakan grup yang sama dengan inode, atau grup 0
            preferred_bgd_for_data = inode_to_bgd(new_inode_num);
            allocate_node_blocks(request->buf, &new_inode_content, preferred_bgd_for_data);
        }
    }

    // 7. Tulis inode baru ke tabel inode di disk
    uint32_t bgd_of_new_inode = inode_to_bgd(new_inode_num);
    uint32_t local_idx_of_new_inode = inode_to_local(new_inode_num); // Ini sudah 0-based
    
    uint32_t block_in_inode_table = bgdt.table[bgd_of_new_inode].bg_inode_table + (local_idx_of_new_inode / INODES_PER_TABLE);
    uint32_t entry_in_inode_block = local_idx_of_new_inode % INODES_PER_TABLE;

    struct BlockBuffer inode_table_buffer;
    read_blocks(inode_table_buffer.buf, block_in_inode_table, 1);
    
    struct EXT2Inode *inode_array_in_buffer = (struct EXT2Inode *)inode_table_buffer.buf;
    inode_array_in_buffer[entry_in_inode_block] = new_inode_content; // Salin konten inode baru ke buffer
    
    write_blocks(inode_table_buffer.buf, block_in_inode_table, 1); // Tulis buffer kembali ke disk

    // (Bagian sync_node(&new_inode_content, new_inode_num) sebelumnya mungkin tidak perlu
    // jika kita sudah menulisnya langsung ke tabel inode seperti di atas.
    // Namun, jika sync_node melakukan hal lain seperti update timestamp dari inode itu sendiri,
    // maka bisa dipanggil. Untuk sekarang, kita asumsikan penulisan di atas sudah cukup.)


    // 8. Persiapkan entri direktori untuk ditambahkan ke parent
    struct EXT2DirectoryEntry new_dir_entry;
    // Asumsi new_entry hanya menginisialisasi header (inode, name_len, file_type, ideal rec_len)
    new_dir_entry = new_entry(new_inode_num, request->name_len, request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE);

    // Panggil write_to_dir_table (versi yang sudah ada di Canvas sebelumnya, yang menangani indirect block)
    // Fungsi ini memerlukan nama string secara terpisah.
    uint8_t write_to_parent_result = write_to_dir_table(request->parent_inode, &new_dir_entry, request->name);

    if (write_to_parent_result == 0) { // Sukses ditulis ke blok parent yang ada
        sync_sb_bgdt();
        read_inode(request->parent_inode, &parent_inode_data); // Baca ulang jika perlu
        sync_node(&parent_inode_data, request->parent_inode);
        return 0;
    } else if (write_to_parent_result == 2) { // Kode '2' dari write_to_dir_table berarti "Tidak ada ruang"
        // Alokasikan blok data baru untuk direktori parent
        uint32_t new_data_block_for_parent = allocate_block();
        if (new_data_block_for_parent == 0) {
            deallocate_single_block(new_data_block_for_parent);
            deallocate_node(new_inode_num);
            return -1; 
        }

        // Tambahkan blok baru ini ke peta blok parent_inode_data
        // parent_inode_data sudah dibaca di awal dan mungkin perlu di-refresh jika ada perubahan
        // oleh fungsi lain, tapi untuk penambahan blok, kita bisa gunakan yang sudah ada.
        if (update_node_directory(&parent_inode_data, new_data_block_for_parent) == -1) {
            // GAGAL: Tidak bisa update peta blok parent.
            deallocate_single_block(new_data_block_for_parent);
            deallocate_node(new_inode_num);
            return -1;
        }
        // Update i_size parent jika perlu (update_node_directory mungkin sudah handle i_blocks)
        // parent_inode_data.i_size += BLOCK_SIZE; // Jika i_size direktori adalah total alokasi
        sync_node(&parent_inode_data, request->parent_inode); // Simpan perubahan pada parent inode

        // Inisialisasi blok data baru untuk parent dengan entri baru
        struct BlockBuffer new_parent_data_block_buf;
        memset(new_parent_data_block_buf.buf, 0, BLOCK_SIZE);
        
        struct EXT2DirectoryEntry *entry_in_new_block = (struct EXT2DirectoryEntry *)new_parent_data_block_buf.buf;
        entry_in_new_block->inode = new_inode_num;
        entry_in_new_block->name_len = request->name_len;
        entry_in_new_block->file_type = request->is_directory ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
        entry_in_new_block->rec_len = BLOCK_SIZE; // Entri baru mengambil seluruh blok baru

        memcpy(get_entry_name(entry_in_new_block), request->name, request->name_len); // Salin nama

        write_blocks(new_parent_data_block_buf.buf, new_data_block_for_parent, 1);
        
        sync_sb_bgdt(); // Mungkin sudah dihandle
        return 0; // Sukses
    } else {
        // Error lain dari write_to_dir_table (misalnya parent bukan dir, dll.)
        deallocate_node(new_inode_num);
        return -1; // Atau return kode error spesifik dari write_to_parent_result
    }
}

int8_t delete(struct EXT2DriverRequest request){
	// if inode is not in range
	if(request.parent_inode <= 0 || request.parent_inode > INODES_PER_GROUP*GROUPS_COUNT){
		return 3;
	};

	// check if inode is a directory
	if(!if_dir_exist(request.parent_inode)) return 3;

	bool is_valid_file = true;
	uint32_t inode_req = find_entry_inode(&request, &is_valid_file);

	if (inode_req == 0)return 1;

	struct EXT2Inode req_metadata;
    read_inode(inode_req, &req_metadata);

	if(request.is_directory){
		for(int i = 0; i < 15; i++){
			if(req_metadata.i_block[i]!=0){
				if(i == 0){
					struct BlockBuffer bb;
					read_blocks(&bb,req_metadata.i_block[i],1);

					uint8_t* walker_ptr = (uint8_t*)&bb;
					uint32_t byte_idx = 0;
					struct EXT2DirectoryEntry* entry = (struct EXT2DirectoryEntry*)walker_ptr;

					char this_dir = '.';
					char* parent_dir = "..";

					while(byte_idx<BLOCK_SIZE){
						entry = (struct EXT2DirectoryEntry*) walker_ptr;
						if(memcmp(get_entry_name(entry),parent_dir,2) == 0 || memcmp(get_entry_name(entry),&this_dir,1) == 0){
							walker_ptr+=entry->rec_len;
							byte_idx+=entry->rec_len;
						}
						else if(entry->inode != 0){
							return 2;
						}
					}
				}
				else {
					return 2;
				}
			}
		}
	}

	deallocate_node(inode_req);
	delete_dir_entry(request.parent_inode,inode_req);

	sync_sb_bgdt();

	return 0;	

};

// Mengalokasikan inode kosong dengan mencari bitmap kosong 
uint32_t allocate_node(void) {
    struct BlockBuffer temporaryBuf;
    memset(&temporaryBuf , 0, sizeof(temporaryBuf));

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
                write_blocks(temporaryBuf.buf, 2, 1);

                // Update free inode count di superblock
                memset(&temporaryBuf, 0, BLOCK_SIZE);
                memcpy(temporaryBuf.buf, &superblock, sizeof(superblock));
                write_blocks(temporaryBuf.buf, 1, 1);

                return inode_global_num;
            }
        }
    }
    return 0; // Semua inode sudah terpakai
}

uint32_t allocate_block(){
	for (uint32_t bgd = 0; bgd < GROUPS_COUNT; bgd++){
		struct BlockBuffer bitmap;
		read_blocks(bitmap.buf, bgdt.table[bgd].bg_block_bitmap, 1);
		uint32_t block_group_start = bgd*BLOCKS_PER_GROUP;
		for(uint32_t entry = 0; entry < BLOCKS_PER_GROUP/8; entry++){
			uint8_t bm_entry = bitmap.buf[entry];
			for(int bit = 0; bit < 8; bit++){
				if(((bm_entry >> bit) & 1) == 0){
					bm_entry |= (0x1 << bit);
					bitmap.buf[entry] = bm_entry;
					write_blocks(&bitmap, bgdt.table[bgd].bg_block_bitmap, 1);
					bgdt.table[bgd].bg_free_blocks_count--;
					superblock.s_free_blocks_count -=1;
					return block_group_start + (8*entry) + bit;
				}
			}
		}
	}
	return 0;
};

void deallocate_node(uint32_t inode){
	struct EXT2Inode inode_entry;

	memset(&inode_entry, 0x0,sizeof(struct EXT2Inode));
	
	read_inode(inode, &inode_entry);

	superblock.s_free_inodes_count += 1;

	// deallocate blocks
	deallocate_blocks(inode_entry.i_block, EXT2_N_BLOCKS);

	// inode bitmap rewrite
	struct BlockBuffer inode_bitmap;
	uint32_t bgd = inode_to_bgd(inode);
	read_blocks(&inode_bitmap, bgdt.table[bgd].bg_inode_bitmap,1);
	mark_inode_free(&inode_bitmap,inode_to_local(inode));
	write_blocks(&inode_bitmap, bgdt.table[bgd].bg_inode_bitmap,1);

	bgdt.table[bgd].bg_free_inodes_count++;
};

void deallocate_blocks(void *loc, uint32_t blocks) {
	uint32_t *locations = (uint32_t*) loc;
	uint32_t last_bgd = 0;
	struct BlockBuffer bitmap;
	memset(bitmap.buf, 0x0, sizeof(bitmap));

	// Free direct blocks (first 12)
	for (uint32_t i = 0; i < EXT2_NDIR_BLOCKS && i < blocks; i++) {
		deallocate_block(&locations[i], 1, &bitmap, 0, &last_bgd, false);
	}

	// Free single indirect (block 12)
	if (blocks > EXT2_IND_BLOCK && locations[EXT2_IND_BLOCK] != 0) {
		deallocate_block(&locations[EXT2_IND_BLOCK], 1, &bitmap, 1, &last_bgd, false);
	}

	// Free double indirect (block 13)
	if (blocks > EXT2_DIND_BLOCK && locations[EXT2_DIND_BLOCK] != 0) {
		deallocate_block(&locations[EXT2_DIND_BLOCK], 1, &bitmap, 2, &last_bgd, false);
	}

	// Free triple indirect (block 14)
	if (blocks > EXT2_TIND_BLOCK && locations[EXT2_TIND_BLOCK] != 0) {
		deallocate_block(&locations[EXT2_TIND_BLOCK], 1, &bitmap, 3, &last_bgd, false);
	}
}

uint32_t deallocate_block(uint32_t *locations, uint32_t blocks, struct BlockBuffer *bitmap, uint32_t depth, uint32_t *last_bgd, bool bgd_loaded){
	for (uint32_t i = 0; i < blocks; i++){

		if(locations[i] == 0) continue;

		uint32_t block_bgd = locations[i] / BLOCKS_PER_GROUP;
		uint32_t local_block = locations[i] % BLOCKS_PER_GROUP;
		
		if(block_bgd == 0 && local_block < 2)continue;
		
		if(*last_bgd!=block_bgd || !bgd_loaded){

			if(bgd_loaded) write_blocks(bitmap->buf,bgdt.table[*last_bgd].bg_block_bitmap,1);

			*last_bgd = block_bgd;
			read_blocks(bitmap->buf, bgdt.table[block_bgd].bg_block_bitmap,1);
			bgd_loaded = true;
		}

		mark_block_free(bitmap, local_block);
		write_blocks(bitmap->buf, bgdt.table[*last_bgd].bg_block_bitmap, 1);
		superblock.s_free_blocks_count++;
		bgdt.table[*last_bgd].bg_free_blocks_count++;

		if(depth != 0){
			uint32_t direct_locations[ BLOCK_SIZE/sizeof(uint32_t)];
			read_blocks(direct_locations,locations[i],1);
			*last_bgd = deallocate_block(direct_locations,BLOCK_SIZE/sizeof(uint32_t),bitmap,depth-1,last_bgd,false);
		}
	}

	// Write final bitmap if needed
	if(bgd_loaded) {
		write_blocks(bitmap->buf, bgdt.table[*last_bgd].bg_block_bitmap, 1);
	}

	return *last_bgd;
};

// Helper function to deallocate a single block
void deallocate_single_block(uint32_t block_num) {
    if (block_num == 0) return;
    
    uint32_t last_bgd = 0;
    struct BlockBuffer bitmap;
    memset(bitmap.buf, 0x0, sizeof(bitmap));
    
    deallocate_block(&block_num, 1, &bitmap, 0, &last_bgd, false);
}

void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t prefered_bgd){
	uint8_t* data_ptr = (uint8_t*)ptr;
	uint32_t n_blocks = (node->i_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
	
	// misc variable
	uint32_t bs_over_32 = BLOCK_SIZE/sizeof(uint32_t); // it equates to 128 if block size is 512 bytes

	// load bitmap 
	struct BlockBuffer bitmap;
	read_blocks(&bitmap,bgdt.table[prefered_bgd].bg_block_bitmap,1);
	
	// set node->i_block to be all zero first
	memset(node->i_block,0x0,sizeof(uint32_t)*15);

	// first fit algorithm
	
	// bitmap traversal
	uint32_t b_start = 0;
	uint32_t size_remain = node->i_size;
	uint32_t fit_len = 0;
	uint32_t group_start = prefered_bgd * BLOCKS_PER_GROUP;
	uint32_t abs_block = group_start;

	for (uint32_t i = 0; i < BLOCKS_PER_GROUP/8; i++) {
		
		uint8_t byte = bitmap.buf[i];
		
		for (int bit = 0; bit < 8; bit++) {
			
			uint32_t block_in_group = i*8 + bit;
			abs_block = group_start + block_in_group;
			
			if (((byte >> bit) & 1) == 0) {
				if (b_start <= 0) {
					b_start = abs_block;
					fit_len = 1;
				} 
				else {
					fit_len++;
				}
				if (fit_len == n_blocks) {
					break;
				}
			}
			else {
				b_start = 0;
				fit_len = 0;
			}
		}	
	}


	// allocate data blocks
	for(uint32_t i = 0; i < n_blocks; i++){
		struct BlockBuffer bb;
		memset(&bb,0x0,sizeof(bb));
		uint32_t curr_block = b_start+i;
		if(size_remain > sizeof(bb)){
			memcpy(&bb,data_ptr,sizeof(bb));
			data_ptr+=sizeof(bb);
			size_remain-=sizeof(bb);
		}
		else{
			memcpy(&bb,data_ptr,size_remain);
			size_remain -= size_remain;
		}
		write_blocks(&bb,curr_block,1);
		write_to_bitmap(&bitmap,(curr_block%BLOCKS_PER_GROUP));
	}

	// write bitmap after usage
	write_blocks(&bitmap,bgdt.table[prefered_bgd].bg_block_bitmap,1);
	
	// attributes to help block allocation
	uint32_t block_walker = b_start;
	uint32_t current_block = 0;
	
	// block pointer counters
	uint32_t direct_count = 0;
	uint32_t indirect_count = 0;
	uint32_t double_indr_count = 0;
	uint32_t triple_indr_count = 0;
	
	// assign inode direct pointer blocks
	for(current_block = 0; current_block < 12 && current_block < n_blocks; current_block++){
		node->i_block[current_block] = block_walker;
		block_walker++;
		direct_count++;
	}

	// assign inode indirect pointer blocks
	// the maximum is 128 blocks for the indirect block
	if(current_block < n_blocks){
		indirect_count+=1;
		node->i_block[12] = allocate_block();
		uint32_t indr_32[BLOCK_SIZE/sizeof(uint32_t)];
		memset(indr_32,0x0,sizeof(struct BlockBuffer));

		for(uint32_t i = 0; current_block < 12+bs_over_32 && current_block < n_blocks; i++){
			indr_32[i] = block_walker;
			block_walker++;
			current_block++;
			write_to_bitmap(&bitmap,(current_block%BLOCKS_PER_GROUP));
		}
		write_blocks(indr_32,node->i_block[12],1);
		
	} 

	// assign inode double indirect pointer blocks
	// the maximum is 128*128 blocks for the double indirect block
	if(current_block < n_blocks){

		// initialize double indirect block
		double_indr_count+=1;

		// allocate the double indirect block
		node->i_block[13] = allocate_block();
		uint32_t d_32[BLOCK_SIZE/sizeof(uint32_t)];
		memset(d_32,0x0,sizeof(struct BlockBuffer));

		for(uint32_t j = 0; j < bs_over_32 && current_block < n_blocks; j++){

			indirect_count+=1;

			// allocate local indirect pointer first
			uint32_t local_indr_block = allocate_block();

			uint32_t i_32[BLOCK_SIZE/sizeof(uint32_t)];
			memset(i_32,0x0,sizeof(struct BlockBuffer));

			for(uint32_t i = 0; i < bs_over_32 && current_block < n_blocks; i++){
				i_32[i] = block_walker;
				block_walker++;
				current_block++;
				write_to_bitmap(&bitmap,(current_block%BLOCKS_PER_GROUP));
			}

			write_blocks(i_32,local_indr_block,1);

			// then we insert a new entry to the doubly indirect
			d_32[j] = local_indr_block;

		};
		
		write_blocks(d_32,node->i_block[13],1);
		
	} 

	// implement triple indirect
	// the max is 128*128*128 blocks for triple indirect block
	if(current_block < n_blocks){

		// intialize triple indirect block
		triple_indr_count+=1;

		// allocate the triple indirect block
		node->i_block[14] = allocate_block();
		uint32_t t_32[BLOCK_SIZE/sizeof(uint32_t)];
		memset(t_32, 0x0, sizeof(struct BlockBuffer));

		for(uint32_t k = 0; k < bs_over_32 && current_block < n_blocks; k++){
			
			double_indr_count+=1;

			// allocate double indirect block
			uint32_t local_double_inode = allocate_block();

			// allocate the block buffer for double indirect
			uint32_t d_32[BLOCK_SIZE/sizeof(uint32_t)];
			memset(d_32,0x0,sizeof(struct BlockBuffer));

			for(uint32_t j = 0; j < bs_over_32 && current_block < n_blocks; j++){

				indirect_count+=1;

				// allocate local indirect pointer first
				uint32_t local_indr_block = allocate_block();

				uint32_t i_32[BLOCK_SIZE/sizeof(uint32_t)];
				memset(i_32,0x0,sizeof(struct BlockBuffer));

				for(uint32_t i = 0; i < bs_over_32 && current_block < n_blocks; i++){
					i_32[i] = block_walker;
					block_walker++;
					current_block++;
					write_to_bitmap(&bitmap,(current_block%BLOCKS_PER_GROUP));
				}

				write_blocks(i_32,local_indr_block,1);

				// then we insert a new entry to the doubly indirect
				d_32[j] = local_indr_block;

			}

			write_blocks(d_32,local_double_inode,1);

			// insert entry of double indirect into triple indireect
			t_32[k] = local_double_inode;

		};
		
		write_blocks(t_32,node->i_block[14],1);

	}

	// update the inode i->blocks information
	uint32_t total_blocks = n_blocks+indirect_count+double_indr_count+triple_indr_count; 
	node->i_blocks = total_blocks;

	superblock.s_free_blocks_count-=total_blocks;
}

// Menyimpan inode yang sudah di-update ke disk
void sync_node(struct EXT2Inode *inode, uint32_t inode_num) {
    uint32_t bgd_idx = inode_to_bgd(inode_num);
    uint32_t local_idx = inode_to_local(inode_num);

    struct BlockBuffer temporaryBuf;
    memset(&temporaryBuf, 0, BLOCK_SIZE);

    read_blocks(temporaryBuf.buf, bgdt.table[bgd_idx].bg_inode_table + (local_idx / INODES_PER_TABLE), 1);
    
    struct EXT2Inode *inode_table = (struct EXT2Inode *)temporaryBuf.buf;
    inode_table[local_idx % INODES_PER_TABLE] = *inode;

    write_blocks(temporaryBuf.buf, bgdt.table[bgd_idx].bg_inode_table + (local_idx / INODES_PER_TABLE), 1);
}

void sync_sb_bgdt(void){
	struct BlockBuffer buffer;
	memset(&buffer, 0x0, BLOCK_SIZE);
	memcpy(&buffer, &superblock, sizeof(superblock));
	write_blocks(buffer.buf, 1, 1);
	memset(&buffer, 0x0, BLOCK_SIZE);
	memcpy(&buffer, &bgdt, sizeof(bgdt));
	write_blocks(buffer.buf, 2, 1);
}