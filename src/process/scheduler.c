#include "header/process/scheduler.h"
#include "header/cpu/portio.h"
#include "header/process/process.h"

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
        if (process_manager_state.active_process_count >= PROCESS_COUNT_MAX) {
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

// void scheduler_switch_to_next_process(void) {
//     /*
//     Di sini pakenya round robin 
//     tp quantum time nanti dulu
//     skrg cm ganti"an aja
//     logikanya gini
//     1. ambil proses yg lg jalan skrg
//     2. set ke waiting
//     3. ambil proses selanjutnya 
//     4. set ke active
//     5. kalo gk ketemu ya emang gk ada proses yg jalan -> balik ke shell
//     */
//     struct ProcessControlBlock* current_running_pcb = process_get_current_running_pcb_pointer();
//     if (current_running_pcb != NULL) current_running_pcb->metadata.state = Waiting; // pause yg skrg
//     /* tar contextnya di switch ke mana jir */
//     int start_idx = 0;

//     if (current_running_pcb != NULL) {
//         for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
//             if (&_process_list[i] == current_running_pcb) {
//                 start_idx = (i + 1) % PROCESS_COUNT_MAX; // cari index selanjutnya
//                 break;
//             }
//         }
//     }

//     /* okeh context switch ternyata di sini */
//     int next = start_idx + 1;
//     for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
//         if (next == start_idx) break;
//         next = (start_idx + i) % PROCESS_COUNT_MAX; // cari index selanjutnya
//         if (_process_list[next].metadata.state == Waiting) {
//             _process_list[start_idx].metadata.state = Waiting; // set ke waiting
//             _process_list[next].metadata.state = Active; // set ke active
//             break;
//         }
//     }

//     if (next == start_idx) {
//         current_running_pcb->metadata.state = Active;
//         paging_use_page_directory(current_running_pcb->context.page_directory_virtual_addr);
//         process_context_switch(current_running_pcb->context);
//     } else { // gak ada proses yg jalan balik lagi ke shell
//         paging_use_page_directory(_process_list[next].context.page_directory_virtual_addr); // ganti CR3
//         process_context_switch(_process_list[next].context); // switch context
//     }
// }

void scheduler_switch_to_next_process(void){
    /**
     * ini ambil current_process  yang berjalan 
    */
    struct ProcessControlBlock* current_process = process_get_current_running_pcb_pointer();

    /**
     * atur processnya jadi waiting
    */
    int current_index = 0; 
    if(current_process != NULL){
        while(current_index < PROCESS_COUNT_MAX){
            if(_process_list[current_index].metadata.state == Active){
                break;
            }
            current_index++;
        }
        current_process->metadata.state = Waiting; 
    }
    
    /**
     * cari proses selanjutnya yang statusnya Waiting
    */
    int next_index = current_index + 1;
    while(true) {
        if(next_index == current_index) break; 
        if(_process_list[next_index].metadata.state == Waiting) {
            _process_list[current_index].metadata.state = Waiting;
            break; 
        }
        next_index = (next_index + 1) % PROCESS_COUNT_MAX;
    } 

    /**
     * kalo misalkan next_index == current_index atau balik ke awal yaudah gada proses lain selain shell 
     * jadi pake shell lagi lmao 
    */
    if(next_index == current_index){
        current_process->metadata.state = Active;
        paging_use_page_directory(current_process->context.page_directory_virtual_addr); 
        process_context_switch(current_process->context);
    }
    /**
     * kalo ada proses lain masuk kesini 
    */
    else{
        _process_list[next_index].metadata.state = Active; 
        paging_use_page_directory(_process_list[next_index].context.page_directory_virtual_addr);
        process_context_switch(_process_list[next_index].context);
    }
}