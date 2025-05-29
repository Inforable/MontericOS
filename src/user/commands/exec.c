#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"

int cmd_exec(int argc, char** argv) {
    if (argc < 1) {
        fputs("Usage: exec <program_name>\n", stderr);
        return 1;
    }
    
    char parent_path[MAX_LINE_LENGTH];
    get_parent_path(argv[0], parent_path);
    
    uint32_t parent_inode = navigate_to_path(parent_path, state.current_dir_inode, false);
    if (parent_inode == 0) {
        fputs("Error: Invalid path - directory not found\n", stderr);
        return 1;
    }

    char* program_name = get_filename_from_path(argv[0]);
    
    struct EXT2DriverRequest request = {0};
    static char file_buffer[32768];
    int8_t read_result;
    
    request.parent_inode = parent_inode;
    request.name = program_name;
    request.name_len = strlen(program_name);
    request.buf = file_buffer;
    request.buffer_size = sizeof(file_buffer);
    
    syscall(SYS_READ, (uint32_t)&request, (uint32_t)&read_result, 0);
    
    if (read_result != 0) {
        fputs("Error: Cannot read executable file\n", stderr);
        return -1;
    }
    
    static struct EXT2DriverRequest create_request;
    create_request.name = program_name;
    create_request.parent_inode = parent_inode;
    create_request.name_len = strlen(program_name);
    create_request.buf = file_buffer;
    create_request.buffer_size = request.buffer_size;
    
    int8_t create_result;
    syscall(SYS_CREATE, (uint32_t)&create_request, (uint32_t)&create_result, 0);
    
    if (create_result == 0) {
        set_text_color(stdout, BIOS_WHITE);
        fputs("Process created successfully\n", stdout);
        return 0;
    } else {
        fputs("Error: Failed to create process\n", stderr);
        return 1;
    }
}