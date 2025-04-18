#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/cpu/idt.h"
#include "header/cpu/interrupt.h"
#include "header/kernel-entrypoint.h"
#include "header/text/framebuffer.h"
#include "header/driver/keyboard.h"
#include "header/cpu/portio.h"

#define FRAMEBUFFER_WIDTH 80
#define FRAMEBUFFER_HEIGHT 25

static int line_len[FRAMEBUFFER_HEIGHT];

extern void load_gdt(struct GDTR *gdtr);

void kernel_setup(void)
{
    init_gdt();
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();

    framebuffer_clear();
    framebuffer_set_cursor(0, 0);

    // Reset panjang tiap baris
    for (int i = 0; i < FRAMEBUFFER_HEIGHT; i++)
    {
        line_len[i] = 0;
    }

    int row = 0, col = 0;
    keyboard_state_activate();

    while (true)
    {
        char c;
        get_keyboard_buffer(&c);
        if (!c)
            continue;

        if (c == '\b')
        {
            // Backspace
            if (col > 0)
            {
                --col;
                --line_len[row];
            }
            else if (row > 0)
            {
                --row;
                col = line_len[row];
            }
            framebuffer_write(row, col, ' ', 0xF, 0);
        }
        else if (c == '\n')
        {
            // Newline: simpan panjang baris, pindah baris
            line_len[row] = col;
            col = 0;
            if (++row >= FRAMEBUFFER_HEIGHT)
            {
                row = FRAMEBUFFER_HEIGHT - 1;
            }
        }
        else
        {
            // Karakter biasa
            framebuffer_write(row, col, c, 0xF, 0);
            ++col;
            line_len[row] = col;
            if (col >= FRAMEBUFFER_WIDTH)
            {
                col = 0;
                if (++row >= FRAMEBUFFER_HEIGHT)
                {
                    row = FRAMEBUFFER_HEIGHT - 1;
                }
            }
        }

        framebuffer_set_cursor(row, col);
    }
}