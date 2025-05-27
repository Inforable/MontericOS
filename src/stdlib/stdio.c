#include "header/stdlib/stdio.h"
#include "header/stdlib/string.h"
#include "header/user/syscall.h"
#include "header/user/colors.h"

// Actual definitions
FILE _stdout = {1, BIOS_WHITE};
FILE _stderr = {2, BIOS_LIGHT_RED};
FILE *stdout = &_stdout;
FILE *stderr = &_stderr;

void set_text_color(FILE *stream, uint8_t color)
{
    stream->color = color;
}

int fputs(const char str[], FILE *stream)
{
    if (!str)
        return -1;

    // Use syscall 6 for text output
    syscall(SYS_PUTSTRING, (uint32_t)str, strlen(str), stream->color);
    return 0;
}

int puts(const char *str)
{
    int result = fputs(str, stdout);
    fputs("\n", stdout);
    return result;
}

int putchar(int c)
{
    char ch = (char)c;
    // Use syscall 5 for character output
    syscall(SYS_PUTCHAR, (uint32_t)&ch, stdout->color, 0);
    return c;
}

char getchar(void)
{
    char c;
    // Use syscall 4 for keyboard input
    syscall(SYS_GET_KEYBOARD, (uint32_t)&c, 0, 0);
    return c;
}