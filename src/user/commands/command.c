#include "header/user/command.h"
#include "header/user/syscall.h"

struct command commands[] = {
    {"cd", cmd_cd, "Change current working directory", "cd <directory>"},
    {"ls", cmd_ls, "List entries in current directory", "ls [-a] [directory]"},
    {"mkdir", cmd_mkdir, "Create a new directory", "mkdir <directory_name>"},
    {"cat", cmd_cat, "Display file content", "cat <file_name>"},
    {"find", cmd_find, "Search for files/directories by name", "find <name>"},
    {"rm", cmd_rm, "Remove a file or directory", "rm <file_name>"},
    {"mv", cmd_mv, "Move or rename files/directories", "mv <source> <destination>"},
    {"clear", cmd_clear, "Clear the console screen", "clear"},
    {"cp", cmd_cp, "Copy files or folders", "cp [-i/r/v] <source> <dest>"},
    {"exec", cmd_exec, "Execute a program from filesystem", "exec <program_name>"},
    {"kill", cmd_kill, "Terminate process by PID", "kill <pid>"},
    {"ps", cmd_ps, "Display running processes", "ps"},
    {"help", cmd_help, "Display help information for commands", "help [command_name]"},
    {"badapple", cmd_bad_apple, "Play Bad Apple animation", "badapple [-fps <frames per second>]"},
    {NULL, NULL, NULL, NULL}
};

/**
 * @brief Normalizes file paths by handling multiple slashes and trailing slashes
 * @param path Path to normalize
 * @return Pointer to the normalized path (same buffer as input)
 */
char* normalize_path(char* path) {
    if (!path || !*path) return path;
    
    char temp[MAX_LINE_LENGTH];
    int write_idx = 0;
    
    bool is_absolute = (path[0] == '/');
    if (is_absolute) temp[write_idx++] = '/';
    
    char path_copy[MAX_LINE_LENGTH];
    strcpy(path_copy, is_absolute ? path+1 : path);
    
    char* token = strtok(path_copy, "/");
    char* components[MAX_LINE_LENGTH/2];
    int comp_count = 0;
    
    while (token != NULL) {
        if (strcmp(token, ".") == 0) {
        } else if (strcmp(token, "..") == 0) {
            if (comp_count > 0 && strcmp(components[comp_count-1], "..") != 0) {
                comp_count--;
            } else if (!is_absolute) {
                components[comp_count++] = "..";
            }
        } else {
            components[comp_count++] = token;
        }
        token = strtok(NULL, "/");
    }
    
    for (int i = 0; i < comp_count; i++) {
        if (i > 0 || (write_idx > 0 && temp[write_idx-1] == '/')) {
            temp[write_idx++] = '/';
        }
        
        int len = strlen(components[i]);
        memcpy(temp + write_idx, components[i], len);
        write_idx += len;
    }
    
    if (write_idx == 0) {
        if (is_absolute) {
            temp[write_idx++] = '/';
        } else {
            temp[write_idx++] = '.';
        }
    }
    
    temp[write_idx] = '\0';
    strcpy(path, temp);
    return path;
}

// ini command processor
void process_command(char cmd_line[]) {
    char *argv[MAX_ARGS];
    int argc = 0;
    char *token = strtok(cmd_line, " ");
    
    while (token != NULL) {
        argv[argc++] = token;
        token = strtok(NULL, " ");
    }

    if (argc == 0) return;
    
    struct command *cmd = commands;
    while (cmd->name != NULL) {
        if (strcmp(cmd->name, argv[0]) == 0) {
            cmd->func(argc - 1, &argv[1]);
            return;
        }
        cmd++;
    }

    set_text_color(stdout, BIOS_WHITE);
    fputs("Unknown command: ", stdout);
    fputs(argv[0], stdout);
    fputs("\nType 'help' for a list of commands.\n", stdout);
}

uint32_t navigate_to_path(const char *path, uint32_t start_inode, bool is_file_ok) {
    uint32_t current_inode = start_inode;

    if (path[0] == '/') {
        current_inode = ROOT_INODE;
        path++;
    }
    
    if (!*path) return current_inode;

    char path_copy[MAX_LINE_LENGTH];
    strcpy(path_copy, path);
    
    char *saveptr;
    char *component = strtok_r(path_copy, "/", &saveptr);
    while (component != NULL) {
        if (strcmp(component, ".") == 0) {
            component = strtok_r(NULL, "/", &saveptr);
            continue;
        }

        if (strcmp(component, "..") == 0) {
            if (current_inode != ROOT_INODE) {
                struct EXT2DirectoryEntry entry_info;
                struct EXT2DriverRequest info_req = {
                    .buf = &entry_info,
                    .buffer_size = sizeof(entry_info),
                    .parent_inode = current_inode,
                    .name = "..",
                    .name_len = 2
                };
                
                int8_t result;
                syscall(SYS_GET_DIR_ENTRY, (uint32_t)&info_req, (uint32_t)&result, 0);
                
                if (result != 0) return 0;
                current_inode = entry_info.inode;
            }
            component = strtok_r(NULL, "/", &saveptr);
            continue;
        }

        struct EXT2DirectoryEntry entry_info;
        struct EXT2DriverRequest info_req = {
            .buf = &entry_info,
            .buffer_size = sizeof(entry_info),
            .parent_inode = current_inode,
            .name = component,
            .name_len = strlen(component)
        };
        
        int8_t result;
        syscall(SYS_GET_DIR_ENTRY, (uint32_t)&info_req, (uint32_t)&result, 0);
        
        if (result != 0) return 0;

        char *next = strtok_r(NULL, "/", &saveptr);
        if (next == NULL && is_file_ok) {
            return entry_info.inode;
        } else if (!(entry_info.file_type & EXT2_FT_DIR)) {
            return 0;
        }
        
        current_inode = entry_info.inode;
        component = next;
    }
    
    return current_inode;
}

char *get_filename_from_path(const char *path) {
    const char *last_slash = strrchr(path, '/');
    if (last_slash == NULL) return (char*)path;
    return (char*)(last_slash + 1);
}

void get_parent_path(const char *path, char *parent_out) {
    const char *filename = get_filename_from_path(path);
    
    if (filename == path) {
        strcpy(parent_out, ".");
        return;
    }
    
    size_t parent_len = filename - path - 1;
    if (parent_len == 0 && path[0] == '/') {
        strcpy(parent_out, "/");
    } else {
        strncpy(parent_out, path, parent_len);
        parent_out[parent_len] = '\0';
    }
}

bool is_directory(uint32_t parent_inode, const char *name, int name_len) {
    struct EXT2DirectoryEntry entry;
    struct EXT2DriverRequest req = {
        .buf = &entry,
        .buffer_size = sizeof(entry),
        .parent_inode = parent_inode,
        .name = (char *)name,
        .name_len = name_len
    };
    
    int8_t result;
    syscall(SYS_GET_DIR_ENTRY, (uint32_t)&req, (uint32_t)&result, 0);
    
    if (result != 0) return false;
    return (entry.file_type & EXT2_FT_DIR) != 0;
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