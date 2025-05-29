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
    bool move_mode;     // -m flag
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
        
        // Hapus file/folder tujuan yang sudah ada menggunakan rm
        RmFlags rm_flags = mv_to_rm_flags(flags);
        rm_flags.interactive = false;
        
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
    cp_flags.interactive = false; 
    
    int copy_result;
    if (old_is_dir) {
        // Untuk direktori, menggunakan copy_directory_recursive
        copy_result = copy_directory_recursive(old_name, new_name, &cp_flags);
    } else {
        // Untuk file biasa, menggunakan copy_file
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
    
    // Hapus file/folder asli menggunakan rm
    RmFlags rm_flags = mv_to_rm_flags(flags);
    rm_flags.interactive = false;
    rm_flags.verbose = false;
    
    int delete_result;
    if (old_is_dir) {
        // Untuk direktori, menggunakan delete_directory_recursive
        delete_result = delete_directory_recursive(old_name, &rm_flags);
    } else {
        // Untuk file biasa, menggunakan delete_file
        delete_result = delete_file(old_name, &rm_flags);
    }
    
    if (delete_result != 0) {
        set_text_color(stderr, BIOS_YELLOW);
        fputs("mv: warning: could not remove '", stderr);
        fputs(old_name, stderr);
        fputs("' after copying\n", stderr);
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

// Helper function untuk moving file dan diretori ke lokasi lain
int move_entry(const char* old_name, const char* new_path, MvFlags* flags) {
    bool old_is_dir, new_is_dir;
    
    // Cek apakah file/folder source ada
    if (!path_exists(old_name, &old_is_dir)) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: cannot access '", stderr);
        fputs(old_name, stderr);
        fputs("': No such file or directory\n", stderr);
        return 1;
    }
    
    // Cek apakah destination path ada dan cek apakah direktori
    if (!path_exists(new_path, &new_is_dir)) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: cannot move to '", stderr);
        fputs(new_path, stderr);
        fputs("': No such directory\n", stderr);
        return 1;
    }
    
    if (!new_is_dir) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: target '", stderr);
        fputs(new_path, stderr);
        fputs("' is not a directory\n", stderr);
        return 1;
    }
    
    // Membuat path lengkap untuk destination (direktori + nama file)
    char dest_full_path[MAX_PATH_LENGTH];
    strcpy(dest_full_path, new_path);
    
    if (dest_full_path[strlen(dest_full_path)-1] != '/') {
        strcat(dest_full_path, "/");
    }
    
    // Menambahkan nama file/folder dari source
    char* source_filename = get_filename_from_path(old_name);
    strcat(dest_full_path, source_filename);
    
    // Cek apakah file dengan nama yang sama sudah ada di destinasi
    bool dest_file_is_dir;
    if (path_exists(dest_full_path, &dest_file_is_dir)) {
        if (flags->interactive) {
            fputs("mv: overwrite '", stdout);
            fputs(dest_full_path, stdout);
            fputs("'?", stdout);
            if (!get_user_confirmation_mv("")) {
                if (flags->verbose) {
                    fputs("'", stdout);
                    fputs(old_name, stdout);
                    fputs("' -> '", stdout);
                    fputs(dest_full_path, stdout);
                    fputs("' skipped\n", stdout);
                }
                return 0;
            }
        }
        
        if (dest_file_is_dir && !old_is_dir) {
            set_text_color(stderr, BIOS_RED);
            fputs("mv: cannot overwrite directory '", stderr);
            fputs(dest_full_path, stderr);
            fputs("' with non-directory\n", stderr);
            return 1;
        }
        
        if (!dest_file_is_dir && old_is_dir) {
            set_text_color(stderr, BIOS_RED);
            fputs("mv: cannot overwrite non-directory '", stderr);
            fputs(dest_full_path, stderr);
            fputs("' with directory\n", stderr);
            return 1;
        }
        
        // Hapus file yang sudah ada di destination
        RmFlags rm_flags = mv_to_rm_flags(flags);
        rm_flags.interactive = false; 
        
        int delete_result;
        if (dest_file_is_dir) {
            delete_result = delete_directory_recursive(dest_full_path, &rm_flags);
        } else {
            delete_result = delete_file(dest_full_path, &rm_flags);
        }
        
        if (delete_result != 0) {
            set_text_color(stderr, BIOS_RED);
            fputs("mv: cannot remove '", stderr);
            fputs(dest_full_path, stderr);
            fputs("': Permission denied\n", stderr);
            return 1;
        }
    }
    
    // Copy file/folder ke destinasi menggunakan cp
    CpFlags cp_flags = mv_to_cp_flags(flags);
    cp_flags.interactive = false;
    
    int copy_result;
    if (old_is_dir) {
        copy_result = copy_directory_recursive(old_name, dest_full_path, &cp_flags);
    } else {
        copy_result = copy_file(old_name, dest_full_path, &cp_flags);
    }
    
    if (copy_result != 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: failed to copy '", stderr);
        fputs(old_name, stderr);
        fputs("' to '", stderr);
        fputs(dest_full_path, stderr);
        fputs("'\n", stderr);
        return 1;
    }
    
    // Hapus file/folder asli menggunakan rm
    RmFlags rm_flags = mv_to_rm_flags(flags);
    rm_flags.interactive = false;
    rm_flags.verbose = false;
    
    int delete_result;
    if (old_is_dir) {
        delete_result = delete_directory_recursive(old_name, &rm_flags);
    } else {
        delete_result = delete_file(old_name, &rm_flags);
    }
    
    if (delete_result != 0) {
        set_text_color(stderr, BIOS_YELLOW);
        fputs("mv: warning: could not remove '", stderr);
        fputs(old_name, stderr);
        fputs("' after copying\n", stderr);
    }
    
    if (flags->verbose) {
        if (old_is_dir) {
            fputs("moved directory '", stdout);
        } else {
            fputs("moved file '", stdout);
        }
        fputs(old_name, stdout);
        fputs("' -> '", stdout);
        fputs(dest_full_path, stdout);
        fputs("'\n", stdout);
    }
    
    return 0;
}

// Helper function untuk parsing argumen mv
int mv_parser(int argc, char** argv, char** old_name, char** new_name, MvFlags* flags_out) {
    int arg_index = 0;
    
    // Inisialisasi semua flags adalah false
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
                    return 1; // Invalid flag
            }
        }
        arg_index++;
    }
    
    if (!flags_out->rename_mode && !flags_out->move_mode) {
        return -1; 
    }
    
    if (flags_out->rename_mode && flags_out->move_mode) {
        return -1;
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
    
    int result = 0;
    
    if (operation_flags.rename_mode) {
        // Rename
        result = rename_entry(old_name, new_name, &operation_flags);
    } else if (operation_flags.move_mode) {
        // Move 
        result = move_entry(old_name, new_name, &operation_flags);
    } else {
        set_text_color(stderr, BIOS_RED);
        fputs("mv: internal error - no mode specified\n", stderr);
        result = -1;
    }
    
    set_text_color(stderr, BIOS_LIGHT_GRAY);
    return result;
}