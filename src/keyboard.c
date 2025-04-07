#include "header/driver/keyboard.h"
#include "header/cpu/portio.h"
#include "header/stdlib/string.h"
#include "header/text/framebuffer.h"

// ALUR KERJA KEYBOARD DRIVER
// 1. Keyboard ngirim sinyal ke hardware interrupt line (IRQ1) saat tombol ditekan/dilepas.
// 2. PIC (Programmable Interrupt Controller) meneruskan sinyal ini sebagai interrupt no 0x21 ke CPU.
// 3. Fungsi `main_interrupt_handler` dipanggil dengan frame.int_number == 0x21.
// 4. Di dalam handler, jika int_number == 0x21, maka `keyboard_isr()` dipanggil.
// 5. `keyboard_isr()` baca scancode dari port keyboard (0x60) dan:
//    - Mengecek apakah tombol ditekan (make code) atau dilepas (break code).
//    - Jika ditekan dan input diaktifkan, konversi scancode ke ASCII dan simpan di keyboard buffer.
// 6. Kernel bisa ambil isi keyboard buffer lewat `get_keyboard_buffer()`.
// 7. Keyboard buffer di-framebuffer_write deh.


// sorry kena auto-formatting jadi gini
const char keyboard_scancode_1_to_ascii_map[256] = {
    0,
    0x1B,
    '1',
    '2',
    '3',
    '4',
    '5',
    '6',
    '7',
    '8',
    '9',
    '0',
    '-',
    '=',
    '\b',
    '\t',
    'q',
    'w',
    'e',
    'r',
    't',
    'y',
    'u',
    'i',
    'o',
    'p',
    '[',
    ']',
    '\n',
    0,
    'a',
    's',
    'd',
    'f',
    'g',
    'h',
    'j',
    'k',
    'l',
    ';',
    '\'',
    '`',
    0,
    '\\',
    'z',
    'x',
    'c',
    'v',
    'b',
    'n',
    'm',
    ',',
    '.',
    '/',
    0,
    '*',
    0,
    ' ',
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    '-',
    0,
    0,
    0,
    '+',
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,

    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
};

static struct KeyboardDriverState keyboard_state = {
    .read_extended_mode = false,
    .keyboard_input_on = false,
    .keyboard_buffer = 0};

void keyboard_state_activate(void)
{
    keyboard_state.keyboard_input_on = true;
}

void keyboard_state_deactivate(void)
{
    keyboard_state.keyboard_input_on = false;
}

void get_keyboard_buffer(char *buf)
{
    *buf = keyboard_state.keyboard_buffer;
    keyboard_state.keyboard_buffer = 0;
}

void keyboard_isr(void)
{
    uint8_t scancode = in(KEYBOARD_DATA_PORT);

    // Handle specific extended scancode-nya
    if (keyboard_state.read_extended_mode)
    {
        keyboard_state.read_extended_mode = false;
        // TODO: Handle extended keys (arrow keys, dll)
    }
    // EXTENDED_SCANCODE_BYTE: tanda bahwa char merupakan extended char
    else if (scancode == EXTENDED_SCANCODE_BYTE)
    {
        keyboard_state.read_extended_mode = true;
    }
    else
    {
        // (scancode & 0b10000000) bakal 0 kalo scancode berupa 'make'
        bool is_break = (scancode & 0b10000000) != 0;
        if (!is_break && keyboard_state.keyboard_input_on)
        {
            char ascii = keyboard_scancode_1_to_ascii_map[scancode];
            keyboard_state.keyboard_buffer = ascii;
        }
    }

    // TODO: handle uppercase letter kah, maybe backspace?

    pic_ack(IRQ_KEYBOARD);
}