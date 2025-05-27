#include "header/user/syscall.h"
#include "header/driver/cmos.h"
#include "header/stdlib/stdio.h"
#include <stdint.h>

#define CLOCK_ROW 0
#define CLOCK_COL 60
#define FRAMEBUFFER_WIDTH 80
#define FRAMEBUFFER_HEIGHT 25

// Framebuffer memory address
#define FRAMEBUFFER_MEMORY_OFFSET ((CLOCK_ROW * FRAMEBUFFER_WIDTH + CLOCK_COL) * 2)
#define FRAMEBUFFER_BASE 0xC00B8000

void exit(int status)
{
    syscall(SYS_EXIT, status, 0, 0);
    while (1)
        ; // Safety loop (seharusnya tidak pernah tercapai)
}

int32_t get_time(struct CMOSTime* time) {
    int8_t result;
    syscall(SYS_GET_TIME, (uint32_t)time, (uint32_t)&result, 0);
    return result;
}

int32_t get_date(struct CMOSDate* date) {
    int8_t result;
    syscall(SYS_GET_DATE, (uint32_t)date, (uint32_t)&result, 0);
    return result;
}

static void int_to_str_2digits(uint8_t num, char* str) {
    str[0] = '0' + (num / 10);
    str[1] = '0' + (num % 10);
}

static void display_time_at_position(struct CMOSTime* time) {
    // Format: HH:MM:SS
    char time_str[32]; // Buffer untuk formatted string
    
    // Clear buffer
    for (int i = 0; i < 32; i++) {
        time_str[i] = '\0';
    }
    
    // Format: "\033[ROW;COLH"
    time_str[0] = '\033';
    time_str[1] = '[';
    time_str[2] = '0' + ((CLOCK_ROW + 1) / 10);
    time_str[3] = '0' + ((CLOCK_ROW + 1) % 10);
    time_str[4] = ';';
    time_str[5] = '0' + ((CLOCK_COL + 1) / 10);
    time_str[6] = '0' + ((CLOCK_COL + 1) % 10);
    time_str[7] = 'H';
    
    // Add time: HH:MM:SS
    int_to_str_2digits(time->hours, &time_str[8]);
    time_str[10] = ':';
    int_to_str_2digits(time->minutes, &time_str[11]);
    time_str[13] = ':';
    int_to_str_2digits(time->seconds, &time_str[14]);
    time_str[16] = '\0';
    
    fputs(time_str, stdout);
}

static void simple_delay(uint32_t ms) {
    // Simple delay loop (not precise, but works for demo)
    volatile uint32_t count = ms * 1000;
    while (count--) {
        __asm__ volatile("nop");
    }
}

int main() {
    struct CMOSTime current_time;
    struct CMOSTime last_time = {0, 0, 0};
        
    fputs("MonteríCOS Clock - Press any key to exit", stdout);
    fputs("Time: ", stdout);
    
    while (1) {
        // Get current time
        if (get_time(&current_time) == 0) {
            // Only update display if time has changed
            if (current_time.seconds != last_time.seconds ||
                current_time.minutes != last_time.minutes ||
                current_time.hours != last_time.hours) {
                
                display_time_at_position(&current_time);
                last_time = current_time;
            }
        }
        
        // Check for keyboard input to exit
        char input;
        int8_t result;
        syscall(SYS_GET_KEYBOARD, (uint32_t)&input, (uint32_t)&result, 0);
        if (result == 0) {  // ✅ FIXED: Check result properly
            if (input != 0) {
                break; // Exit on any key press
            }
        }
        
        // Wait approximately 100ms before next update
        simple_delay(100);
    }
    
    char clear_str[] = "\033[01;61H        "; // Clear 8 characters at clock position
    fputs(clear_str, stdout);
    
    fputs("\nClock terminated.", stdout);
    
    // Exit program
    exit(0);
    return 0;
}