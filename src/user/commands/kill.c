#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/stdlib/string.h"

int cmd_exec(int argc, char** argv) {
    if (argc < 1) {
        puts("Usage: exec <program_name>");
        return;
    }
    
    char* program_name = argv[0];
    
    // Read executable file from filesystem
    struct EXT2DriverRequest request = {0};
    static char file_buffer[32768]; // 32KB buffer for executable
    int8_t read_result;
    
    request.inode = ROOT_INODE;
    request.name = program_name;
    request.name_len = strlen(program_name);
    request.buf = file_buffer;
    request.buffer_size = sizeof(file_buffer);
    
    // Try to read the file
    syscall(SYS_READ, (uint32_t)&request, (uint32_t)&read_result, 0);
    
    if (read_result != 0) {
        puts("Error: Cannot read executable file");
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
        puts("Process created successfully");
        return 0;
    } else {
        puts("Error: Failed to create process");
        return 1;
    }
}