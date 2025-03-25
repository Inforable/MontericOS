#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/text/framebuffer.h"
#include "header/stdlib/string.h"
#include "header/cpu/portio.h"

// https://wiki.osdev.org/Text_Mode_Cursor#Without_the_BIOS
void framebuffer_set_cursor(uint8_t r, uint8_t c) {
    uint16_t pos = r * 80 + c;

	out(CURSOR_PORT_CMD, 0x0F);
	out(CURSOR_PORT_DATA, (uint8_t) (pos & 0xFF));
	out(CURSOR_PORT_CMD, 0x0E);
	out(CURSOR_PORT_DATA, (uint8_t) ((pos >> 8) & 0xFF));
}

void framebuffer_write(uint8_t row, uint8_t col, char c, uint8_t fg, uint8_t bg) {
    uint16_t attrib = (bg << 4) | (fg & 0x0F);

    //  Perlu pointer untuk menunjuk ke alamat offset, biar bisa diakses pake []
    volatile uint16_t * where = (volatile uint16_t *) FRAMEBUFFER_MEMORY_OFFSET ;

    //  Resolusi layar teks 80x25, akses dengan []
    where[row * 80 + col] = c | (attrib << 8);
}

void framebuffer_clear(void) {
    volatile uint16_t* framebuffer = (volatile uint16_t*) FRAMEBUFFER_MEMORY_OFFSET;
    uint16_t empty = (0x07 << 8) | 0x20;  // 0x07 = warna abu-abu dengan latar belakang hitam, 0x20 = karakter kosong

    //  Iterasi untuk layar (80 x 25)
    for (int i = 0; i < 80*25; i++){
        framebuffer[i] = empty;
    }
}
