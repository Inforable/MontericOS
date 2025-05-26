#include "header/cpu/interrupt.h"
#include "header/cpu/portio.h"
#include "header/cpu/gdt.h"
#include "header/driver/keyboard.h"
#include "header/text/framebuffer.h"
#include "header/filesystem/ext2.h"
#include "header/process/process.h"
#include "header/process/scheduler.h"

void io_wait(void)
{
    out(0x80, 0);
}

void pic_ack(uint8_t irq)
{
    if (irq >= 8)
        out(PIC2_COMMAND, PIC_ACK);
    out(PIC1_COMMAND, PIC_ACK);
}

void pic_remap(void)
{
    // Starts the initialization sequence in cascade mode
    out(PIC1_COMMAND, ICW1_INIT | ICW1_ICW4);
    io_wait();
    out(PIC2_COMMAND, ICW1_INIT | ICW1_ICW4);
    io_wait();
    out(PIC1_DATA, PIC1_OFFSET); // ICW2: Master PIC vector offset
    io_wait();
    out(PIC2_DATA, PIC2_OFFSET); // ICW2: Slave PIC vector offset
    io_wait();
    out(PIC1_DATA, 0b0100); // ICW3: tell Master PIC, slave PIC at IRQ2 (0000 0100)
    io_wait();
    out(PIC2_DATA, 0b0010); // ICW3: tell Slave PIC its cascade identity (0000 0010)
    io_wait();

    out(PIC1_DATA, ICW4_8086);
    io_wait();
    out(PIC2_DATA, ICW4_8086);
    io_wait();

    // Disable all interrupts
    out(PIC1_DATA, PIC_DISABLE_ALL_MASK);
    out(PIC2_DATA, PIC_DISABLE_ALL_MASK);
}

void main_interrupt_handler(struct InterruptFrame frame)
{
    switch (frame.int_number)
    {
    case 0xd:
        __asm__("hlt");
        break;
    case 0xe: // Page Fault
        __asm__("hlt");
        break;
    case IRQ_KEYBOARD + PIC1_OFFSET: // 0x21 - IRQ1: Keyboard
        keyboard_isr();
        break;
    case IRQ_TIMER + PIC1_OFFSET: // 0x20 - IRQ0: Timer
        struct Context ctx;
        ctx.cpu = frame.cpu;
        ctx.eflags = frame.int_stack.eflags;
        ctx.eip = frame.int_stack.eip;
        ctx.page_directory_virtual_addr = process_get_current_running_pcb_pointer()->context.page_directory_virtual_addr;
        scheduler_save_context_to_current_running_pcb(ctx);
        pic_ack(IRQ_TIMER);
        scheduler_switch_to_next_process();
        break;
    case 0x30:
        syscall(frame);
        break;
        // to-do: add more switches
    }

    // pic_ack(frame.int_number);
}

void activate_keyboard_interrupt(void)
{
    // nyalain IRQ keyboard
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_KEYBOARD));
}

struct TSSEntry _interrupt_tss_entry = {
    .ss0  = GDT_KERNEL_DATA_SEGMENT_SELECTOR,
};

void set_tss_kernel_current_stack(void) {
    uint32_t stack_ptr;
    // Reading base stack frame instead esp
    __asm__ volatile ("mov %%ebp, %0": "=r"(stack_ptr) : /* <Empty> */);
    // Add 8 because 4 for ret address and other 4 is for stack_ptr variable
    _interrupt_tss_entry.esp0 = stack_ptr + 8; 
}

void syscall(struct InterruptFrame frame) {
    /*
    Legends:
    0. Read File
    1. Read Directory
    2. Write
    3. Delete
    4. Get Keyboard Input
    5. Putchar
    6. Putstring
    7. Activate Keyboard
    8. Deactivate Keyboard
    9. Get Entry Name
    10. CLS
    11. Get Directory Entry
    12. List Directory
    TODO: more syscall for shell convenience (move cursor, etc)
    */
    switch (frame.cpu.general.eax) {
        case 0:
            *((int8_t*) frame.cpu.general.ecx) = read(
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case 1:
            *((int8_t*) frame.cpu.general.ecx) = read_directory(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case 2:
            *((int8_t*) frame.cpu.general.ecx) = write(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case 3:
            *((int8_t*) frame.cpu.general.ecx) = delete(
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case 4:
            get_keyboard_buffer((char*) frame.cpu.general.ebx);
            break;
        case 5:
            putc((char)(frame.cpu.general.ebx), frame.cpu.general.ecx);
            break;
        case 6:
            puts(
                (char*) frame.cpu.general.ebx, 
                frame.cpu.general.ecx, 
                frame.cpu.general.edx
            ); // Assuming puts() exist in kernel
            break;
        case 7: 
            keyboard_state_activate();
            break;
        case 8:
            keyboard_state_deactivate();
            break;
        case 9:
            *((char**) frame.cpu.general.ecx) = get_entry_name(
                (struct EXT2DirectoryEntry*) frame.cpu.general.ebx
            );
            break;
        case 10:
            framebuffer_clear();
            framebuffer_set_cursor(0, 0);
            break;
        case 11:
            {
                struct EXT2DriverRequest* req = (struct EXT2DriverRequest*) frame.cpu.general.ebx;
                int8_t result = 2; // g ketemu
                struct EXT2Inode dir_inode;
                read_inode(req->parent_inode, &dir_inode);
                
                if ((dir_inode.i_mode & 0xF000) != EXT2_S_IFDIR) {
                    result = 1; // Bukan direktori
                } else {
                    struct BlockBuffer dir_block;
                    read_blocks(&dir_block, dir_inode.i_block[0], 1);

                    uint32_t offset = 0;
                    while (offset < BLOCK_SIZE) {
                        struct EXT2DirectoryEntry* entry = (struct EXT2DirectoryEntry*)(dir_block.buf + offset);
                        if (entry->inode == 0) break;

                        char* entry_name = get_entry_name(entry);
                        
                        if (entry->name_len == req->name_len && 
                            memcmp(entry_name, req->name, req->name_len) == 0) {
                            memcpy(req->buf, entry, sizeof(struct EXT2DirectoryEntry));
                            result = 0; // Success
                            break;
                        }
                        offset += entry->rec_len;
                        if (entry->rec_len == 0) break;
                    }
                }
                *((int8_t*) frame.cpu.general.ecx) = result;
            }
            break;
        case 12:
            {
                struct EXT2DriverRequest* req = (struct EXT2DriverRequest*) frame.cpu.general.ebx;

                struct EXT2Inode dir_inode;
                read_inode(req->parent_inode, &dir_inode);
                
                if ((dir_inode.i_mode & EXT2_S_IFDIR) == 0) {
                    *((int8_t*) frame.cpu.general.ecx) = 1; // Bukan direktori woii
                    break;
                }
                
                struct BlockBuffer block_buf;
                read_blocks(&block_buf, dir_inode.i_block[0], 1);
                uint32_t copy_size = BLOCK_SIZE;
                if (req->buffer_size < BLOCK_SIZE) {
                    copy_size = req->buffer_size;
                }
                
                memcpy(req->buf, block_buf.buf, copy_size);
                
                *((int8_t*) frame.cpu.general.ecx) = 0;
            }
            break;
    }
}
