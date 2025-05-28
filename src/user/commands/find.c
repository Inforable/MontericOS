#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/stdio.h"

// Struct untuk menyimpasn hasil pencarian
struct FindResult
{
    char path[256];    // Path lengkap dari file/folder yang ditemukan
    uint32_t inode;    // Nomor inode dari file/folder
    bool is_directory; // Apakah ini direktori atau file
};

// Buffer untuk menyimpan hasil pencarian
static struct FindResult results[100]; // Maksnya di-set 100 dulu
static int result_count = 0;

int search_in_directory(uint32_t dir_inode, const char *target_name, uint8_t name_len, const char *current_path);

int cmd_find(int argc, char **argv)
{
    if (argc < 1)
    {
        set_text_color(stderr, BIOS_RED);
        fputs("Usage: find <filename_or_dirname>\n", stderr);
        return 1; // Error karena argumen tidak lengkap
    }

    const char *target_name = argv[0];
    uint8_t name_len = strlen(target_name);

    // clear hasil pencarian
    result_count = 0;
    memset(results, 0, sizeof(results));

    set_text_color(stdout, BIOS_WHITE);
    fputs("Searching for '", stdout);
    fputs(target_name, stdout);
    fputs("' in filesystem...\n", stdout);

    // Search dimulai dari root inode (inode 2)
    int total_found = search_in_directory(ROOT_INODE, target_name, name_len, "");

    // Mengecek error in method search_in_directory
    if (total_found < 0)
    {
        set_text_color(stderr, BIOS_RED);
        fputs("Error: Cannot access filesystem or directory\n", stderr);
        set_text_color(stderr, BIOS_WHITE);
        return -1;
    }

    if (result_count == 0)
    { // Jika tidak ditemukan entry dengan nama yang diminta user
        set_text_color(stdout, BIOS_YELLOW);
        fputs("No files or directories found with name '", stdout);
        fputs(target_name, stdout);
        fputs("'\n", stdout);
        set_text_color(stdout, BIOS_WHITE);
        return 2; // Tidak ada hasil ditemukan
    }

    fputs("\nFound ", stdout);
    char count_str[16];
    itoa(result_count, count_str, 10); // Konversi dari integer (desimal) ke string
    fputs(count_str, stdout);
    fputs(" entry(s):\n", stdout);

    // Tampilkan semua hasil yang ditemukan
    for (int i = 0; i < result_count; i++)
    {
        if (results[i].is_directory)
        {
            set_text_color(stdout, BIOS_LIGHT_BLUE);
            fputs("[DIR]  ", stdout);
        }
        else
        {
            set_text_color(stdout, BIOS_WHITE);
            fputs("[FILE] ", stdout);
        }

        set_text_color(stdout, BIOS_LIGHT_CYAN);
        fputs(results[i].path, stdout);

        set_text_color(stdout, BIOS_DARK_GRAY);
        fputs(" (inode: ", stdout);
        char inode_str[16];
        itoa(results[i].inode, inode_str, 10);
        fputs(inode_str, stdout);
        fputs(")\n", stdout);
    }

    set_text_color(stdout, BIOS_WHITE);
    return 0; //
}

// Helper function untuk mencari di dalam direktori
int search_in_directory(uint32_t dir_inode, const char *target_name, uint8_t name_len, const char *current_path)
{
    // Validasi input
    if (target_name == NULL || name_len == 0)
    {
        return -1; // Invalid parameters
    }

    // Baca direktori untuk mendapatkan list entries
    uint8_t dir_data[512];
    struct EXT2DriverRequest list_req = {
        .buf = dir_data,
        .parent_inode = dir_inode,
        .buffer_size = sizeof(dir_data)};

    int8_t result;
    syscall(SYS_LIST_DIR, (uint32_t)&list_req, (uint32_t)&result, 0); // Read Directory

    if (result != 0)
    {
        return -1; // Error reading directory
    }

    struct EXT2Inode dir_inode_data; // Menyimpan inode direktori
    struct EXT2DriverRequest dir_req = {
        .buf = &dir_inode_data,
        .parent_inode = dir_inode,
        .name = ".",
        .name_len = 1,
        .buffer_size = sizeof(dir_inode_data),
        .is_directory = true};

    syscall(SYS_READ_DIR, (uint32_t)&dir_req, (uint32_t)&result, 0); // Read Inode Directory
    if (result != 0)
    {
        return -1; // Error reading directory inode
    }

    uint32_t offset = 0;
    int found_count = 0;

    // Iterasi semua entries dalam direktori
    while (offset < dir_inode_data.i_size && result_count < 100)
    {
        struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(dir_data + offset);

        // Validasi apakah entry masih valid atau engga (based on inode sama rec_len)
        if (entry->inode == 0 || entry->rec_len == 0)
        {
            break;
        }

        // Validasi rec_len (jangan lebih dari BLOCK_SIZE dan jangan kurang dari ukuran minimum entry)
        if (entry->rec_len > 512 || entry->rec_len < sizeof(struct EXT2DirectoryEntry))
        {
            break;
        }

        // Get entry name
        char *entry_name;
        syscall(SYS_GET_ENTRY_NAME, (uint32_t)entry, (uint32_t)&entry_name, 0); // Ekstrak nama entry

        // Skip entries "." dan ".."
        if (strcmp(entry_name, ".") != 0 && strcmp(entry_name, "..") != 0)
        {
            if (entry->name_len == name_len &&
                memcmp(entry_name, target_name, name_len) == 0)
            { // Cocok atau tidak dengan entry yang dicari

                if (result_count < 100)
                { // Masukkan hasil jika masih dalam batas
                    // Build full path
                    strcpy(results[result_count].path, current_path);
                    if (current_path[strlen(current_path) - 1] != '/')
                    {
                        strcat(results[result_count].path, "/");
                    }
                    strcat(results[result_count].path, entry_name);

                    results[result_count].inode = entry->inode;
                    results[result_count].is_directory = (entry->file_type == EXT2_FT_DIR);
                    result_count++;
                    found_count++;
                }
            }

            // Iterasi jika entry adalah folder
            if (entry->file_type == EXT2_FT_DIR)
            {
                char new_path[256];
                // Build path untuk subdirektori
                strcpy(new_path, current_path);
                if (current_path[strlen(current_path) - 1] != '/')
                {
                    strcat(new_path, "/");
                }
                strcat(new_path, entry_name);

                // Rekursi ke subdirektori
                int recursive_result = search_in_directory(entry->inode, target_name, name_len, new_path);

                // Handle error dari rekursi
                if (recursive_result > 0)
                {
                    found_count += recursive_result;
                }
            }
        }
        offset += entry->rec_len; // Lanjut ke entry berikutnya
    }
    return found_count;
}