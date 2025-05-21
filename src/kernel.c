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

// ini kernel_setup untuk create ext2 testing
// void kernel_setup(void) {
//     init_gdt();
//     load_gdt(&_gdt_gdtr);
//     pic_remap();
//     initialize_idt();
//     activate_keyboard_interrupt();
//     framebuffer_clear();
//     framebuffer_set_cursor(0, 0);
//     initialize_filesystem_ext2();
// }

// ini kernel_setup untuk read_directory ext2
// void kernel_setup(void) {
//     init_gdt();
//     load_gdt(&_gdt_gdtr);
//     pic_remap();
//     initialize_idt();
//     activate_keyboard_interrupt();
//     framebuffer_clear();
//     framebuffer_set_cursor(0, 0);

//     // Inisialisasi filesystem
//     initialize_filesystem_ext2();

//     uint8_t dir_buf[512];

//     // Setup request baca direktori root (inode 2)
//     struct EXT2DriverRequest req = {0};
//     req.parent_inode = 2;     // root inode
//     req.buf = dir_buf;
//     req.buffer_size = sizeof(dir_buf);
//     req.name = (char *)".";   // misal cari "."
//     req.name_len = 1;

//     int8_t res = read_directory(&req);

//     // Print hasil error code (single digit) di posisi (0,0)
//     framebuffer_write(0, 0, 'R', 0xF, 0);
//     framebuffer_write(0, 1, 'e', 0xF, 0);
//     framebuffer_write(0, 2, 's', 0xF, 0);
//     framebuffer_write(0, 3, ':', 0xF, 0);
//     framebuffer_write(0, 4, '0' + (res >= 0 ? res : 0), 0xF, 0);

//     // Kalau sukses, print karakter pertama hasil baca di posisi (1,0)
//     if (res == 0) {
//         framebuffer_write(1, 0, dir_buf[0], 0xF, 0);
//     }
// }

// ini kernel_setup untuk read_directory, read (file), write
void kernel_setup(void) {
    init_gdt();
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);

    initialize_filesystem_ext2();

    // Buffer untuk baca data direktori dan file
    static uint8_t buffer[512];

    // Write
    struct EXT2DriverRequest write_req = {0};
    write_req.parent_inode = 2;  // root inode
    write_req.name = "testfile";
    write_req.name_len = 8;
    write_req.buf = (void *)"Hello EXT2!";
    write_req.buffer_size = 11;
    write_req.is_directory = false;

    int8_t res_write = write(&write_req);

    framebuffer_write(0, 0, 'W', 0xF, 0);
    framebuffer_write(0, 1, 'r', 0xF, 0);
    framebuffer_write(0, 2, 'i', 0xF, 0);
    framebuffer_write(0, 3, 't', 0xF, 0);
    framebuffer_write(0, 4, 'e', 0xF, 0);
    framebuffer_write(0, 5, ':', 0xF, 0);
    framebuffer_write(0, 6, '0' + (res_write >= 0 ? res_write : 0), 0xF, 0);

    // Read Directory
    struct EXT2DriverRequest dir_req = {0};
    dir_req.parent_inode = 2; // root
    dir_req.name = ".";
    dir_req.name_len = 1;
    dir_req.buf = buffer;
    dir_req.buffer_size = sizeof(buffer);

    int8_t res_read_dir = read_directory(&dir_req);

    framebuffer_write(1, 0, 'D', 0xF, 0);
    framebuffer_write(1, 1, 'i', 0xF, 0);
    framebuffer_write(1, 2, 'r', 0xF, 0);
    framebuffer_write(1, 3, ':', 0xF, 0);
    framebuffer_write(1, 4, '0' + (res_read_dir >= 0 ? res_read_dir : 0), 0xF, 0);

    // Read (file)
    struct EXT2DriverRequest read_req = {0};
    read_req.parent_inode = 2; // root
    read_req.name = "testfile";
    read_req.name_len = 8;
    read_req.buf = buffer;
    read_req.buffer_size = sizeof(buffer);
    read_req.is_directory = false;

    int8_t res_read = read(read_req);

    framebuffer_write(2, 0, 'R', 0xF, 0);
    framebuffer_write(2, 1, 'e', 0xF, 0);
    framebuffer_write(2, 2, 'a', 0xF, 0);
    framebuffer_write(2, 3, 'd', 0xF, 0);
    framebuffer_write(2, 4, ':', 0xF, 0);
    framebuffer_write(2, 5, '0' + (res_read >= 0 ? res_read : 0), 0xF, 0);

    if (res_read == 0) {
        framebuffer_write(3, 0, buffer[0], 0xF, 0);
    }
}

// ini kernel_setup ext2 read testing and write testing
// void kernel_setup(void) {
//     // Initialize GDT, IDT, Interrupts, Framebuffer
//     init_gdt();
//     load_gdt(&_gdt_gdtr);
//     pic_remap();
//     initialize_idt();
//     activate_keyboard_interrupt();
//     framebuffer_clear();
//     framebuffer_set_cursor(0, 0);

//     // EXT2 Initialization (format if needed)
//     initialize_filesystem_ext2();

//     // Prepare file to write
//     char *text = "Halo Dunia!";
//     struct EXT2DriverRequest write_req = {
//         .buf = text,
//         .name = "a",          // file name = "a"
//         .name_len = 1,
//         .parent_inode = 1,    // root directory
//         .buffer_size = 11,
//         .is_directory = false
//     };

//     framebuffer_write(3, 0, 'S', 0xF, 0); // S = Start
//     int8_t res_write = write(&write_req);

//     // Prepare to read file back
//     uint8_t read_buffer[512] = {0};
//     struct EXT2DriverRequest read_req = {
//         .buf = read_buffer,
//         .name = "a",
//         .name_len = 1,
//         .parent_inode = 1,
//         .buffer_size = 512,
//         .is_directory = false
//     };

//     int8_t res_read = read(read_req);

//     // framebuffer_write(3, 0, 'W', 0xF, 0);
//     // framebuffer_write(3, 1, '0' + res_write, 0xF, 0);
//     // framebuffer_write(3, 3, 'R', 0xF, 0);
//     // framebuffer_write(3, 4, '0' + res_read, 0xF, 0);
//     // framebuffer_write(4, 0, read_buffer[0], 0xF, 0); // Lihat hasil isi file

//     // Output debug info
//     framebuffer_write(1, 0, 'W', 0xF, 0); framebuffer_write(1, 1, '0' + res_write, 0xF, 0);
//     framebuffer_write(1, 3, 'R', 0xF, 0); framebuffer_write(1, 4, '0' + res_read, 0xF, 0);
//     framebuffer_write(2, 0, read_buffer[0], 0xF, 0);  // should show 'H'

//     // Check result
//     if (res_write == 0 && res_read == 0 && memcmp(read_buffer, text, 11) == 0) {
//         framebuffer_write(0, 0, 'O', 0xA, 0);
//         framebuffer_write(0, 1, 'K', 0xA, 0);
//     } else {
//         framebuffer_write(0, 0, 'E', 0x4, 0);
//         framebuffer_write(0, 1, 'R', 0x4, 0);
//         framebuffer_write(0, 2, 'R', 0x4, 0);
//     }

//     while (true);
// }

// ini kernel_setup ext2 delete, read testing and write testing for file
// void kernel_setup(void) {
//     init_gdt();
//     load_gdt(&_gdt_gdtr);
//     pic_remap();
//     initialize_idt();
//     activate_keyboard_interrupt();
//     framebuffer_clear();
//     framebuffer_set_cursor(0, 0);

//     // Initialize EXT2 filesystem
//     initialize_filesystem_ext2();

//     char *text = "Halo Dunia!";
//     struct EXT2DriverRequest req_write = {
//         .buf = text,
//         .name = "a",
//         .name_len = 1,
//         .parent_inode = 1,
//         .buffer_size = 11,
//         .is_directory = false
//     };

//     int8_t res_write = write(&req_write);

//     uint8_t read_buf1[512] = {0};
//     struct EXT2DriverRequest req_read1 = {
//         .buf = read_buf1,
//         .name = "a",
//         .name_len = 1,
//         .parent_inode = 1,
//         .buffer_size = 512,
//         .is_directory = false
//     };

//     int8_t res_read1 = read(req_read1);

//     struct EXT2DriverRequest req_delete = {
//         .name = "a",
//         .name_len = 1,
//         .parent_inode = 1,
//         .is_directory = false
//     };

//     int8_t res_delete = delete(req_delete);

//     uint8_t read_buf2[512] = {0};
//     struct EXT2DriverRequest req_read2 = {
//         .buf = read_buf2,
//         .name = "a",
//         .name_len = 1,
//         .parent_inode = 1,
//         .buffer_size = 512,
//         .is_directory = false
//     };

//     int8_t res_read2 = read(req_read2);

//     // Output status
//     framebuffer_write(1, 0, 'W', 0xF, 0); framebuffer_write(1, 1, '0' + res_write, 0xF, 0);
//     framebuffer_write(1, 3, 'R', 0xF, 0); framebuffer_write(1, 4, '0' + res_read1, 0xF, 0);
//     framebuffer_write(1, 6, 'D', 0xF, 0); framebuffer_write(1, 7, '0' + res_delete, 0xF, 0);
//     framebuffer_write(1, 9, 'R', 0xF, 0); framebuffer_write(1, 10, '0' + res_read2, 0xF, 0);

//     // Expected: read1 succeed and match, delete succeed, read2 fail
//     if (res_write == 0 && res_read1 == 0 &&
//         memcmp(read_buf1, text, 11) == 0 &&
//         res_delete == 0 && res_read2 == 2) {
//         framebuffer_write(0, 0, 'O', 0xA, 0);
//         framebuffer_write(0, 1, 'K', 0xA, 0);
//     } else {
//         framebuffer_write(0, 0, 'E', 0x4, 0);
//         framebuffer_write(0, 1, 'R', 0x4, 0);
//         framebuffer_write(0, 2, 'R', 0x4, 0);
//     }

//     while (true);
// }
