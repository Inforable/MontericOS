#ifndef __COMMAND_H__
#define __COMMAND_H__

#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "header/user/syscall.h"
#include "header/user/colors.h"
#include "header/stdlib/stdio.h"

#define MAX_ARGS 16
#define MAX_PATH_LENGTH 256
#define MAX_ENTRIES 64

// Built-in command signature: argc/argv as in main()
typedef int (*cmd_fn)(int argc, char **argv);

// One entry per built-in
struct command
{
    const char *name; // user-facing command name
    cmd_fn func;      // implementation
    const char *description;
    const char *usage;
};

typedef struct {
  char name[256];
  bool is_directory;
} DirectoryEntry;

// --- Prototypes for all built-ins (to be implemented in src/commands/*.c) ---

// cd    : change current working directory (supports “..”)
int cmd_cd(int argc, char **argv);

// ls    : list entries in current directory
int cmd_ls(int argc, char **argv);

// mkdir : create a new directory
int cmd_mkdir(int argc, char **argv);

// cat   : dump a text file to stdout
int cmd_cat(int argc, char **argv);

// cp    : copy a file (bonus: directory)
//               └─ you might call a helper copy_file(src,dst)
int cmd_cp(int argc, char **argv);

// rm    : remove a file (bonus: directory)
//               └─ might use helper remove_path(path)
int cmd_rm(int argc, char **argv);

// mv    : move or rename a file/directory
//               └─ could call rename(src,dst) under the hood
int cmd_mv(int argc, char **argv);

// find  : recursively search for name in your ext2 FS
//               └─ implement helper find_in_dir(start,name)
int cmd_find(int argc, char **argv);

int cmd_clear(int argc, char **argv);

int cmd_exec(int argc, char** argv);

int cmd_kill(int argc, char** argv);

int cmd_help(int argc, char **argv);

int cmd_ps(int argc, char **argv);

int cmd_bad_apple(int argc, char **argv);

void process_command(char cmd_line[]);

/**
 * Navigate to a directory/file specified by path and return its inode
 * @param path The path to navigate (absolute or relative)
 * @param start_inode The starting inode (usually state.current_dir_inode)
 * @param is_file_ok If true, allows the last component to be a file
 * @return The inode of the target directory/file, or 0 on failure
 */
uint32_t navigate_to_path(const char *path, uint32_t start_inode, bool is_file_ok);

/**
 * Extract the filename from a path
 * @param path The full path
 * @return Pointer to the filename part within the path
 */
char *get_filename_from_path(const char *path);

/**
 * Extract the parent directory path from a full path
 * @param path The full path
 * @param parent_out Buffer to store the parent path
 */
void get_parent_path(const char *path, char *parent_out);

/**
 * @brief Normalizes file paths by handling multiple slashes and trailing slashes
 * @param path Path to normalize
 * @return Pointer to the normalized path (same buffer as input)
 */
char* normalize_path(char* path);

bool is_directory(uint32_t parent_inode, const char *name, int name_len);

int list_directory(uint32_t dir_inode, DirectoryEntry *entries, int max_entries);

bool path_exists(const char *path, bool *is_dir);

extern struct command commands[];

#endif // COMMAND_H
