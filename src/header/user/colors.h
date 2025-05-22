#ifndef __COLORS_H__
#define __COLORS_H__

#include <stdint.h>

// BIOS 16-Color VGA Palette (using 4-bit color codes in hexadecimal)
#define BIOS_BLACK       0x0   // Black
#define BIOS_BLUE        0x1   // Blue
#define BIOS_GREEN       0x2   // Green
#define BIOS_CYAN        0x3   // Cyan
#define BIOS_RED         0x4   // Red
#define BIOS_MAGENTA     0x5   // Magenta
#define BIOS_BROWN       0x6   // Brown
#define BIOS_LIGHT_GRAY  0x7   // Light Gray
#define BIOS_DARK_GRAY   0x8   // Dark Gray
#define BIOS_LIGHT_BLUE  0x9   // Light Blue
#define BIOS_LIGHT_GREEN 0xA   // Light Green
#define BIOS_LIGHT_CYAN  0xB   // Light Cyan
#define BIOS_LIGHT_RED   0xC   // Light Red
#define BIOS_LIGHT_MAGENTA 0xD // Light Magenta
#define BIOS_YELLOW      0xE   // Yellow
#define BIOS_WHITE       0xF   // White

//TODO (Optional) : Add Extended VGA Color Palette
/* ONLY IF WE GOT GRAPHICAL FRAMEBUFFER */


#endif // __COLORS_H__