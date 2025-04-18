#include "header/text/console.h"
#include "header/text/framebuffer.h"

#define MAX_ROWS FRAMEBUFFER_HEIGHT
#define MAX_COLS FRAMEBUFFER_WIDTH

static int line_len[MAX_ROWS];
static int cur_row, cur_col;
static int max_written_row = 0; // new: tracks the bottommost written row

static void scroll_up(void)
{
    volatile uint16_t *fb = (volatile uint16_t *)FRAMEBUFFER_MEMORY_OFFSET;
    uint16_t empty = (0x07 << 8) | ' ';
    for (int r = 1; r < MAX_ROWS; r++)
    {
        for (int c = 0; c < MAX_COLS; c++)
        {
            fb[(r - 1) * MAX_COLS + c] = fb[r * MAX_COLS + c];
        }
    }
    for (int c = 0; c < MAX_COLS; c++)
    {
        fb[(MAX_ROWS - 1) * MAX_COLS + c] = empty;
    }
}

void console_set_cursor(uint8_t row, uint8_t col)
{
    framebuffer_set_cursor(row, col);
}

void console_move_cursor(int row, int col)
{
    if (row < 0)
        row = 0;
    if (row >= MAX_ROWS)
        row = MAX_ROWS - 1;
    if (col < 0)
        col = 0;
    if (col > line_len[row])
        col = line_len[row];
    cur_row = row;
    cur_col = col;
    console_set_cursor(cur_row, cur_col);
}

void console_init(void)
{
    framebuffer_clear();
    cur_row = cur_col = 0;
    max_written_row = 0;
    for (int i = 0; i < MAX_ROWS; i++)
        line_len[i] = 0;
    console_set_cursor(0, 0);
}

void console_putc(char c)
{
    if (c == '\b')
    {
        if (cur_col > 0)
        {
            --cur_col;
            --line_len[cur_row];
        }
        else if (cur_row > 0)
        {
            --cur_row;
            cur_col = line_len[cur_row];
            // Update max_written_row if the current row becomes empty
            if (cur_row < max_written_row)
            {
                max_written_row = cur_row;
            }
        }
        framebuffer_write(cur_row, cur_col, ' ', 0xF, 0);
    }
    else if (c == '\n')
    {
        line_len[cur_row] = cur_col;
        cur_col = 0;
        if (++cur_row >= MAX_ROWS)
        {
            scroll_up();
            cur_row = MAX_ROWS - 1;
        }
        // Update maximum written row
        if (cur_row > max_written_row)
            max_written_row = cur_row;
    }
    else
    {
        framebuffer_write(cur_row, cur_col, c, 0xF, 0);
        ++cur_col;
        line_len[cur_row] = cur_col;
        if (cur_col >= MAX_COLS)
        {
            cur_col = 0;
            if (++cur_row >= MAX_ROWS)
            {
                scroll_up();
                cur_row = MAX_ROWS - 1;
            }
            if (cur_row > max_written_row)
                max_written_row = cur_row;
        }
        else if (cur_row > max_written_row)
        {
            max_written_row = cur_row;
        }
    }
    console_set_cursor(cur_row, cur_col);
}

int console_get_line_length(int row)
{
    if (row < 0 || row >= MAX_ROWS)
        return 0;
    return line_len[row];
}

int console_get_current_row(void)
{
    return cur_row;
}

int console_get_current_col(void)
{
    return cur_col;
}

int console_get_max_written_row(void)
{
    return max_written_row;
}