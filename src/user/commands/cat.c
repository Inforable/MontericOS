#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/stdio.h"

/**
 * @brief Implementasi command "cat" untuk menampilkan isi file
 *
 * Fungsi ini membaca dan menampilkan isi dari sebuah file ke layar konsol.
 * Proses kerjanya:
 * 1. Memeriksa apakah nama file sudah disediakan oleh user
 * 2. Menyiapkan request untuk membaca file dari filesystem
 * 3. Melakukan syscall untuk membaca isi file
 * 4. Menampilkan isi file atau pesan error jika terjadi kesalahan
 *
 * @param argc Jumlah argumen yang diberikan user (tidak termasuk nama command)
 * @param argv Array of strings yang berisi argumen (argv[0] adalah nama file)
 *
 * @return int Status eksekusi command:
 *         0 = Berhasil menampilkan isi file
 *         1 = Terjadi error (argumen tidak lengkap atau file tidak ditemukan)
 */
int cmd_cat(int argc, char **argv)
{
    // Cek apakah user memberikan nama file
    if (argc < 1)
    {
        fputs("Usage: cat <filename>\n", stderr);
        return 1; // Return error code
    }

    char parent_path[MAX_LINE_LENGTH];
    get_parent_path(argv[0], parent_path);

    // Navigasi ke direktori induk
    uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
    if (parent_inode == 0)
    {
        fputs("Error: Invalid path - directory not found\n", stderr);
        return 1;
    }

    // Ambil nama file dari path
    char *filename = get_filename_from_path(argv[0]);

    // Baca file
    struct EXT2DriverRequest request;
    static char buffer[DISK_SIZE]; // Buffer statis untuk menghindari masalah pada stack

    request.buf = buffer;
    request.buffer_size = sizeof(buffer);
    request.name = filename;
    request.name_len = strlen(filename);
    request.parent_inode = parent_inode;

    int8_t result;
    syscall(SYS_READ, (uint32_t)&request, (uint32_t)&result, 0);

    if (result == 0)
    {
        set_text_color(stdout, BIOS_WHITE); // Set warna teks ke putih
        fputs(buffer, stdout);              // Tulis isi file ke layar
        fputs("\n", stdout);                // Tambahkan newline di akhir untuk readability
        return 0;                           // Return success code
    }
    else
    {
        if (result == 1)
            fputs("Error: Not a regular file (possibly a directory)\n", stderr);
        else if (result == 2)
            fputs("Error: File too large or not found\n", stderr);
        else if (result == -1)
            fputs("Error: Invalid parameters or issues with parent directory\n", stderr);
        else
            fputs("Error: Unknown error occurred while reading file\n", stderr);

        return 1; // Return error code
    }
}