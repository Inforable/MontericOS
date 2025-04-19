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
            // Shift left characters after the cursor.
            for (int i = cur_col; i < line_len[cur_row]; i++)
            {
                console_buffer[cur_row][i - 1] = console_buffer[cur_row][i];
            }
            cur_col--;
            line_len[cur_row]--;
            console_buffer[cur_row][line_len[cur_row]] = ' ';
            console_refresh_row(cur_row);
            // If this removal empties the bottom row, update max_written_row.
            if (cur_row == max_written_row && line_len[cur_row] == 0 && cur_row > 0)
                max_written_row = cur_row - 1;
        }
        else if (cur_row > 0)
        {
            // When at the start of a row, remove the newline by moving to the previous row.
            cur_row--;
            cur_col = line_len[cur_row];
            // If the row we just left was at the bottom and is now empty, update max_written_row.
            if (cur_row == max_written_row && line_len[cur_row + 1] == 0)
                max_written_row = cur_row;
            console_set_cursor(cur_row, cur_col);
        }
    }
    else if (c == '\n')
    {
        if (cur_col < line_len[cur_row])
        {
            // There is text after the cursor: extract the tail.
            int partial_len = line_len[cur_row] - cur_col;
            char partial[MAX_COLS];
            memcpy(partial, &console_buffer[cur_row][cur_col], partial_len);

            // Truncate the current row at the cursor.
            line_len[cur_row] = cur_col;
            for (int i = cur_col; i < MAX_COLS; i++)
                console_buffer[cur_row][i] = ' ';
            console_refresh_row(cur_row);

            // Cascade: shift rows downward starting at the bottommost written row.
            if (max_written_row < MAX_ROWS - 1)
            {
                // We have room; shift rows from max_written_row down to cur_row+1.
                for (int r = max_written_row; r >= cur_row + 1; r--)
                {
                    memcpy(console_buffer[r + 1], console_buffer[r], MAX_COLS);
                    line_len[r + 1] = line_len[r];
                    console_refresh_row(r + 1);
                }
                max_written_row++;
            }
            else
            {
                // At bottom: shift rows downward (discard last row).
                for (int r = max_written_row - 1; r >= cur_row + 1; r--)
                {
                    memcpy(console_buffer[r + 1], console_buffer[r], MAX_COLS);
                    line_len[r + 1] = line_len[r];
                    console_refresh_row(r + 1);
                }
                // Clear the last row.
                for (int i = 0; i < MAX_COLS; i++)
                    console_buffer[MAX_ROWS - 1][i] = ' ';
                line_len[MAX_ROWS - 1] = 0;
                console_refresh_row(MAX_ROWS - 1);
                // max_written_row remains MAX_ROWS - 1.
            }
            // Insert the tail into row cur_row+1.
            memcpy(console_buffer[cur_row + 1], partial, partial_len);
            line_len[cur_row + 1] = partial_len;
            console_refresh_row(cur_row + 1);
        }
        // Advance to new row.
        cur_row++;
        cur_col = 0;
        if (cur_row >= MAX_ROWS)
        {
            scroll_up();
            cur_row = MAX_ROWS - 1;
        }
        if (cur_row > max_written_row)
            max_written_row = cur_row;
        console_set_cursor(cur_row, cur_col);
    }
    else
    {
        // Insertion mode: if not appending, shift right.
        if (cur_col < line_len[cur_row])
        {
            if (line_len[cur_row] < MAX_COLS)
            {
                // Shift characters to the right starting at cur_col.
                for (int i = line_len[cur_row]; i >= cur_col; i--)
                {
                    console_buffer[cur_row][i + 1] = console_buffer[cur_row][i];
                }
                line_len[cur_row]++;
            }
            else
            {
                // For a full row, you could implement row wrapping here.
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
                // Wrap to the next row.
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

    if (cur_col >= MAX_COLS)
    {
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