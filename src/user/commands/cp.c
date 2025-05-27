#include "header/filesystem/ext2.h"
#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"
#include "header/stdlib/stdio.h"
#include <stdbool.h> 

#define CP_BUFFER_SIZE 512
#define MAX_PATH_LENGTH 256
#define MAX_ENTRIES 64

typedef struct {
  bool recursive;
  bool interactive;
  bool verbose;
} CpFlags;

// Directory entry structure for listing
typedef struct {
  char name[256];
  bool is_directory;
} DirectoryEntry;

/**
 * @brief Checks if two paths refer to the same file
 * @return true if same, false if different
 */
bool is_same_file(const char* src_path, const char* dest_path) {
  // Handle special case for current directory
  if (strcmp(dest_path, ".") == 0) {
    // Extract source filename
    const char* src_basename = strrchr(src_path, '/');
    src_basename = src_basename ? src_basename + 1 : src_path;
    
    // Compare with source
    return strcmp(src_path, src_basename) == 0;
  }
  
  // Special case for direct equality
  if (strcmp(src_path, dest_path) == 0) {
    return true;
  }
  
  return false;
}

/**
 * @brief Gets user confirmation for interactive mode
 * @return true if user confirms (y/Y), false otherwise
 */
bool get_user_confirmation(const char* message) {
  fputs(message, stdout);
  fputs(" (y/N): ", stdout);
  char response;
  syscall(4, (uint32_t)&response, 1, 0);
  
  return (response == 'y' || response == 'Y');
}

bool has_trailing_slash(const char* path) {
  size_t len = strlen(path);
  return (len > 0 && path[len-1] == '/');
}

/**
 * @brief Checks if a file or directory exists
 * @param path Path to check
 * @param is_dir Pointer to store whether the path is a directory
 * @return true if exists, false otherwise
 */
bool path_exists(const char* path, bool* is_dir) {
  struct EXT2DriverRequest request = {0};
  char buffer[CP_BUFFER_SIZE];
  char temp_path[MAX_PATH_LENGTH];
  
  // Special case for parent directory references
  if (strncmp(path, "../", 3) == 0 || strcmp(path, "..") == 0) {
    // Get parent directory's inode first
    request.buf = buffer;
    request.name = "..";
    request.name_len = 2;
    request.parent_inode = state.current_dir_inode;
    request.buffer_size = CP_BUFFER_SIZE;
    
    uint8_t parent_result;
    syscall(1, (uint32_t)&request, (uint32_t)&parent_result, 0);
    
    if (parent_result != 0) {
      return false; // Cannot access parent directory
    }
    
    // Extract parent directory's inode from buffer
    uint32_t parent_inode = *(uint32_t*)buffer;
    
    // If path is just "..", we're done
    if (strcmp(path, "..") == 0) {
      *is_dir = true;
      return true;
    }
    
    // Otherwise, look for the rest of the path in parent directory
    strcpy(temp_path, path + 3); // Skip "../"
    
    request.name = temp_path;
    request.name_len = strlen(temp_path);
    request.parent_inode = parent_inode;
    
    // Try as file first
    syscall(0, (uint32_t)&request, (uint32_t)&parent_result, 0);
    if (parent_result == 0) {
      *is_dir = false;
      return true;
    }
    
    // Try as directory
    syscall(1, (uint32_t)&request, (uint32_t)&parent_result, 0);
    if (parent_result == 0) {
      *is_dir = true;
      return true;
    }
    
    return false;
  }
  
  // Normal case - path in current directory
  request.buf = buffer;
  request.name = (char*)path;
  request.name_len = strlen(path);
  request.parent_inode = state.current_dir_inode;
  request.buffer_size = CP_BUFFER_SIZE;
  
  // Try to read as file first
  uint8_t result;
  syscall(0, (uint32_t)&request, (uint32_t)&result, 0);
  
  if (result == 0) {
    *is_dir = false;
    return true;
  }
  
  // Try to read as directory
  syscall(1, (uint32_t)&request, (uint32_t)&result, 0);
  
  if (result == 0) {
    *is_dir = true;
    return true;
  }
  
  return false;
}

/**
 * @brief Copies a single file
 * @param src_path Source file path
 * @param dest_path Destination file path
 * @param flags Copy flags
 * @return 0 on success, non-zero on error
 */
int copy_file(const char* src_path, const char* dest_path, CpFlags* flags) {
    struct EXT2DriverRequest request = {0};
    char buffer[CP_BUFFER_SIZE];

    char dir_part[MAX_PATH_LENGTH] = {0};
    char file_part[MAX_PATH_LENGTH] = {0};
   
    const char* last_slash = strrchr(dest_path, '/');
    if (last_slash) {
        // Extract directory part and file part
        size_t dir_len = last_slash - dest_path;
        strncpy(dir_part, dest_path, dir_len);
        dir_part[dir_len] = '\0';
        strcpy(file_part, last_slash + 1);
        
        // Change to destination directory first
        uint32_t parent_inode = state.current_dir_inode;
        uint32_t dest_dir_inode;
        
        if (dir_len > 0) {
            // Navigate to destination directory
            request.buf = buffer;
            request.name = dir_part;
            request.name_len = strlen(dir_part);
            request.parent_inode = state.current_dir_inode;
            request.buffer_size = CP_BUFFER_SIZE;
            
            uint8_t dir_result;
            syscall(1, (uint32_t)&request, (uint32_t)&dir_result, 0);
            
            
            if (dir_result != 0) {
                // Directory doesn't exist
                set_text_color(stderr, BIOS_RED);
                fputs("cp: cannot access directory '", stderr);
                fputs(dir_part, stderr);
                fputs("': No such file or directory\n", stderr);
                return 1;
            }
            
            // Get directory inode
            dest_dir_inode = *(uint32_t*)buffer;
        } else {
            dest_dir_inode = parent_inode;
        }
        
        // Now use the file part as the destination name
        request.parent_inode = dest_dir_inode;
        request.name = file_part;
        request.name_len = strlen(file_part);
    } else {
        // No directory part, just use the filename in current directory
        request.parent_inode = state.current_dir_inode;
        request.name = (char*)dest_path;
        request.name_len = strlen(dest_path);
    }
    // Check if destination exists and handle interactive mode
    bool dest_is_dir;
    if (path_exists(dest_path, &dest_is_dir)) {
        if (flags->interactive) {
          char prompt[512];
            fputs("cp: overwrite \'", stdout);
            fputs(dest_path, stdout);
            fputs("\'?", stdout);
            if (!get_user_confirmation(prompt)) {
                if (flags->verbose) {
                  fputs("\'", stdout);
                  fputs(src_path, stdout);
                  fputs("\' -> \'", stdout);
                  fputs(dest_path, stdout);
                  fputs("\' skipped\n", stdout);
                }
                return 0;
            }
        }
        
        if (dest_is_dir) {
          set_text_color(stderr, BIOS_RED);
          fputs("cp: cannot overwrite directory \'", stderr);
          fputs(dest_path, stderr);
          fputs("with non-directory\n", stderr);
          return 1;
        }
    }
    
    // Read source file
    request.buf = buffer;
    request.name = (char*)src_path;
    request.name_len = strlen(src_path);
    request.parent_inode = state.current_dir_inode;
    request.buffer_size = CP_BUFFER_SIZE;
    
    uint8_t read_result;
    syscall(0, (uint32_t)&request, (uint32_t)&read_result, 0);
    
    if (read_result != 0) {
      set_text_color(stderr, BIOS_RED);
      fputs("cp: cannot access \'", stderr);
      fputs(src_path, stderr);
      fputs("\': No such file or directory\n", stderr);
      return 1;
    }
    
    // Write to destination
    request.name = (char*)dest_path;
    request.name_len = strlen(dest_path);
    request.is_directory = false;
    
    uint8_t write_result;
    syscall(2, (uint32_t)&request, (uint32_t)&write_result, 0);
    
    if (write_result != 0) {
      set_text_color(stderr, BIOS_RED);
      fputs("cp: cannot create \'", stderr);
      fputs(src_path, stderr);
      fputs("\': Permission denied or disk full\n", stderr);
      return 1;
    }
    
    if (flags->verbose) {
      fputs("\'", stdout);
      fputs(src_path, stdout);
      fputs("\' -> \'", stdout);
      fputs(dest_path, stdout);
      fputs("\'\n", stdout);
    }
    
    return 0;
}

/**
 * @brief Lists directory contents
 * @param dir_path Directory path
 * @param entries Array to store entries
 * @param max_entries Maximum number of entries
 * @return Number of entries found, -1 on error
 */
int list_directory(const char* dir_path, DirectoryEntry* entries, int max_entries) {
    struct EXT2DriverRequest request = {0};
    char buffer[CP_BUFFER_SIZE * 4]; // Larger buffer for directory listing
    
    request.buf = buffer;
    request.name = (char*)dir_path;
    request.name_len = strlen(dir_path);
    request.parent_inode = state.current_dir_inode;
    request.buffer_size = sizeof(buffer);
    
    uint8_t result;
    syscall(12, (uint32_t)&request, (uint32_t)&result, 0);
    
    if (result != 0) {
      return -1;
    }
    
    // Parse directory entries from buffer
    // This is a simplified parser - adjust based on your filesystem format
    int count = 0;
    char* ptr = buffer;
    
    while (count < max_entries && ptr < buffer + sizeof(buffer)) {
        // Skip empty entries
        if (*ptr == '\0') break;
        
        // Extract entry name
        int name_len = 0;
        while (ptr[name_len] != '\0' && ptr[name_len] != '\n' && name_len < 255) {
          name_len++;
        }
        
        if (name_len > 0) {
            strncpy(entries[count].name, ptr, name_len);
            entries[count].name[name_len] = '\0';
            
            // Check if it's a directory (simple heuristic - adjust as needed)
            bool is_dir;
            char full_path[MAX_PATH_LENGTH];
            strcpy(full_path, dir_path);
            size_t path_len = strlen(full_path);
            if (path_len < sizeof(full_path) - 1) {
                full_path[path_len] = '/';
                full_path[path_len + 1] = '\0';
                strncpy(full_path + path_len + 1, entries[count].name, sizeof(full_path) - path_len - 2);
                full_path[sizeof(full_path) - 1] = '\0'; // Ensure null termination
            }
            path_exists(full_path, &is_dir);
            entries[count].is_directory = is_dir;
            
            count++;
        }
        
        ptr += name_len + 1;
    }
    
    return count;
}

/**
 * @brief Creates a directory
 * @param dir_path Directory path to create
 * @return 0 on success, non-zero on error
 */
int create_directory(const char* dir_path) {
  struct BlockBuffer buf;
  char name_copy[MAX_PATH_LENGTH];
  
  // Create a non-const copy of the path
  strcpy(name_copy, dir_path);
  
  struct EXT2DriverRequest req = {
    .buf            = &buf,
    .buffer_size    = sizeof(buf),
    .parent_inode   = state.current_dir_inode,
    .name           = name_copy,        // Use non-const copy
    .name_len       = strlen(dir_path),
    .is_directory   = true,
  };

  int8_t result;
  syscall(2, (uint32_t)&req, (uint32_t)&result, 0);
  
  // Add error handling
  if (result != 0) {
    set_text_color(stderr, BIOS_RED);
    fputs("cp: cannot create directory '", stderr);
    fputs(dir_path, stderr);
    fputs("': Permission denied or disk full\n", stderr);
  }
  
  return result;
}

/**
 * @brief Recursively copies a directory
 * @param src_path Source directory path
 * @param dest_path Destination directory path
 * @param flags Copy flags
 * @return 0 on success, non-zero on error
 */
int copy_directory_recursive(const char* src_path, const char* dest_path, CpFlags* flags) {
    DirectoryEntry entries[MAX_ENTRIES];
    bool dest_is_dir;
    
    // Check if destination exists
    if (path_exists(dest_path, &dest_is_dir)) {
        if (!dest_is_dir) {
            set_text_color(stderr, BIOS_RED);
            fputs("cp: cannot overwrite directory \'", stderr);
            fputs(dest_path, stderr);
            fputs("with non-directory\n", stderr);
            return 1;
        }
        
        if (flags->interactive) {
            char prompt[512];
            fputs("cp: overwrite directory \'", stdout);
            fputs(dest_path, stdout);
            fputs("\'?", stdout);
            if (!get_user_confirmation(prompt)) {
                if (flags->verbose) {
                  fputs("\'", stdout);
                  fputs(src_path, stdout);
                  fputs("\' -> \'", stdout);
                  fputs(dest_path, stdout);
                  fputs("\' skipped\n", stdout);
                }
                return 0;
            }
        }
    } else {
        // Create destination directory
        if (create_directory(dest_path) != 0) {
            set_text_color(stderr, BIOS_RED);
            fputs("cp: cannot create directory\'", stderr);
            fputs(src_path, stderr);
            fputs("\'\n", stderr);
            return 1;
        }
        
        if (flags->verbose) {
            fputs("created directory '", stdout);
            fputs(dest_path, stdout);
            fputs("\'\n", stdout);
        }
    }
    
    // List source directory contents
    int entry_count = list_directory(src_path, entries, MAX_ENTRIES);
    if (entry_count < 0) {
        set_text_color(stderr, BIOS_RED);
        fputs("cp: cannot access \'", stderr);
        fputs(src_path, stderr);
        fputs("\': No such file or directory\n", stderr);
        return 1;
    }
    
    // Copy each entry
    for (int i = 0; i < entry_count; i++) {
        // Skip . and .. entries
        if (strcmp(entries[i].name, ".") == 0 || strcmp(entries[i].name, "..") == 0) {
            continue;
        }
        
        char src_full_path[MAX_PATH_LENGTH];
        char dest_full_path[MAX_PATH_LENGTH];
        
        // snprintf(src_full_path, sizeof(src_full_path), "%s/%s", src_path, entries[i].name);
        strcpy(src_full_path, src_path);
        size_t src_path_len = strlen(src_full_path);
        if (src_path_len < sizeof(src_full_path) - 1) {
            src_full_path[src_path_len] = '/';
            src_full_path[src_path_len + 1] = '\0';
            strncpy(src_full_path + src_path_len + 1, 
              entries[i].name, 
              sizeof(src_full_path) - src_path_len - 2);
            src_full_path[sizeof(src_full_path) - 1] = '\0'; // Ensure null termination
        }
        
        // snprintf(dest_full_path, sizeof(dest_full_path), "%s/%s", dest_path, entries[i].name);
        strcpy(dest_full_path, dest_path);
        size_t dest_path_len = strlen(dest_full_path);
        if (dest_path_len < sizeof(dest_full_path) - 1) {
            dest_full_path[dest_path_len] = '/';
            dest_full_path[dest_path_len + 1] = '\0';
            strncpy(dest_full_path + dest_path_len + 1, 
              entries[i].name, 
              sizeof(dest_full_path) - dest_path_len - 2);
            dest_full_path[sizeof(dest_full_path) - 1] = '\0'; // Ensure null termination
        }
        
        if (entries[i].is_directory) {
            // Recursively copy subdirectory
            if (copy_directory_recursive(src_full_path, dest_full_path, flags) != 0) {
                return 1;
            }
        } else {
            // Copy file
            if (copy_file(src_full_path, dest_full_path, flags) != 0) {
                return 1;
            }
        }
    }
    
    return 0;
}

/**
 * @brief Main copy operation handler
 * @param src_path Source path
 * @param dest_path Destination path  
 * @param flags Copy flags
 * @return 0 on success, non-zero on error
 */
int perform_copy(const char* src_path, const char* dest_path, CpFlags* flags) {
    bool src_is_dir;
    bool dest_exists, dest_is_dir;
    
    // Check if source exists
    if (!path_exists(src_path, &src_is_dir)) {
      set_text_color(stderr, BIOS_RED);
      fputs("cp: cannot access \'", stderr);
      fputs(src_path, stderr);
      fputs("\': No such file or directory\n", stderr);
      return 1;
    }

    char actual_dest_path[MAX_PATH_LENGTH];
    if (strcmp(dest_path, ".") == 0 || 
      strcmp(dest_path, "./") == 0 ||
      (strlen(dest_path) >= 2 && 
      strncmp(dest_path, "./", 2) == 0 && 
      strlen(dest_path) == 2)) {
    
    // Extract source filename
    const char* src_basename = strrchr(src_path, '/');
    src_basename = src_basename ? src_basename + 1 : src_path;
    
    // Construct destination path in current directory
    strcpy(actual_dest_path, "./");
    strcat(actual_dest_path, src_basename);
    
    // More thorough same-file check
    if (strcmp(src_path, src_basename) == 0 || 
        strcmp(src_path, actual_dest_path) == 0) {
      set_text_color(stderr, BIOS_RED);
      fputs("cp: '", stderr);
      fputs(src_path, stderr);
      fputs("' and '", stderr);
      fputs(actual_dest_path, stderr);
      fputs("' are the same file\n", stderr);
      return 1;
    }
    
    dest_path = actual_dest_path;
  }
    
    // Check destination
    // Insert after this line:
    dest_exists = path_exists(dest_path, &dest_is_dir);

    // Add the new code here:
    // Handle the trailing slash in destination - it indicates destination MUST be a directory
    bool dest_must_be_dir = has_trailing_slash(dest_path);

    // If destination has trailing slash but doesn't exist, create the directory
    if (dest_must_be_dir && !dest_exists) {
        // Create missing directory
        char clean_path[MAX_PATH_LENGTH];
        strcpy(clean_path, dest_path);
        size_t len = strlen(clean_path);
        if (len > 0 && clean_path[len-1] == '/') {
            clean_path[len-1] = '\0'; // Remove trailing slash
        }
        if (create_directory(clean_path) != 0) {
            set_text_color(stderr, BIOS_RED);
            fputs("cp: cannot create directory '", stderr);
            fputs(clean_path, stderr);
            fputs("': Permission denied or disk full\n", stderr);
            return 1;
        }
        
        // Update destination status after directory creation
        dest_exists = true;
        dest_is_dir = true;
        
        if (flags->verbose) {
            fputs("created directory '", stdout);
            fputs(dest_path, stdout);
            fputs("'\n", stdout);
        }
    }

    // If destination should be a directory but exists as a file, error
    if (dest_must_be_dir && dest_exists && !dest_is_dir) {
        set_text_color(stderr, BIOS_RED);
        fputs("cp: cannot overwrite non-directory '", stderr);
        fputs(dest_path, stderr);
        fputs("' with directory\n", stderr);
        return 1;
    }
    
    if (src_is_dir) {
        // Source is directory
        if (!flags->recursive) {
            set_text_color(stderr, BIOS_RED);
            fputs("cp: -r not specified; omitting directory '", stderr);
            fputs(src_path, stderr);
            fputs("\'\n", stderr);
            return 1;
        }
        
        // Handle destination path for directory copy
        char final_dest[MAX_PATH_LENGTH];
        if (dest_exists && dest_is_dir) {
            // Destination is directory, copy file into it
          const char* src_basename = strrchr(src_path, '/');
          src_basename = src_basename ? src_basename + 1 : src_path;
          strcpy(final_dest, dest_path);
          size_t dest_len = strlen(final_dest);
          
          // Only add slash if it doesn't already end with one
          if (dest_len > 0 && final_dest[dest_len - 1] != '/') {
              if (dest_len < sizeof(final_dest) - 1) {
                  final_dest[dest_len] = '/';
                  final_dest[dest_len + 1] = '\0';
                  dest_len++;  // Update length after adding slash
              }
          }
          
          // Now copy the filename
          strncpy(final_dest + dest_len, 
              src_basename, 
              sizeof(final_dest) - dest_len - 1);
          final_dest[sizeof(final_dest) - 1] = '\0';
        } else {
            // Use destination path as-is
            strcpy(final_dest, dest_path);
        }
        
        return copy_directory_recursive(src_path, final_dest, flags);
    } else {
        // Source is file
        char final_dest[MAX_PATH_LENGTH];
        if (dest_exists && dest_is_dir) {
            // Destination is directory, copy file into it
            const char* src_basename = strrchr(src_path, '/');
            src_basename = src_basename ? src_basename + 1 : src_path;
            strcpy(final_dest, dest_path);
            size_t dest_len = strlen(final_dest);
            
            // Only add slash if not already present
            if (dest_len > 0 && final_dest[dest_len - 1] != '/') {
                if (dest_len < sizeof(final_dest) - 1) {
                    final_dest[dest_len] = '/';
                    final_dest[dest_len + 1] = '\0';
                    dest_len++;  // Update length after adding slash
                }
            }
            
            // Now add filename
            strncpy(final_dest + dest_len, 
                src_basename, 
                sizeof(final_dest) - dest_len - 1);
            final_dest[sizeof(final_dest) - 1] = '\0';
        } else {
            // Use destination path as-is
            strcpy(final_dest, dest_path);
        }
        
        return copy_file(src_path, final_dest, flags);
    }
}

/**
 * @brief Parses command line arguments for the cp command.
 */
int cp_parser(int argc, char** argv, char** src_path, char** dest_path, CpFlags *flags_out) {
    int arg_index = 0; // Start from argument after command name

    // Initialize flags to false (default)
    flags_out->recursive = false;
    flags_out->interactive = false;
    flags_out->verbose = false;

    char src_temp[MAX_PATH_LENGTH];
    char dest_temp[MAX_PATH_LENGTH];

    // 1. Parse Options/Flags
    while (arg_index < argc && argv[arg_index][0] == '-') {
        // Check for "--" (end of options)
        if (argv[arg_index][1] == '-' && argv[arg_index][2] == '\0') {
            arg_index++; // Skip "--"
            break;       // Stop processing options
        }

        // Check for single "-" (could be a filename, not an option for cp)
        if (argv[arg_index][1] == '\0') {
            break; // Stop parsing options, treat "-" as potential filename
        }

        // Process combined flags (e.g., -riv) or single flags (e.g., -r)
        for (int j = 1; argv[arg_index][j] != '\0'; j++) {
            char current_flag = argv[arg_index][j];
            switch (current_flag) {
                case 'r':
                    flags_out->recursive = true;
                    break;
                case 'i':
                    flags_out->interactive = true;
                    break;
                case 'v':
                    flags_out->verbose = true;
                    break;
                default:
                    return 1; // Error: Unknown flag
            }
        }
        arg_index++;
    }

    // 2. Parse Source Path
    if (arg_index < argc) {
      strcpy(src_temp, argv[arg_index]);
      arg_index++;
    } else {
      return 3; // Error: Missing source path
    }

    // 3. Parse Destination Path
    if (arg_index < argc) {
      strcpy(dest_temp, argv[arg_index]);
      arg_index++;
    } else {
      return 4; // Error: Missing destination path
    }

    // 4. Check for Extra Arguments
    if (arg_index < argc) {
      return 2; // Error: Too many non-option arguments
    }
    
    bool is_src_folder, is_dest_folder;
    if (src_temp[0] != '\0') { 
      is_src_folder = has_trailing_slash(src_temp); 
      normalize_path(src_temp);
      if (is_src_folder) {
        size_t len = strlen(src_temp);
        src_temp[len] = '/';
        src_temp[len + 1] = '\0';
      }
    }
    if (dest_temp[0] != '\0') {
      is_dest_folder = has_trailing_slash(dest_temp);
      normalize_path(dest_temp);
      if (is_dest_folder) {
        size_t len = strlen(dest_temp);
        dest_temp[len] = '/';
        dest_temp[len + 1] = '\0';
      }
    }

    if (src_temp[0] != '\0') {
      strcpy(*src_path, src_temp);  // Copy string to pre-allocated buffer
    }
    
    if (dest_temp[0] != '\0') {
      strcpy(*dest_path, dest_temp); // Copy string to pre-allocated buffer  
    }

    return 0; // Success
}

/**
 * @brief Main cp command implementation
 * @param argc Argument count
 * @param argv Argument vector
 * @return 0 on success, non-zero on error
 */
int cmd_cp(int argc, char** argv) {
  CpFlags operation_flags = {0}; // Initialize all flags to false
  int parser_status;
  int copy_status = 0;
  
  static char src_buffer[MAX_PATH_LENGTH] = {0};
  static char dest_buffer[MAX_PATH_LENGTH] = {0};

  char *src_path = src_buffer;
  char *dest_path = dest_buffer;

  // Call the parser
  parser_status = cp_parser(argc, argv, &src_path, &dest_path, &operation_flags);

  if (parser_status != 0) {
    set_text_color(stderr, BIOS_RED);
    switch (parser_status) {
      case 1: // Unknown flag
        fputs("cp: invalid option\n", stderr);
        break;
      case 2: // Too many non-option arguments
        fputs("cp: too many arguments\n", stderr);
        break;
      case 3: // Missing source path
        fputs("cp: missing source file argument\n", stderr);
        break;
      case 4: // Missing destination path
        fputs("cp: missing destination file argument\n", stderr);
        break;
      default:
        fputs("cp: unknown parsing error\n", stderr);
    }
    set_text_color(stderr, BIOS_LIGHT_GRAY); // Reset color
    return parser_status;
  }

  // Perform the copy operation
  copy_status = perform_copy(src_path, dest_path, &operation_flags);
  
  set_text_color(stderr, BIOS_LIGHT_GRAY); // Reset color
  return copy_status;
}