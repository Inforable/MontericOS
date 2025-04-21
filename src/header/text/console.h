#ifndef _CONSOLE_H
#define _CONSOLE_H

#include <stdint.h>

/** initialize console: clear screen, reset cursor & line lengths */
void console_init(void);

/** write one character, handling wrap, newline, scroll, and backspace */
void console_putc(char c);

/** set cursor position directly (updates the hardware cursor) */
void console_set_cursor(uint8_t row, uint8_t col);

/** move the cursor and update internal state */
void console_move_cursor(int row, int col);

/** get the number of characters printed on a given line */
int console_get_line_length(int row);

/** get the current cursor row */
int console_get_current_row(void);

/** get the current cursor column */
int console_get_current_col(void);

int console_get_max_written_row(void);

#endif