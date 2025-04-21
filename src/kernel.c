#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/cpu/idt.h"
#include "header/cpu/interrupt.h"
#include "header/kernel-entrypoint.h"
#include "header/text/framebuffer.h"
#include "header/text/console.h"
#include "header/driver/keyboard.h"
#include "header/cpu/portio.h"

extern void load_gdt(struct GDTR *gdtr);

void kernel_setup(void)
{
    init_gdt();
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();

    console_init();
    keyboard_state_activate();
    while (true)
    {
        char c;
        get_keyboard_buffer(&c);
        if (c)
            console_putc(c);
    }
}