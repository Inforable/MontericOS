#ifndef __COMMAND_H__
#define __COMMAND_H__

#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "header/user/syscall.h"
#include "header/user/colors.h"
#include "header/stdlib/stdio.h"

#define MAX_ARGS 16
#define MAX_LINE_LENGTH 256

extern uint32_t current_dir_inode; // Start at root
extern char current_path[256];

// Built-in command signature: argc/argv as in main()
typedef int (*cmd_fn)(int argc, char **argv);

// One entry per built-in
struct command
{
    const char *name; // user-facing command name
    cmd_fn func;      // implementation
};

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

// File system operations using syscalls
int user_read_file(struct EXT2DriverRequest *req);
int user_read_directory(struct EXT2DriverRequest *req);
int user_write_file(struct EXT2DriverRequest *req);
int user_delete_file(struct EXT2DriverRequest *req);

// Command line parsing
void parse_line(char *line, char **argv, int *argc);
void get_line(char *buffer, int max_length);
void process_command(char cmd_line[]);

extern struct command commands[];

#endif // COMMAND_H
