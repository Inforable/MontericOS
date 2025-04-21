#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/cpu/idt.h"
#include "header/cpu/interrupt.h"
#include "header/kernel-entrypoint.h"
#include "header/text/framebuffer.h"
#include "header/driver/keyboard.h"
#include "header/cpu/portio.h"
#include "header/driver/disk.h"
#include "header/filesystem/ext2.h"

#define FRAMEBUFFER_WIDTH 80

extern void load_gdt(struct GDTR *gdtr);

// ini kernel_setup keyboard testing
// void kernel_setup(void)
// {
//     init_gdt();
//     load_gdt(&_gdt_gdtr);
//     pic_remap();
//     initialize_idt();
//     activate_keyboard_interrupt();
//     framebuffer_clear();
//     framebuffer_set_cursor(0, 0);
//
//     int row = 0, col = 0; 
//     keyboard_state_activate();
//     while (true)
//     {
//         char c;
//         get_keyboard_buffer(&c);
//         if (c)
//         {
//             framebuffer_write(row, col, c, 0xF, 0);
//             if (col >= FRAMEBUFFER_WIDTH)
//             {
//                 ++row;
//                 col = 0;
//             }
//             else
//             {
//                 ++col;
//             }
//             framebuffer_set_cursor(row, col);
//         }
//     }
// }

// ini kernel_setup disk testing
// void kernel_setup(void)
// {
//     init_gdt();
//     load_gdt(&_gdt_gdtr);
//     pic_remap();
//     initialize_idt();
//     activate_keyboard_interrupt();
//     framebuffer_clear();
//     framebuffer_set_cursor(0, 0);

//     struct BlockBuffer b_write, b_read;

//     // Isi b_write dengan pola
//     for (int i = 0; i < 512; i++) b_write.buf[i] = i % 16;

//     // Tulis ke LBA 17
//     write_blocks(&b_write, 17, 1);

//     // Baca dari LBA 17 ke b_read
//     read_blocks(&b_read, 17, 1);

//     // Tampilkan byte hasil read ke layar
//     for (int i = 0; i < 32; i++) {
//         char hex_char = "0123456789ABCDEF"[b_read.buf[i] % 16];
//         framebuffer_write(0, i, hex_char, 0xF, 0);  // tulis di baris 0, kolom i
//     }

//     while (true);
// }

// ini kernel_setup ext2 testing
void kernel_setup(void) {
    initialize_filesystem_ext2();

    framebuffer_clear();
    framebuffer_write(0, 0, 'S', 0xF, 0);
    
    const struct EXT2Superblock *sb = get_superblock();
    if (sb->s_magic == EXT2_SUPER_MAGIC) {
        framebuffer_write(0, 1, 'O', 0xA, 0); // OK
    } else {
        framebuffer_write(0, 1, 'X', 0x4, 0); // Gagal
    }

    while (true);
}