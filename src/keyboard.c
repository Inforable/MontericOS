#include "header/driver/keyboard.h"
#include "header/cpu/portio.h"
#include "header/stdlib/string.h"
#include "header/text/framebuffer.h"

// ALUR KERJA KEYBOARD DRIVER (GENERAL)
// 1. Keyboard ngirim sinyal ke hardware interrupt line (IRQ1, Interrupt Request 1) saat tombol keyboard ditekan dan dilepas.
// 2. PIC (Programmable Interrupt Controller) meneruskan sinyal ini sebagai interrupt no 0x21 ke CPU.
// 3. Fungsi `main_interrupt_handler` dipanggil dengan frame.int_number == 0x21.
// 4. Di dalam handler, jika int_number == 0x21, maka `keyboard_isr()` dipanggil.
// 5. `keyboard_isr()` baca scancode dari port keyboard (0x60) dan:
//    - Mengecek apakah tombol ditekan (make code) atau dilepas (break code).
//    - Jika ditekan dan input diaktifkan, konversi scancode ke ASCII dan simpan di keyboard buffer.
// 6. Kernel bisa ambil isi keyboard buffer lewat `get_keyboard_buffer()`.
// 7. Keyboard buffer di-framebuffer_write deh.

// ALUR KERJA SHIFT + KEY COMBO
// 1. Saat tombol Shift ditekan (SHIFT_LEFT_MAKE/SHIFT_RIGHT_MAKE):
//    - keyboard_isr() melihat scancode Shift make,
//    - men-set keyboard_state.shift_down = true,
//    - dan mengirim EOI ke PIC.
// 2. Ketika tombol non-Shift ditekan (make code biasa):
//    - keyboard_isr() baca scancode,
//    - jika keyboard_state.shift_down == true, gunakan keyboard_scancode_shift_map
//      untuk meremap ke symbol atau uppercase letter,
//    - jika shift_down == false, gunakan keyboard_scancode_1_to_ascii_map biasa,
//    - simpan hasil karakter ke keyboard_state.keyboard_buffer.
// 3. Saat tombol Shift dilepas (SHIFT_LEFT_BREAK/SHIFT_RIGHT_BREAK):
//    - keyboard_isr() melihat scancode Shift break,
//    - men-set keyboard_state.shift_down = false,
//    - dan mengirim EOI ke PIC.
// 4. get_keyboard_buffer() kemudian mengambil karakter yang tersimpan,
//    membersihkan buffer, agar siap menerima input berikutnya.

// map buat combo shift + key
static const char keyboard_scancode_shift_map[256] = {
    ['1'] = '!', ['2'] = '@', ['3'] = '#', ['4'] = '$', ['5'] = '%', ['6'] = '^', ['7'] = '&', ['8'] = '*', ['9'] = '(', ['0'] = ')', ['-'] = '_', ['='] = '+', ['['] = '{', [']'] = '}', ['\\'] = '|', [';'] = ':', ['\''] = '"', [','] = '<', ['.'] = '>', ['/'] = '?',
    // letters
    ['a'] = 'A',
    ['b'] = 'B',
    ['c'] = 'C',
    ['d'] = 'D',
    ['e'] = 'E',
    ['f'] = 'F',
    ['g'] = 'G',
    ['h'] = 'H',
    ['i'] = 'I',
    ['j'] = 'J',
    ['k'] = 'K',
    ['l'] = 'L',
    ['m'] = 'M',
    ['n'] = 'N',
    ['o'] = 'O',
    ['p'] = 'P',
    ['q'] = 'Q',
    ['r'] = 'R',
    ['s'] = 'S',
    ['t'] = 'T',
    ['u'] = 'U',
    ['v'] = 'V',
    ['w'] = 'W',
    ['x'] = 'X',
    ['y'] = 'Y',
    ['z'] = 'Z'};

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
    .shift_down = false,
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

    // Shift make
    if (scancode == SHIFT_LEFT_MAKE || scancode == SHIFT_RIGHT_MAKE)
    {
        keyboard_state.shift_down = true;
        pic_ack(IRQ_KEYBOARD);
        return;
    }
    // Shift break
    if (scancode == SHIFT_LEFT_BREAK || scancode == SHIFT_RIGHT_BREAK)
    {
        keyboard_state.shift_down = false;
        pic_ack(IRQ_KEYBOARD);
        return;
    }

    // extended prefix?
    if (scancode == EXTENDED_SCANCODE_BYTE)
    {
        keyboard_state.read_extended_mode = true;
        pic_ack(IRQ_KEYBOARD);
        return;
    }
    if (keyboard_state.read_extended_mode)
    {
        keyboard_state.read_extended_mode = false;
        // handle arrow keys, etc.
        pic_ack(IRQ_KEYBOARD);
        return;
    }

    // ignore break codes
    bool is_break = (scancode & 0x80) != 0;
    if (!is_break && keyboard_state.keyboard_input_on)
    {
        char base = keyboard_scancode_1_to_ascii_map[scancode];
        if (keyboard_state.shift_down)
        {
            // use shifted map if available, else uppercase letter
            char shifted = keyboard_scancode_shift_map[(uint8_t)base];
            keyboard_state.keyboard_buffer =
                shifted ? shifted : (base >= 'a' && base <= 'z' ? base - 'a' + 'A' : base);
        }
        else
        {
            keyboard_state.keyboard_buffer = base;
        }
    }

    pic_ack(IRQ_KEYBOARD);
}