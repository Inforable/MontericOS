#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/filesystem/ext2.h"
#include "header/stdlib/string.h"
#include <stdbool.h>

typedef struct {
    bool recursive;
    bool force;
    bool interactive;
    bool verbose;
} RmFlags;

bool get_user_confirmation(const char *path) {
    fputs("rm: remove '", stdout);
    fputs(path, stdout);
    fputs("'? (y/n) ", stdout);
    
    char response;
    syscall(SYS_GET_KEYBOARD, (uint32_t)&response, 0, 0);
    fputs("\n", stdout);
    
    return (response == 'y' || response == 'Y');
}

int delete_file(const char *path, RmFlags *flags) {
  char parent_path[MAX_PATH_LENGTH];
  get_parent_path(path, parent_path);
  
  uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
  if (parent_inode == 0) {
    if (!flags->force) {
      set_text_color(stderr, BIOS_RED);
      fputs("rm: cannot remove '", stderr);
      fputs(path, stderr);
      fputs("': No such file or directory\n", stderr);
    }
    return 1;
  }
  
  char *filename = get_filename_from_path(path);
  
  if (flags->interactive && !flags->force) {
    if (!get_user_confirmation(path)) {
      return 0;
    }
  }
  
  struct EXT2DriverRequest request = {
    .buf = NULL,
    .buffer_size = 0,
    .parent_inode = parent_inode,
    .name = filename,
    .name_len = strlen(filename),
    .is_directory = false
  };
  
  int8_t result;
  syscall(SYS_DELETE, (uint32_t)&request, (uint32_t)&result, 0);
  
  if (result != 0 && !flags->force) {
    set_text_color(stderr, BIOS_RED);
    fputs("rm: cannot remove '", stderr);
    fputs(path, stderr);
    fputs("': Permission denied\n", stderr);
    return 1;
  } else if (flags->verbose && result == 0) {
    fputs("removed '", stdout);
    fputs(path, stdout);
    fputs("'\n", stdout);
  }
  
  return (result != 0);
}

int delete_empty_directory(const char *path, RmFlags *flags) {
    char parent_path[MAX_PATH_LENGTH];
    get_parent_path(path, parent_path);
    
    uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
    if (parent_inode == 0) {
        if (!flags->force) {
            set_text_color(stderr, BIOS_RED);
            fputs("rm: cannot remove '", stderr);
            fputs(path, stderr);
            fputs("': No such directory\n", stderr);
        }
        return 1;
    }
    
    char *dirname = get_filename_from_path(path);
    
    if (flags->interactive && !flags->force) {
        if (!get_user_confirmation(path)) {
            return 0;
        }
    }
    
    struct EXT2DriverRequest request = {
        .buf = NULL,
        .buffer_size = 0,
        .parent_inode = parent_inode,
        .name = dirname,
        .name_len = strlen(dirname),
        .is_directory = true
    };
    
    int8_t result;
    syscall(SYS_DELETE, (uint32_t)&request, (uint32_t)&result, 0);
    
    if (result != 0 && !flags->force) {
        set_text_color(stderr, BIOS_RED);
        fputs("rm: cannot remove '", stderr);
        fputs(path, stderr);
        fputs("': Directory not empty or permission denied\n", stderr);
        return 1;
    } else if (flags->verbose && result == 0) {
        fputs("removed directory '", stdout);
        fputs(path, stdout);
        fputs("'\n", stdout);
    }
    
    return (result != 0);
}

int delete_directory_recursive(const char *path, RmFlags *flags) {
    if (!flags->recursive) {
        set_text_color(stderr, BIOS_RED);
        fputs("rm: cannot remove '", stderr);
        fputs(path, stderr);
        fputs("': Is a directory\n", stderr);
        return 1;
    }
    
    if (flags->interactive && !flags->force) {
        if (!get_user_confirmation(path)) {
            return 0;
        }
    }
    
    uint32_t dir_inode = navigate_to_path(path, state.current_dir_inode, false);
    if (dir_inode == 0) {
        if (!flags->force) {
            set_text_color(stderr, BIOS_RED);
            fputs("rm: cannot access '", stderr);
            fputs(path, stderr);
            fputs("': No such directory\n", stderr);
        }
        return flags->force ? 0 : 1;
    }
    
    DirectoryEntry entries[MAX_ENTRIES];
    int entry_count = list_directory(dir_inode, entries, MAX_ENTRIES);
    
    if (entry_count < 0 && !flags->force) {
        set_text_color(stderr, BIOS_RED);
        fputs("rm: error reading directory '", stderr);
        fputs(path, stderr);
        fputs("'\n", stderr);
        return 1;
    }
    
    int errors = 0;
    for (int i = 0; i < entry_count; i++) {
        char full_path[MAX_PATH_LENGTH];
        strcpy(full_path, path);
        if (full_path[strlen(full_path)-1] != '/') {
            strcat(full_path, "/");
        }
        strcat(full_path, entries[i].name);
        
        if (entries[i].is_directory) {
            errors += delete_directory_recursive(full_path, flags);
        } else {
            errors += delete_file(full_path, flags);
        }
    }
    
    errors += delete_empty_directory(path, flags);
    
    return errors;
}

int perform_remove(const char* path, RmFlags *flags) {
  bool is_dir;
  bool path_exists_flag = path_exists(path, &is_dir);
  
  if (!path_exists_flag) {
    if (!flags->force) {
      set_text_color(stderr, BIOS_RED);
      fputs("rm: cannot remove '", stderr);
      fputs(path, stderr);
      fputs("': No such file or directory\n", stderr);
    }
    return 1;
  }

  if (is_dir) {
    if (!flags->recursive) {
      set_text_color(stderr, BIOS_RED);
      fputs("rm: cannot remove '", stderr);
      fputs(path, stderr);
      fputs("': Is a directory\n", stderr);
      return 1;
    }
    
    return delete_directory_recursive(path, flags);
  }
  
  return delete_file(path, flags);
}

int cmd_rm(int argc, char **argv) {
    if (argc < 1) {
        fputs("Usage: rm [OPTION] [FILE]...\n", stderr);
        return 1;
    }
    
    RmFlags flags = {
        .recursive = false,
        .force = false,
        .interactive = false,
        .verbose = false
    };
    
    int arg_index = 0;
    
    while (arg_index < argc && argv[arg_index][0] == '-') {
        char *opt = argv[arg_index];
        for (int i = 1; opt[i] != '\0'; i++) {
            switch (opt[i]) {
                case 'r': 
                case 'R': 
                    flags.recursive = true; 
                    break;
                case 'f': 
                    flags.force = true; 
                    flags.interactive = false;
                    break;
                case 'i': 
                    if (!flags.force)
                        flags.interactive = true; 
                    break;
                case 'v': 
                    flags.verbose = true; 
                    break;
                default:
                    set_text_color(stderr, BIOS_RED);
                    fputs("rm: invalid option -- '", stderr);
                    char ch_str[2] = {0};
                    ch_str[0] = opt[i]; 
                    ch_str[1] = '\0';
                    fputs(ch_str, stderr);
                    fputs("'\n", stderr);
                    return 1;
            }
        }
        arg_index++;
    }

    if (arg_index >= argc) {
        if (!flags.force) {
            fputs("rm: missing operand\n", stderr);
        }
        return 1;
    }

    int errors = 0;
    
    while (arg_index < argc) {
        errors += perform_remove(argv[arg_index], &flags);
        arg_index++;
    }
    
    return (errors > 0) ? 1 : 0;
}