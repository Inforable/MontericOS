#include "header/user/command.h"
#include "header/user/syscall.h"
#include "header/filesystem/ext2.h"
#include "header/stdlib/string.h"
#include "header/user/colors.h"

#define MAX_LINES_PER_FRAME 25
#define MAX_FRAME_LENGTH 80
#define FRAME_DELAY 50  // milliseconds between frames

// Simple delay function 
void delay(int ms) {
    for (int i = 0; i < ms * 1000; i++) {
        asm volatile("nop");
    }
}

// Convert integer to string
void int_to_string(int num, char* str) {
    if (num == 0) {
        str[0] = '0';
        str[1] = '\0';
        return;
    }
    
    int i = 0;
    int is_negative = 0;
    
    if (num < 0) {
        is_negative = 1;
        num = -num;
    }
    
    while (num > 0) {
        str[i++] = '0' + (num % 10);
        num /= 10;
    }
    
    if (is_negative) {
        str[i++] = '-';
    }
    
    str[i] = '\0';
    
    // Reverse the string
    int start = 0;
    int end = i - 1;
    while (start < end) {
        char temp = str[start];
        str[start] = str[end];
        str[end] = temp;
        start++;
        end--;
    }
}

int cmd_bad_apple(int argc, char **argv) {
    uint8_t buffer[2*1024*1024];  // Buffer to read file content up to 2MB
    // TODO : make it able to read whole file zzz
    int fps = 10;  // Default FPS
    
    if (argc > 0) {
        // Parse FPS from first argument
        fps = atoi(argv[0]);
        if (fps <= 0) fps = 15;
    }
    
    int frame_delay = 100000 / fps;
    char *filename = "badapple";
    
    if (argc > 1) {
        filename = argv[1];
    }
    
    // Get parent directory path
    uint32_t parent_inode = state.current_dir_inode;
    
    // Set up request to read the file
    struct EXT2DriverRequest request = {
        .buf = buffer,
        .buffer_size = sizeof(buffer),
        .parent_inode = parent_inode,
        .name = filename,
        .name_len = strlen(filename),
        .is_directory = false
    };
    
    fputs("Bad Apple Player - Text Mode\n", stdout);
    fputs("Press any key to start...\n", stdout);
    
    // Wait for keypress
    char key;
    syscall(SYS_GET_KEYBOARD, (uint32_t)&key, 0, 0);
    
    int8_t result;
    syscall(SYS_READ, (uint32_t)&request, (uint32_t)&result, 0);
    
    if (result != 0) {
        fputs("Error: Could not read animation file\n", stderr);
        return 1;
    }
    
    // Clear screen before starting
    syscall(SYS_CLS, 0, 0, 0);
    
    // Create a null-terminated string from the buffer
    buffer[request.buffer_size] = '\0';
    
    // Tokenize by newlines
    char *line_start = (char *)buffer;
    char *token;
    int line_count = 0;
    int frame_number = 0;
    bool in_frame = false;
    
    while ((token = strtok(line_start, "\n")) != NULL) {
        line_start = NULL;  // For subsequent calls
        
        // Check if this is a frame number
        if (token[0] >= '0' && token[0] <= '9' && !in_frame) {
            // This is a new frame
            frame_number = atoi(token);
            in_frame = true;
            line_count = 0;
            
            // Clear screen for the new frame
            syscall(SYS_CLS, 0, 0, 0);
            continue;
        }
        
        if (in_frame) {
            // Display the line
            for (int i = 0; token[i] != '\0' && i < MAX_FRAME_LENGTH; i++) {
                char ch = (token[i] == '0') ? '0' : ' ';  // 0xDB is block character
                syscall(SYS_PUTCHAR, (uint32_t)ch, (token[i] == '0') ? BIOS_WHITE : BIOS_BLACK, 0);
            }
            
            line_count++;
            
            // If we've displayed all lines for this frame
            if (line_count >= MAX_LINES_PER_FRAME) {
                in_frame = false;
                
                // Display frame number
                char info_str[32] = "Frame: ";
                char frame_str[10];
                int_to_string(frame_number, frame_str);
                strcat(info_str, frame_str);
                
                syscall(SYS_PUTSTRING, (uint32_t)info_str, strlen(info_str), BIOS_LIGHT_GREEN);
                syscall(SYS_PUTCHAR, (uint32_t)'\n', BIOS_WHITE, 0);
                
                // Wait before next frame
                delay(frame_delay);
            }
        }
    }
    
    fputs("\nPlayback complete.\n", stdout);
    return 0;
}