#ifndef __STDIO_H__
#define __STDIO_H__

#include <stdint.h>
#include "header/user/syscall.h"

// Simple FILE structure (minimal implementation)
typedef struct {
    int fd;      // File descriptor (1 for stdout, 2 for stderr)
    uint8_t color; // Text color attribute
} FILE;

//FILE structure and functions
extern FILE _stdout;
extern FILE _stderr;
extern FILE* stdout;
extern FILE* stderr;

void set_text_color(FILE* stream, uint8_t color);

int fputs(const char str[], FILE* stream);

#endif // __STDIO_H__