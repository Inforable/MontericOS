#include "header/filesystem/ext2.h"
#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"
#include "header/stdlib/stdio.h"
#include <stdbool.h>

#define BLOCK_SIZE 512
#define MAX_PATH_LENGTH 256

typedef struct {
    bool rename_mode;   // -r flag
    bool move_mode;     // -m flag (Belum implementasi)
    bool interactive;   // -i flag
    bool verbose;       // -v flag
} MvFlags;

// Helper function untuk konfirmasi dari pengguna
bool get_user_confirmation_mv(const char* message) {
    fputs(message, stdout);
    fputs(" (y/N): ", stdout);
    char response;
    syscall(4, (uint32_t)&response, 1, 0);
    
    return (response == 'y' || response == 'Y');
}

// Helper function untuk memeriksa apakah file atau direktori ada
bool file_exists_mv(const char* filename, bool* is_dir) {
    struct EXT2DriverRequest request = {0};
    char buffer[BLOCK_SIZE];
    
    request.buf = buffer;
    request.name = (char*)filename;
    request.name_len = strlen(filename);
    request.parent_inode = state.current_dir_inode;
    request.buffer_size = BLOCK_SIZE;
    
    // Mencoba membaca sebagai file
    uint8_t result;
    syscall(0, (uint32_t)&request, (uint32_t)&result, 0); // 0 untuk file biasa
    
    if (result == 0) {
        *is_dir = false;
        return true;
    }
    
    // Mencoba membaca sebagai direktori
    syscall(1, (uint32_t)&request, (uint32_t)&result, 0); // 1 untuk direktori
    
    if (result == 0) {
        *is_dir = true;
        return true;
    }
    
    return false;
}

// Helper function untuk renaming file
int rename_file(const char* old_name, const char* new_name, MvFlags* flags) {
    struct EXT2DriverRequest request = {0};
    char buffer[BLOCK_SIZE];
    bool old_is_dir, new_is_dir;
    
    // Cek apakah file sumber ada
    if (!file_exists_mv(old_name, &old_is_dir)) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: cannot access '", stderr);
        fputs(old_name, stderr);
        fputs("': No such file or directory\n", stderr);
        return 1;
    }
    
    // Cek apakah nama baru valid
    if (file_exists_mv(new_name, &new_is_dir)) {
        if (flags->interactive) {
            fputs("mv: overwrite '", stdout);
            fputs(new_name, stdout);
            fputs("'?", stdout);
            if (!get_user_confirmation_mv("")) {
                if (flags->verbose) {
                    fputs("'", stdout);
                    fputs(old_name, stdout);
                    fputs("' -> '", stdout);
                    fputs(new_name, stdout);
                    fputs("' skipped\n", stdout);
                }
                return 0;
            }
        }
        
        // JIka tujuan adalah direktori dan sumber bukan direktori
        if (new_is_dir && !old_is_dir) {
            set_text_color(stderr, BIOS_RED);
            fputs("mv: cannot overwrite directory '", stderr);
            fputs(new_name, stderr);
            fputs("' with non-directory\n", stderr);
            return 1;
        }
        
        // JIka tujuan bukan direktori dan sumber adalah direktori
        request.buf = NULL;
        request.buffer_size = 0;
        request.name = (char*)new_name;
        request.name_len = strlen(new_name);
        request.parent_inode = state.current_dir_inode;
        request.is_directory = new_is_dir;
        
        int8_t delete_result;
        syscall(3, (uint32_t)&request, (uint32_t)&delete_result, 0);
        
        if (delete_result != 0) {
            set_text_color(stderr, BIOS_RED);
            fputs("mv: cannot remove '", stderr);
            fputs(new_name, stderr);
            fputs("': Permission denied\n", stderr);
            return 1;
        }
    }
    
    // Membaca informasi file lama
    request.buf = buffer;
    request.name = (char*)old_name;
    request.name_len = strlen(old_name);
    request.parent_inode = state.current_dir_inode;
    request.buffer_size = BLOCK_SIZE;
    
    uint8_t read_result;
    syscall(0, (uint32_t)&request, (uint32_t)&read_result, 0);
    
    if (read_result != 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: cannot read '", stderr);
        fputs(old_name, stderr);
        fputs("': Permission denied\n", stderr);
        return 1;
    }
    
    // Membuat file baru dengan nama baru
    request.name = (char*)new_name;
    request.name_len = strlen(new_name);
    request.is_directory = old_is_dir;
    
    uint8_t write_result;
    syscall(2, (uint32_t)&request, (uint32_t)&write_result, 0);
    
    if (write_result != 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: cannot create '", stderr);
        fputs(new_name, stderr);
        fputs("': Permission denied or disk full\n", stderr);
        return 1;
    }
    
    // Hapus file lama
    request.buf = NULL;
    request.buffer_size = 0;
    request.name = (char*)old_name;
    request.name_len = strlen(old_name);
    request.parent_inode = state.current_dir_inode;
    request.is_directory = old_is_dir;
    
    int8_t delete_old_result;
    syscall(3, (uint32_t)&request, (uint32_t)&delete_old_result, 0);
    
    if (delete_old_result != 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: warning: could not remove '", stderr);
        fputs(old_name, stderr);
        fputs("' after copying\n", stderr);
    }
    
    if (flags->verbose) {
        fputs("'", stdout);
        fputs(old_name, stdout);
        fputs("' -> '", stdout);
        fputs(new_name, stdout);
        fputs("'\n", stdout);
    }
    
    return 0;
}

// Helper function untuk parsing argumen mv
int mv_parser(int argc, char** argv, char** old_name, char** new_name, MvFlags* flags_out) {
    int arg_index = 0;
    
    // Initialize flags to false
    flags_out->rename_mode = false;
    flags_out->move_mode = false;
    flags_out->interactive = false;
    flags_out->verbose = false;
    
    static char old_temp[MAX_PATH_LENGTH];
    static char new_temp[MAX_PATH_LENGTH];
    
    // Parse flags
    while (arg_index < argc && argv[arg_index][0] == '-') {
        if (argv[arg_index][1] == '-' && argv[arg_index][2] == '\0') {
            arg_index++;
            break;
        }
        
        if (argv[arg_index][1] == '\0') {
            break;
        }
        
        // Proses each flag character
        for (int j = 1; argv[arg_index][j] != '\0'; j++) {
            char current_flag = argv[arg_index][j];
            switch (current_flag) {
                case 'r':
                    flags_out->rename_mode = true;
                    break;
                case 'm':
                    flags_out->move_mode = true;
                    break;
                case 'i':
                    flags_out->interactive = true;
                    break;
                case 'v':
                    flags_out->verbose = true;
                    break;
                default:
                    return 1; // Unknown flag
            }
        }
        arg_index++;
    }
    
    if (!flags_out->rename_mode && !flags_out->move_mode) {
        return -1; // No mode specified
    }
    
    if (flags_out->rename_mode && flags_out->move_mode) {
        return -1; // Both modes specified
    }
    
    // Parse old name
    if (arg_index < argc) {
        strcpy(old_temp, argv[arg_index]);
        normalize_path(old_temp);
        arg_index++;
    } else {
        return -1; // Missing old name
    }
    
    // Parse new name
    if (arg_index < argc) {
        strcpy(new_temp, argv[arg_index]);
        normalize_path(new_temp);
        arg_index++;
    } else {
        return -1; // Missing new name
    }
    
    // Check for extra arguments
    if (arg_index < argc) {
        return -1; // Too many arguments
    }
    
    *old_name = old_temp;
    *new_name = new_temp;
    
    return 0; // Success
}

int cmd_mv(int argc, char** argv) {
    MvFlags operation_flags = {0};
    int parser_status;
    char* old_name;
    char* new_name;
    
    // Parse arguments
    parser_status = mv_parser(argc, argv, &old_name, &new_name, &operation_flags);
    
    if (parser_status != 0) {
        set_text_color(stderr, BIOS_RED);
        switch (parser_status) {
            case 1:
                fputs("mv: invalid option\n", stderr);
                break;
            case 2:
                fputs("mv: too many arguments\n", stderr);
                break;
            case 3:
                fputs("mv: missing source file argument\n", stderr);
                break;
            case 4:
                fputs("mv: missing destination file argument\n", stderr);
                break;
            case 5:
                fputs("mv: must specify either -r (rename) or -m (move) flag\n", stderr);
                break;
            case 6:
                fputs("mv: cannot specify both -r and -m flags\n", stderr);
                break;
            default:
                fputs("mv: unknown parsing error\n", stderr);
        }
        set_text_color(stderr, BIOS_LIGHT_GRAY);
        return parser_status;
    }
    
    // Execute operation based on mode
    int result = 0;
    
    if (operation_flags.rename_mode) {
        // Rename mode - only works in current directory
        result = rename_file(old_name, new_name, &operation_flags);
    } else if (operation_flags.move_mode) {
        // Move mode - not implemented yet
        set_text_color(stderr, BIOS_RED);
        fputs("mv: move mode (-m) not implemented yet\n", stderr);
        set_text_color(stderr, BIOS_LIGHT_GRAY);
        result = 1;
    }
    
    set_text_color(stderr, BIOS_LIGHT_GRAY);
    return result;
}