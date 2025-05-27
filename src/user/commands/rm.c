#include "header/user/command.h"
#include "header/user/syscall.h"

int cmd_rm(int argc, char **argv)
{
    // Cek apakah user memberikan nama file atau direktori
    if (argc < 1)
    {
        fputs("Usage: rm <filename>\n", stderr);
        return 1; // Return error code
    }

    struct EXT2DriverRequest request;
    request.buf = NULL; // Tidak perlu buffer untuk menghapus
    request.buffer_size = 0;
    request.name = argv[0];
    request.name_len = strlen(argv[0]);
    request.parent_inode = state.current_dir_inode;
    request.is_directory = false; // Asumsikan ini adalah file biasa

    int8_t result;
    syscall(SYS_DELETE, (uint32_t)&request, (uint32_t)&result, 0);

    if (result == 0)
    {
        set_text_color(stdout, BIOS_WHITE);
        fputs("File deleted successfully.\n", stdout);
        return 0; // Berhasil
    }
    else
    {
        fputs("Error: Unable to delete file.\n", stderr);
        return 1; // Gagal
    }
}