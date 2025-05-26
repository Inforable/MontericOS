#include "header/process/scheduler.h"

/* copas dari book.. keknya bakal dipake pas init */
void activate_timer_interrupt(void) {
    __asm__ volatile("cli");
    // Setup how often PIT fire
    uint32_t pit_timer_counter_to_fire = PIT_TIMER_COUNTER;
    out(PIT_COMMAND_REGISTER_PIO, PIT_COMMAND_VALUE);
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) (pit_timer_counter_to_fire & 0xFF));
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) ((pit_timer_counter_to_fire >> 8) & 0xFF));

    // Activate the interrupt
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_TIMER));
}

void scheduler_init(void) {
    activate_timer_interrupt();
    // terus apa?
    /*
    oh ya
    cari yg nunggu dr list -> jalanin
    */

    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if (process_state.active_process_count >= PROCESS_COUNT_MAX) {
            return; //udeh gabisa wak perutnya penuh
        }
        else if (_process_list[i].metadata.state == Waiting) {
            _process_list[i].metadata.state = Active; //jalanin kalo ketemu
        }
    }
}

/* ini dia ngeset context dr context switch ke pcb yg lg jalan */
void scheduler_save_context_to_current_running_pcb(struct Context ctx) {
    struct ProcessControlBlock* current_running_pcb = process_get_current_running_pcb_pointer();
    if (current_running_pcb != NULL) current_running_pcb->context = ctx;
}

void scheduler_switch_to_next_process(void) {
    /*
    Di sini pakenya round robin 
    tp quantum time nanti dulu
    skrg cm ganti"an aja
    logikanya gini
    1. ambil proses yg lg jalan skrg
    2. set ke waiting
    3. ambil proses selanjutnya 
    4. set ke active
    5. kalo gk ketemu ya emang gk ada proses yg jalan 
    */
    struct ProcessControlBlock* current_running_pcb = process_get_current_running_pcb_pointer();
    if (current_running_pcb != NULL) current_running_pcb->metadata.state = Waiting; // pause yg skrg
    /* tar contextnya di switch ke mana jir */
    int start_idx = 0;

    if (current_running_pcb != NULL) {
        for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
            if (&_process_list[i] == current_running_pcb) {
                start_idx = (i + 1) % PROCESS_COUNT_MAX; // cari index selanjutnya
                break;
            }
        }
    }

    bool next = false;
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        int idx = (start_idx + i) % PROCESS_COUNT_MAX; // cari index selanjutnya
        if (_process_list[idx].metadata.state == Waiting) {
            _process_list[idx].metadata.state = Active; // set ke active
            process_set_current_running_pcb_pointer(&_process_list[idx]); // set pointer ke next
            next = true;
            break;
        }
    }

    if (!next) process_set_current_running_pcb_pointer(NULL); // gak ada proses yg jalan balik lagi ke shell

    /* okeh context switch sama change CR3 di sini */
    struct ProcessControlBlock* next_running_pcb = process_get_current_running_pcb_pointer();
    if (next_running_pcb != NULL) {
        if (next_running_pcb->context.page_directory_virtual_addr != NULL) {
            paging_use_page_directory(next_running_pcb->context.page_directory_virtual_addr);
        } // ganti CR3 di sini

        process_context_switch(next_running_pcb->context);
    }
}