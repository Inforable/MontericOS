// #include "header/clock/clock.h"
#include "header/user/syscall.h"
#include "header/user/colors.h"
#include "header/cpu/portio.h"
#include "header/text/framebuffer.h"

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
    uint8_t time[3]; // [hours, minutes, seconds]
    char time_str[9]; // Format: HH:MM:SS\0
    
    while (1) {
        // Get time from CMOS via syscall
        syscall(SYS_GET_TIME, (uint32_t)time, 0, 0);
        time[0] = (time[0] + 7) % 24;
        // Format time as a string HH:MM:SS
        time_str[0] = '0' + (time[0] / 10);
        time_str[1] = '0' + (time[0] % 10);
        time_str[2] = ':';
        time_str[3] = '0' + (time[1] / 10);
        time_str[4] = '0' + (time[1] % 10);
        time_str[5] = ':';
        time_str[6] = '0' + (time[2] / 10);
        time_str[7] = '0' + (time[2] % 10);
        time_str[8] = '\0';
        
        // Display the time string
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[0], 75, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[1], 76, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[2], 74, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[3], 72, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[4], 73, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[5], 71, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[6], 69, 0);
        syscall(SYS_SHOW_COCK, (uint32_t)time_str[7], 70, 0);
    }
    return 0;
}