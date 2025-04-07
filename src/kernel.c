#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/text/framebuffer.h"
#include "header/driver/disk.h"

extern void load_gdt(struct GDTR *gdtr);

// void kernel_setup(void) {
//   uint32_t a;
//   uint32_t volatile b = 0x0000BABE;
//   __asm__("mov $0xCAFE0000, %0" : "=r"(a));

//   init_gdt();
//   load_gdt(&_gdt_gdtr);

//   framebuffer_clear();
//   framebuffer_write(3, 8,  'H', 0, 0xF);
//   framebuffer_write(3, 9,  'a', 0, 0xF);
//   framebuffer_write(3, 10, 'i', 0, 0xF);
//   framebuffer_write(3, 11, '!', 0, 0xF);
//   framebuffer_set_cursor(3, 10);

//   struct BlockBuffer bb;
//   for (int i = 0; i < 512; i++) bb.buf[i] = i % 16;
//   write_blocks(&bb, 17, 1);
//   while (1) b += 1;
// }

void kernel_setup(void)
{
    load_gdt(&_gdt_gdtr);
    pic_remap();
    activate_keyboard_interrupt();
    initialize_idt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);

    struct BlockBuffer b;
    for (int i = 0; i < 512; i++)
        b.buf[i] = i % 16;
    write_blocks(&b, 17, 1);
    while (true)
        ;
}
