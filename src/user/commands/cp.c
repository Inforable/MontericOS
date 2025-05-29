#include "header/filesystem/ext2.h"
#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"
#include "header/stdlib/stdio.h"
#include <stdbool.h>

#define CP_BUFFER_SIZE 4096
#define MAX_PATH_LENGTH 256
#define MAX_ENTRIES 64

typedef struct {
  bool recursive;
  bool interactive;
  bool verbose;
} CpFlags;

typedef struct {
  char name[256];
  bool is_directory;
} DirectoryEntry;

bool confirm_overwrite(const char *path) {
  fputs("cp: overwrite '", stdout);
  fputs(path, stdout);
  fputs("'? (y/n) ", stdout);
  
  char key;
  syscall(SYS_GET_KEYBOARD, (uint32_t)&key, 0, 0);
  fputs("\n", stdout);
  
  return (key == 'y' || key == 'Y');
}

bool path_exists(const char *path, bool *is_dir) {
  char parent_path[MAX_PATH_LENGTH];
  get_parent_path(path, parent_path);
  
  uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
  if (parent_inode == 0) return false;
  
  char *filename = get_filename_from_path(path);
  
  struct EXT2DirectoryEntry entry;
  struct EXT2DriverRequest req = {
    .buf = &entry,
    .buffer_size = sizeof(entry),
    .parent_inode = parent_inode,
    .name = filename,
    .name_len = strlen(filename)
  };
  
  int8_t result;
  syscall(SYS_GET_DIR_ENTRY, (uint32_t)&req, (uint32_t)&result, 0);
  
  if (result != 0) return false;
  
  *is_dir = (entry.file_type & EXT2_FT_DIR) != 0;
  return true;
}

int list_directory(uint32_t dir_inode, DirectoryEntry *entries, int max_entries) {
  uint8_t dir_data[4096];
  struct EXT2DriverRequest req = {
    .buf = dir_data,
    .buffer_size = sizeof(dir_data),
    .parent_inode = dir_inode
  };
  
  int8_t result;
  syscall(SYS_LIST_DIR, (uint32_t)&req, (uint32_t)&result, 0);
  
  if (result != 0) return -1;
  
  int count = 0;
  uint32_t offset = 0;
  
  while (count < max_entries) {
    struct EXT2DirectoryEntry *entry = (struct EXT2DirectoryEntry *)(dir_data + offset);
    if (entry->rec_len == 0) break;
    
    if (entry->inode != 0) {
      char *name;
      syscall(SYS_GET_ENTRY_NAME, (uint32_t)entry, (uint32_t)&name, 0);

      if (!(entry->name_len == 1 && name[0] == '.') && 
          !(entry->name_len == 2 && name[0] == '.' && name[1] == '.')) {
        
        strncpy(entries[count].name, name, entry->name_len);
        entries[count].name[entry->name_len] = '\0';
        entries[count].is_directory = (entry->file_type & EXT2_FT_DIR) != 0;
        count++;
      }
    }
    
    offset += entry->rec_len;
    if (offset >= 4096) break;
  }
  
  return count;
}

int copy_file(const char *src_path, const char *dest_path, CpFlags *flags) {
  char src_parent[MAX_PATH_LENGTH];
  get_parent_path(src_path, src_parent);
  char *src_name = get_filename_from_path(src_path);
  
  uint32_t src_parent_inode = navigate_to_path(src_parent, state.current_dir_inode, false);
  if (src_parent_inode == 0) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: cannot access '", stderr);
    fputs(src_path, stderr);
    fputs("': No such file or directory\n", stderr);
    return 1;
  }

  char dest_parent[MAX_PATH_LENGTH];
  get_parent_path(dest_path, dest_parent);
  char *dest_name = get_filename_from_path(dest_path);
  
  uint32_t dest_parent_inode = navigate_to_path(dest_parent, state.current_dir_inode, false);
  if (dest_parent_inode == 0) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: cannot create '", stderr);
    fputs(dest_path, stderr);
    fputs("': No such directory\n", stderr);
    return 1;
  }

  bool dest_is_dir;
  bool dest_exists = path_exists(dest_path, &dest_is_dir);
  
  if (dest_exists) {
    if (dest_is_dir) {
      set_text_color(stderr, BIOS_RED);
      fputs("cp: cannot overwrite directory with file\n", stderr);
      return 1;
    }
    
    if (flags->interactive && !confirm_overwrite(dest_path)) {
      return 0;
    }
  }

  char buffer[CP_BUFFER_SIZE];
  struct EXT2DriverRequest read_req = {
    .buf = buffer,
    .buffer_size = sizeof(buffer),
    .parent_inode = src_parent_inode,
    .name = src_name,
    .name_len = strlen(src_name)
  };
  
  int8_t result;
  syscall(SYS_READ, (uint32_t)&read_req, (uint32_t)&result, 0);
  
  if (result != 0) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: error reading '", stderr);
    fputs(src_path, stderr);
    fputs("'\n", stderr);
    return 1;
  }
  
  struct EXT2DriverRequest write_req = {
    .buf = buffer,
    .buffer_size = read_req.buffer_size,
    .parent_inode = dest_parent_inode,
    .name = dest_name,
    .name_len = strlen(dest_name)
  };
  
  syscall(SYS_WRITE, (uint32_t)&write_req, (uint32_t)&result, 0);
  
  if (result != 0) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: error writing '", stderr);
    fputs(dest_path, stderr);
    fputs("'\n", stderr);
    return 1;
  }
  
  if (flags->verbose) {
    fputs("'", stdout);
    fputs(src_path, stdout);
    fputs("' -> '", stdout);
    fputs(dest_path, stdout);
    fputs("'\n", stdout);
  }
  
  return 0;
}

int make_directory(const char *path) {
  char parent_path[MAX_PATH_LENGTH];
  get_parent_path(path, parent_path);
  
  char *dir_name = get_filename_from_path(path);
  uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
  
  if (parent_inode == 0) return 1;
  
  struct EXT2DriverRequest req = {
    .buf = NULL,
    .buffer_size = 0,
    .parent_inode = parent_inode,
    .name = dir_name,
    .name_len = strlen(dir_name),
    .is_directory = true
  };
  
  int8_t result;
  syscall(SYS_WRITE, (uint32_t)&req, (uint32_t)&result, 0);
  
  return result;
}

int copy_directory_recursive(const char *src_path, const char *dest_path, CpFlags *flags) {
  bool dest_is_dir;
  bool dest_exists = path_exists(dest_path, &dest_is_dir);
  
  if (!dest_exists) {
    if (make_directory(dest_path) != 0) {
      set_text_color(stderr, BIOS_RED);
      fputs("cp: failed to create directory '", stderr);
      fputs(dest_path, stderr);
      fputs("'\n", stderr);
      return 1;
    }
    if (flags->verbose) {
      fputs("created directory '", stdout);
      fputs(dest_path, stdout);
      fputs("'\n", stdout);
    }
  } else if (!dest_is_dir) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: cannot overwrite non-directory '", stderr);
    fputs(dest_path, stderr);
    fputs("' with directory '", stderr);
    fputs(src_path, stderr);
    fputs("'\n", stderr);
    return 1;
  }

  uint32_t src_inode = navigate_to_path(src_path, state.current_dir_inode, false);
  if (src_inode == 0) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: cannot access '", stderr);
    fputs(src_path, stderr);
    fputs("'\n", stderr);
    return 1;
  }

  DirectoryEntry entries[MAX_ENTRIES];
  int entry_count = list_directory(src_inode, entries, MAX_ENTRIES);
  if (entry_count < 0) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: error reading directory '", stderr);
    fputs(src_path, stderr);
    fputs("'\n", stderr);
    return 1;
  }

  for (int i = 0; i < entry_count; i++) {
    char src_full[MAX_PATH_LENGTH];
    char dest_full[MAX_PATH_LENGTH];

    strcpy(src_full, src_path);
    if (src_full[strlen(src_full)-1] != '/') 
      strcat(src_full, "/");
    strcat(src_full, entries[i].name);

    strcpy(dest_full, dest_path);
    if (dest_full[strlen(dest_full)-1] != '/') 
      strcat(dest_full, "/");
    strcat(dest_full, entries[i].name);
    
    if (entries[i].is_directory) {
      if (copy_directory_recursive(src_full, dest_full, flags) != 0) {
        return 1;
      }
    } else {
      if (copy_file(src_full, dest_full, flags) != 0) {
        return 1;
      }
    }
  }
  
  return 0;
}

int perform_copy(const char* src_path, const char* dest_path, CpFlags *flags) {
  bool src_is_dir, dest_is_dir;
  bool src_exists = path_exists(src_path, &src_is_dir);
  bool dest_exists = path_exists(dest_path, &dest_is_dir);
  
  if (!src_exists) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: cannot stat '", stderr);
    fputs(src_path, stderr);
    fputs("': No such file or directory\n", stderr);
    return 1;
  }

  if (src_is_dir) {
    if (!flags->recursive) {
      set_text_color(stderr, BIOS_RED);
      fputs("cp: omitting directory '", stderr);
      fputs(src_path, stderr);
      fputs("' (use -r option to copy recursively)\n", stderr);
      return 1;
    }
    
    char final_dest[MAX_PATH_LENGTH];
    
    if (dest_exists && dest_is_dir) {
      strcpy(final_dest, dest_path);
      
      if (final_dest[strlen(final_dest)-1] != '/') 
        strcat(final_dest, "/");
      
      strcat(final_dest, get_filename_from_path(src_path));
    } else {
      strcpy(final_dest, dest_path);
    }
    
    return copy_directory_recursive(src_path, final_dest, flags);
  }
  
  if (dest_exists && dest_is_dir) {
    char final_dest[MAX_PATH_LENGTH];
    strcpy(final_dest, dest_path);
    
    if (final_dest[strlen(final_dest)-1] != '/') 
      strcat(final_dest, "/");

    strcat(final_dest, get_filename_from_path(src_path));
    
    return copy_file(src_path, final_dest, flags);
  } else {
    return copy_file(src_path, dest_path, flags);
  }
}

int cmd_cp(int argc, char **argv) {
  CpFlags flags = {
    .recursive = false,
    .interactive = false,
    .verbose = false
  };
  
  if (argc < 1) {
    set_text_color(stderr, BIOS_RED);
    fputs("Usage: cp [OPTION] ... SOURCE DEST\n", stderr);
    return 1;
  }
  
  char *src_path = NULL;
  char *dest_path = NULL;
  int arg_index = 0;

  while (arg_index < argc && argv[arg_index][0] == '-') {
    char *opt = argv[arg_index];
    for (int i = 1; opt[i] != '\0'; i++) {
      switch (opt[i]) {
        case 'r': 
          flags.recursive = true; 
          break;
        case 'i': 
          flags.interactive = true; 
          break;
        case 'v': 
          flags.verbose = true; 
          break;
        default:
          set_text_color(stderr, BIOS_RED);
          fputs("cp: invalid option -- '", stderr);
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
  
  if (arg_index < argc) {
    src_path = argv[arg_index++];
  } else {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: missing file operand\n", stderr);
    return 1;
  }
  
  if (arg_index < argc) {
    dest_path = argv[arg_index++];
  } else {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: missing destination file operand after '", stderr);
    fputs(src_path, stderr);
    fputs("'\n", stderr);
    return 1;
  }
  
  // Just do a simple copy
  return perform_copy(src_path, dest_path, &flags);
}