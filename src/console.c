#include "header/text/console.h"
#include "header/text/framebuffer.h"
#include "header/stdlib/string.h"

#define MAX_ROWS FRAMEBUFFER_HEIGHT
#define MAX_COLS FRAMEBUFFER_WIDTH

static int line_len[MAX_ROWS];
static int cur_row, cur_col;
static int max_written_row = 0; // tracks bottommost written row

// New: a software buffer holding each row’s characters
static char console_buffer[MAX_ROWS][MAX_COLS];

static void scroll_up(void)
{
    volatile uint16_t *fb = (volatile uint16_t *)FRAMEBUFFER_MEMORY_OFFSET;
    uint16_t empty = (0x07 << 8) | ' ';
    for (int r = 1; r < MAX_ROWS; r++)
    {
        // Move framebuffer row up
        for (int c = 0; c < MAX_COLS; c++)
        {
            fb[(r - 1) * MAX_COLS + c] = fb[r * MAX_COLS + c];
            console_buffer[r - 1][c] = console_buffer[r][c];
            line_len[r - 1] = line_len[r];
        }
    }
    // Clear last row
    for (int c = 0; c < MAX_COLS; c++)
    {
        fb[(MAX_ROWS - 1) * MAX_COLS + c] = empty;
        console_buffer[MAX_ROWS - 1][c] = ' ';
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

static void console_refresh_row(int row)
{
    // Redraw entire row from our buffer.
    for (int c = 0; c < MAX_COLS; c++)
    {
        char ch = console_buffer[row][c];
        if (c < line_len[row])
            framebuffer_write(row, c, ch, 0xF, 0);
        else
            framebuffer_write(row, c, ' ', 0xF, 0);
    }
}

void console_init(void)
{
    framebuffer_clear();
    cur_row = cur_col = 0;
    max_written_row = 0;
    for (int i = 0; i < MAX_ROWS; i++)
    {
        line_len[i] = 0;
        memset(console_buffer[i], ' ', MAX_COLS);
    }
    console_set_cursor(0, 0);
}

void console_putc(char c)
{
    if (c == '\b')
    {
        if (cur_col > 0)
        {
            // Shift left characters after cursor position
            for (int i = cur_col; i < line_len[cur_row]; i++)
            {
                console_buffer[cur_row][i - 1] = console_buffer[cur_row][i];
            }
            cur_col--;
            line_len[cur_row]--;
            console_buffer[cur_row][line_len[cur_row]] = ' ';
            console_refresh_row(cur_row);
        }
        else if (cur_row > 0)
        {
            cur_row--;
            cur_col = line_len[cur_row];
            // Optionally update max_written_row if necessary.
        }
    }
    else if (c == '\n')
    {
        // Newline: end current row and move to beginning of next row.
        line_len[cur_row] = cur_col;
        cur_col = 0;
        if (++cur_row >= MAX_ROWS)
        {
            scroll_up();
            cur_row = MAX_ROWS - 1;
        }
        if (cur_row > max_written_row)
            max_written_row = cur_row;
    }
    else
    {
        // Insertion mode: if cursor is not at the end, shift right.
        if (cur_col < line_len[cur_row])
        {
            // Shift right characters from cur_col to end.
            // If row is full, take the rightmost character and wrap to next row.
            if (line_len[cur_row] < MAX_COLS)
            {
                for (int i = line_len[cur_row]; i >= cur_col; i--)
                {
                    console_buffer[cur_row][i + 1] = console_buffer[cur_row][i];
                }
                line_len[cur_row]++;
            }
            else
            {
                // When the current row is full, push the last character to next row.
                char overflow = console_buffer[cur_row][MAX_COLS - 1];
                for (int i = MAX_COLS - 1; i > cur_col; i--)
                {
                    console_buffer[cur_row][i] = console_buffer[cur_row][i - 1];
                }
                console_buffer[cur_row][cur_col] = c;
                console_refresh_row(cur_row);
                // Now, insert the overflow character at beginning of next row.
                cur_row++;
                cur_col = 0;
                if (cur_row >= MAX_ROWS)
                {
                    scroll_up();
                    cur_row = MAX_ROWS - 1;
                }
                // Shift next row to right to make space.
                for (int i = line_len[cur_row]; i >= 0; i--)
                {
                    if (i < MAX_COLS)
                        console_buffer[cur_row][i + 1] = console_buffer[cur_row][i];
                }
                console_buffer[cur_row][0] = overflow;
                line_len[cur_row]++;
                console_refresh_row(cur_row);
                goto update_cursor;
            }
            console_buffer[cur_row][cur_col] = c;
        }
        else
        {
            // Append mode.
            if (cur_col < MAX_COLS)
            {
                console_buffer[cur_row][cur_col] = c;
                line_len[cur_row]++;
            }
            else
            {
                // If current row is filled, wrap to next row.
                cur_row++;
                cur_col = 0;
                if (cur_row >= MAX_ROWS)
                {
                    scroll_up();
                    cur_row = MAX_ROWS - 1;
                }
                console_buffer[cur_row][cur_col] = c;
                line_len[cur_row] = 1;
            }
        }
        console_refresh_row(cur_row);
        cur_col++;
    }

update_cursor:
    if (cur_col >= MAX_COLS)
    {
        // Wrap to next row.
        cur_row++;
        cur_col = 0;
        if (cur_row >= MAX_ROWS)
        {
            scroll_up();
            cur_row = MAX_ROWS - 1;
        }
    }
    if (cur_row > max_written_row)
        max_written_row = cur_row;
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