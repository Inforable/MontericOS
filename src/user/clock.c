// #include "header/clock/clock.h"
#include "header/user/syscall.h"
#include "header/user/colors.h"
#include "header/cpu/portio.h"
#include "header/text/framebuffer.h"
#include "header/driver/cmos.h"  // Add this include

void sleep(int seconds) {
    for (int i = 0; i < seconds * 10000; i++) {
        asm volatile("nop");
    }
}

/**
 * Main function for the clock application
 * Shows the current time from CMOS RTC
 */
int main() {
    struct CMOSTime time_data;
    char time_str[9];
    
    while (1) {
        syscall(SYS_GET_TIME, (uint32_t)&time_data, 0, 0);
        
        uint8_t adjusted_hours = (time_data.hours + 7) % 24;
        
        // Format time as a string HH:MM:SS
        time_str[0] = '0' + (adjusted_hours / 10);
        time_str[1] = '0' + (adjusted_hours % 10);
        time_str[2] = ':';
        time_str[3] = '0' + (time_data.minutes / 10);
        time_str[4] = '0' + (time_data.minutes % 10);
        time_str[5] = ':';
        time_str[6] = '0' + (time_data.seconds / 10);
        time_str[7] = '0' + (time_data.seconds % 10);
        time_str[8] = '\0';
        
        // Display the time string
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[0], 69, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[1], 70, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[2], 71, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[3], 72, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[4], 73, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[5], 74, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[6], 75, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[7], 76, 0);
        
        // Prevent constant updating
        sleep(1);
    }
    return 0;
}