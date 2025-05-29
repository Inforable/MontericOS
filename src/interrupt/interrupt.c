#include "header/cpu/interrupt.h"
#include "header/cpu/portio.h"
#include "header/cpu/gdt.h"
#include "header/driver/cmos.h"
#include "header/driver/keyboard.h"
#include "header/text/framebuffer.h"
#include "header/filesystem/ext2.h"
#include "header/process/process.h"
#include "header/process/scheduler.h"
#include "header/user/colors.h"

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
    #define SYS_READ 0                // Read File
    #define SYS_READ_DIR 1            // Read Directory
    #define SYS_WRITE 2               // Write
    #define SYS_DELETE 3              // Delete
    #define SYS_GET_KEYBOARD 4        // Get Keyboard Input
    #define SYS_PUTCHAR 5             // Putchar
    #define SYS_PUTSTRING 6           // Putstring
    #define SYS_ACTIVATE_KEYBOARD 7   // Activate Keyboard
    #define SYS_DEACTIVATE_KEYBOARD 8 // Deactivate Keyboard
    #define SYS_GET_ENTRY_NAME 9      // Get Entry Name
    #define SYS_CLS 10                // Clear Screen
    #define SYS_GET_DIR_ENTRY 11      // Get Directory Entry
    #define SYS_LIST_DIR 12           // List Directory
    #define SYS_EXIT 60               // Exit Process
    !! JANGAN LUPA SAMAIN JUGA DI SYSCALL.H !!
    TODO: more syscall for shell convenience (move cursor, etc)
    */
    switch (frame.cpu.general.eax) {
        case SYS_READ:
            *((int8_t*) frame.cpu.general.ecx) = read(
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case SYS_READ_DIR:
            *((int8_t*) frame.cpu.general.ecx) = read_directory(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case SYS_WRITE:
            *((int8_t*) frame.cpu.general.ecx) = write(
                (struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case SYS_DELETE:
            *((int8_t*) frame.cpu.general.ecx) = delete(
                *(struct EXT2DriverRequest*) frame.cpu.general.ebx
            );
            break;
        case SYS_GET_KEYBOARD:
            get_keyboard_buffer((char*) frame.cpu.general.ebx);
            break;
        case SYS_PUTCHAR:
            putc((char)(frame.cpu.general.ebx), frame.cpu.general.ecx);
            break;
        case SYS_PUTSTRING:
            puts(
                (char*) frame.cpu.general.ebx, 
                frame.cpu.general.ecx, 
                frame.cpu.general.edx
            ); // Assuming puts() exist in kernel
            break;
        case SYS_ACTIVATE_KEYBOARD: 
            keyboard_state_activate();
            break;
        case SYS_DEACTIVATE_KEYBOARD:
            keyboard_state_deactivate();
            break;
        case SYS_GET_ENTRY_NAME:
            *((char**) frame.cpu.general.ecx) = get_entry_name(
                (struct EXT2DirectoryEntry*) frame.cpu.general.ebx
            );
            break;
        case SYS_CLS:
            framebuffer_clear();
            framebuffer_set_cursor(0, 0);
            break;
        case SYS_GET_DIR_ENTRY:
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
        case SYS_LIST_DIR:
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
        case SYS_EXIT:
            {
                int exit_code = (int)frame.cpu.general.ebx; // Exit code dari parameter
                process_exit(exit_code);
                
                // Switch ke proses berikutnya atau kembali ke shell
                scheduler_switch_to_next_process();
                
                // Set return value (tidak akan pernah tercapai untuk proses yang exit)
                *((int8_t*) frame.cpu.general.ecx) = 0;
                break;
            }
        case SYS_CREATE:
            {
                struct EXT2DriverRequest* request = 
                    (struct EXT2DriverRequest*)frame.cpu.general.ebx;

                int32_t result = process_create_user_process(*request);
                *((int8_t*) frame.cpu.general.ecx) = result? -1 : 0;
                break;
            }
        case SYS_TERMINATE:
            {
                uint32_t pid = frame.cpu.general.ebx;
                bool destroy_result = process_destroy(pid);
                *((int8_t*) frame.cpu.general.ecx) = destroy_result ? 0 : -1;
                break;
            }
        case SYS_SHOW:
            {
                struct ProcessInfo* info_buffer = (struct ProcessInfo*)frame.cpu.general.ebx;
                uint32_t max_count = frame.cpu.general.ecx;
                uint32_t* actual_count = (uint32_t*)frame.cpu.general.edx;
                int32_t result = process_get_info_list(info_buffer, max_count, actual_count);
                *((int8_t*) frame.cpu.general.ecx) = result;
                break;
            }
        // Tambahkan di syscall handler:
        case SYS_GET_TIME:
            {
                struct CMOSTime* time_buffer = (struct CMOSTime*)frame.cpu.general.ebx;
                cmos_get_time(time_buffer);
                *((int8_t*)frame.cpu.general.ecx) = 0; // Success
                break;
            }

        case SYS_GET_DATE:
            {
                struct CMOSDate* date_buffer = (struct CMOSDate*)frame.cpu.general.ebx;
                cmos_get_date(date_buffer);
                *((int8_t*)frame.cpu.general.ecx) = 0; // Success
                break;
            }
        case SYS_GET_PROCESS_NAME:
            {
                uint32_t pid = frame.cpu.general.ebx;
                char* user_buffer = (char*)frame.cpu.general.ecx;
                char* process_name = process_get_name_by_pid(pid);
                if (process_name) {
                    uint32_t name_len = strlen(process_name);
                    uint32_t copy_len = name_len < 16 ? name_len : 15;
                    memcpy(user_buffer, process_name, copy_len);
                    user_buffer[copy_len] = '\0';
                    *((int8_t*)frame.cpu.general.edx) = 0;
                } else {
                    *((int8_t*)frame.cpu.general.edx) = -1;
                }
                break;
            }
        case SYS_SHOW_COCK:
            {
                int pos = frame.cpu.general.ecx;
                framebuffer_write(CLOCK_ROW, pos, (char)frame.cpu.general.ebx, BIOS_MAGENTA, BIOS_BLACK);
                break;
            }
    }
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