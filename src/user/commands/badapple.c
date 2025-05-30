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
    uint8_t buffer[1656144];  // file size buffer
    int fps = 30;  // Default FPS
    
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
    
    fputs("Bad Apple Binary Player\n", stdout);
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
    
    syscall(SYS_CLS, 0, 0, 0);
    
    // Process binary data
    uint8_t* data_ptr = buffer;
    uint8_t* end_ptr = buffer + request.buffer_size;
    
    while (data_ptr + 2 + 250 <= end_ptr) {  // Ensure we have enough data for frame
        // Read 2-byte frame number (little-endian)
        uint16_t frame_number = data_ptr[0] | (data_ptr[1] << 8);
        data_ptr += 2;
        
        // Clear screen
        syscall(SYS_CLS, 0, 0, 0);
        
        // Display this frame - 80x25 pixels
        for (int y = 0; y < 25; y++) {
            for (int x = 0; x < 80; x++) {
                // Calculate which byte and bit contain this pixel
                int byte_pos = (y * 80 + x) / 8;
                int bit_pos = (y * 80 + x) % 8;
                
                // Check if bit is set (matching your Python converter)
                bool pixel_is_set = (data_ptr[byte_pos] & (1 << bit_pos)) != 0;
                
                // Display pixel - use block character for set bits (which were '0' in text)
                char ch = pixel_is_set ? '0' : ' ';
                syscall(SYS_PUTCHAR, (uint32_t)ch, pixel_is_set ? BIOS_WHITE : BIOS_BLACK, 0);
            }
        }

        
        // Move to next frame data
        data_ptr += 250;  // Exactly 250 bytes per frame
        
        // Display frame number
        char info_str[32] = "Frame: ";
        char frame_str[10];
        int_to_string(frame_number, frame_str);
        strcat(info_str, frame_str);
        
        syscall(SYS_PUTSTRING, (uint32_t)info_str, strlen(info_str), BIOS_LIGHT_GREEN);
        
        // Wait before next frame
        delay(frame_delay);
    }
    
    fputs("\nPlayback complete.\n", stdout);
    return 0;
}