#include "header/filesystem/ext2.h"
#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"
#include "header/stdlib/stdio.h"
#include <stdbool.h>

#define MAX_PATH_LENGTH 256

// Define CpFlags and RmFlags structs to match cp.c and rm.c
typedef struct {
    bool recursive;
    bool interactive;
    bool verbose;
} CpFlags;

typedef struct {
    bool recursive;
    bool force;
    bool interactive;
    bool verbose;
} RmFlags;

typedef struct {
    bool rename_mode;   // -r flag
    bool move_mode;     // -m flag (Belum implementasi)
    bool interactive;   // -i flag
    bool verbose;       // -v flag
} MvFlags;

// Forward declarations dari cp.c dan rm.c
extern int copy_file(const char *src_path, const char *dest_path, CpFlags *flags);
extern int copy_directory_recursive(const char *src_path, const char *dest_path, CpFlags *flags);
extern int delete_file(const char *path, RmFlags *flags);
extern int delete_directory_recursive(const char *path, RmFlags *flags);

// Helper function untuk konfirmasi dari pengguna
bool get_user_confirmation_mv(const char* message) {
    fputs(message, stdout);
    fputs(" (y/N): ", stdout);
    char response;
    syscall(SYS_GET_KEYBOARD, (uint32_t)&response, 0, 0);
    fputs("\n", stdout);
    
    return (response == 'y' || response == 'Y');
}

// Convert MvFlags ke CpFlags
CpFlags mv_to_cp_flags(MvFlags *mv_flags) {
    CpFlags cp_flags = {
        .recursive = true,  // mv always supports directories
        .interactive = mv_flags->interactive,
        .verbose = mv_flags->verbose
    };
    return cp_flags;
}

// Convert MvFlags ke RmFlags
RmFlags mv_to_rm_flags(MvFlags *mv_flags) {
    RmFlags rm_flags = {
        .recursive = true,  // mv always supports directories
        .force = false,     // mv should not force delete
        .interactive = mv_flags->interactive,
        .verbose = mv_flags->verbose
    };
    return rm_flags;
}

// Helper function untuk renaming file dan folder menggunakan copy + delete
int rename_entry(const char* old_name, const char* new_name, MvFlags* flags) {
    bool old_is_dir, new_is_dir;
    
    // Cek apakah file/folder sumber ada
    if (!path_exists(old_name, &old_is_dir)) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: cannot access '", stderr);
        fputs(old_name, stderr);
        fputs("': No such file or directory\n", stderr);
        return 1;
    }
    
    // Cek apakah nama baru valid dan handle konflik
    if (path_exists(new_name, &new_is_dir)) {
        // Interactive confirmation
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
        
        // Jika tujuan adalah direktori dan sumber bukan direktori
        if (new_is_dir && !old_is_dir) {
            set_text_color(stderr, BIOS_RED);
            fputs("mv: cannot overwrite directory '", stderr);
            fputs(new_name, stderr);
            fputs("' with non-directory\n", stderr);
            return 1;
        }
        
        // Jika tujuan bukan direktori dan sumber adalah direktori
        if (!new_is_dir && old_is_dir) {
            set_text_color(stderr, BIOS_RED);
            fputs("mv: cannot overwrite non-directory '", stderr);
            fputs(new_name, stderr);
            fputs("' with directory\n", stderr);
            return 1;
        }
        
        // Hapus file/folder tujuan yang sudah ada menggunakan rm function
        RmFlags rm_flags = mv_to_rm_flags(flags);
        rm_flags.interactive = false;  // Sudah dikonfirmasi di atas
        
        int delete_result;
        if (new_is_dir) {
            delete_result = delete_directory_recursive(new_name, &rm_flags);
        } else {
            delete_result = delete_file(new_name, &rm_flags);
        }
        
        if (delete_result != 0) {
            set_text_color(stderr, BIOS_RED);
            fputs("mv: cannot remove '", stderr);
            fputs(new_name, stderr);
            fputs("': Permission denied\n", stderr);
            return 1;
        }
    }
    
    // Copy file/folder dari old_name ke new_name menggunakan cp function
    CpFlags cp_flags = mv_to_cp_flags(flags);
    cp_flags.interactive = false;  // Sudah dikonfirmasi di atas jika perlu
    
    int copy_result;
    if (old_is_dir) {
        // Untuk direktori, gunakan copy_directory_recursive
        copy_result = copy_directory_recursive(old_name, new_name, &cp_flags);
    } else {
        // Untuk file biasa, gunakan copy_file
        copy_result = copy_file(old_name, new_name, &cp_flags);
    }
    
    if (copy_result != 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: failed to copy '", stderr);
        fputs(old_name, stderr);
        fputs("' to '", stderr);
        fputs(new_name, stderr);
        fputs("'\n", stderr);
        return 1;
    }
    
    // Hapus file/folder asli menggunakan rm function
    RmFlags rm_flags = mv_to_rm_flags(flags);
    rm_flags.interactive = false;  // Tidak perlu konfirmasi untuk hapus source
    rm_flags.verbose = false;      // Tidak perlu verbose untuk hapus source
    
    int delete_result;
    if (old_is_dir) {
        // Untuk direktori, gunakan delete_directory_recursive
        delete_result = delete_directory_recursive(old_name, &rm_flags);
    } else {
        // Untuk file biasa, gunakan delete_file
        delete_result = delete_file(old_name, &rm_flags);
    }
    
    if (delete_result != 0) {
        set_text_color(stderr, BIOS_YELLOW);
        fputs("mv: warning: could not remove '", stderr);
        fputs(old_name, stderr);
        fputs("' after copying\n", stderr);
        // Don't return error here, copy was successful
    }
    
    if (flags->verbose) {
        if (old_is_dir) {
            fputs("renamed directory '", stdout);
        } else {
            fputs("renamed file '", stdout);
        }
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
        return 5; // No mode specified
    }
    
    if (flags_out->rename_mode && flags_out->move_mode) {
        return 6; // Both modes specified
    }
    
    // Parse old name
    if (arg_index < argc) {
        strcpy(old_temp, argv[arg_index]);
        normalize_path(old_temp);
        arg_index++;
    } else {
        return 3; // Missing old name
    }
    
    // Parse new name
    if (arg_index < argc) {
        strcpy(new_temp, argv[arg_index]);
        normalize_path(new_temp);
        arg_index++;
    } else {
        return 4; // Missing new name
    }
    
    // Check for extra arguments
    if (arg_index < argc) {
        return 2; // Too many arguments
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
        // Rename mode - menggunakan copy + delete dari cp.c dan rm.c
        result = rename_entry(old_name, new_name, &operation_flags);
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