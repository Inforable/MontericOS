#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"

int cmd_exec(int argc, char** argv) {
    if (argc < 1) {
        fputs("Usage: exec <program_name>", stderr);
        return 1;
    }
    
    char* program_name = argv[0];
    
    // Read executable file from filesystem
    struct EXT2DriverRequest request = {0};
    static char file_buffer[32768]; // 32KB buffer for executable
    int8_t read_result;
    
    request.parent_inode = state.current_dir_inode;
    request.name = program_name;
    request.name_len = strlen(program_name);
    request.buf = file_buffer;
    request.buffer_size = sizeof(file_buffer);
    
    // Try to read the file
    syscall(SYS_READ, (uint32_t)&request, (uint32_t)&read_result, 0);
    
    if (read_result != 0) {
        fputs("Error: Cannot read executable file", stderr);
        return -1;
    }
    
    // Create process using the loaded executable
    static struct EXT2DriverRequest create_request;
    create_request.name = program_name;
    create_request.name_len = strlen(program_name);
    create_request.buf = file_buffer;
    create_request.buffer_size = request.buffer_size;
    
    int8_t create_result;
    syscall(SYS_CREATE, (uint32_t)&create_request, (uint32_t)&create_result, 0);
    
    if (create_result == 0) {
        fputs("Process created successfully", stdout);
        return 0;
    } else {
        fputs("Error: Failed to create process", stderr);
        return 1;
    }
}