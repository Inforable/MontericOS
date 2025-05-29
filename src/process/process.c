#include "header/process/process.h"
#include "header/memory/paging.h"
#include "header/stdlib/string.h"
#include "header/cpu/gdt.h"

struct ProcessState process_manager_state = {
    .active_process_count = 0,
    .last_pid = 0
};

struct ProcessControlBlock _process_list[PROCESS_COUNT_MAX];

uint32_t process_generate_new_pid(void) {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if(_process_list[i].metadata.state == Inactive) return i;
    }
    return process_manager_state.last_pid++;
}

int32_t process_list_get_inactive_index() {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i){
        if(_process_list[i].metadata.state == Inactive) return i;
    }
    return -1;
}

struct ProcessControlBlock* process_get_current_running_pcb_pointer(void) {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if(_process_list[i].metadata.state == Active) return &_process_list[i];
    }
    return NULL;
}

int32_t process_create_user_process(struct EXT2DriverRequest request) {
    int32_t retcode = PROCESS_CREATE_SUCCESS; 
    if (process_manager_state.active_process_count >= PROCESS_COUNT_MAX) {
        retcode = PROCESS_CREATE_FAIL_MAX_PROCESS_EXCEEDED;
        goto exit_cleanup;
    }

    // Ensure entrypoint is not located at kernel's section at higher half
    if ((uint32_t) request.buf >= KERNEL_VIRTUAL_ADDRESS_BASE) {
        retcode = PROCESS_CREATE_FAIL_INVALID_ENTRYPOINT;
        goto exit_cleanup;
    }

    // Check whether memory is enough for the executable and additional frame for user stack
    uint32_t page_frame_count_needed = (request.buffer_size + PAGE_FRAME_SIZE) / PAGE_FRAME_SIZE;
    if (!paging_allocate_check(page_frame_count_needed) || page_frame_count_needed > PROCESS_PAGE_FRAME_COUNT_MAX) {
        retcode = PROCESS_CREATE_FAIL_NOT_ENOUGH_MEMORY;
        goto exit_cleanup;
    }

    // Process PCB 
    int32_t p_index = process_list_get_inactive_index();
    if (p_index == -1) {
        retcode = PROCESS_CREATE_FAIL_MAX_PROCESS_EXCEEDED;
        goto exit_cleanup;
    }

    struct ProcessControlBlock *new_pcb = &(_process_list[p_index]);

    // alokasi proses baru tapi masih waiting
    memcpy(new_pcb->metadata.process_name, request.name, 8);
    new_pcb->metadata.pid = process_generate_new_pid();
    new_pcb->metadata.state = Waiting;

    // alokasi page dir buat context
    struct PageDirectory* page_directory = paging_create_new_page_directory();
    if (page_directory == NULL) {
        retcode = PROCESS_CREATE_FAIL_NOT_ENOUGH_MEMORY;
        goto exit_cleanup;
    }

    new_pcb->context.page_directory_virtual_addr = page_directory;

    struct PageDirectory* current_page = paging_get_current_page_directory_addr();
    void* program_base_addr = request.buf; // ambil base addr program
    if (!paging_allocate_user_page_frame(page_directory, program_base_addr)) {
        retcode = PROCESS_CREATE_FAIL_NOT_ENOUGH_MEMORY;
        goto exit_cleanup;
    }

    /* yaya bakal banyak NOT ENUF MEMORY soalnya emg bakal nyoba allocate, 
    kalo di atas berhasil tp pas paging gagal ya emg gacukup 
    makanya buat failsafe dibikin gini deh */

    char kernel_name[PROCESS_NAME_LENGTH_MAX];
    if (request.name != NULL) {
        memcpy(kernel_name, request.name, request.name_len);
        kernel_name[request.name_len] = '\0';
        request.name = kernel_name; // Point to our kernel copy instead
    }
    
    paging_use_page_directory(page_directory);

    int8_t read_result = read(request);
    /* kalo fs gagal baca safe mechanism:
     kosongin new pcb
     back ke page sebelumnya */
    if (read_result != 0) {
        memset(new_pcb, 0, sizeof(struct ProcessControlBlock));
        paging_use_page_directory(current_page);
        retcode = PROCESS_CREATE_FAIL_FS_READ_FAILURE;
        goto exit_cleanup;
    }

    paging_use_page_directory(current_page);

    new_pcb->memory.virtual_addr_used[0] = program_base_addr;
    new_pcb->memory.page_frame_used_count++;

    //context cpu buat proses
    struct CPURegister* cpu = &new_pcb->context.cpu;
    cpu->index.edi = 0;
    cpu->index.esi = 0;
    cpu->stack.ebp = 0;
    cpu->stack.esp = 0x400000 - 4;
    cpu->general.ebx = 0;
    cpu->general.edx = 0;
    cpu->general.ecx = 0;
    cpu->general.eax = 0;

    // dari book segment ambil pake GDT
    uint32_t segment_value = GDT_USER_DATA_SEGMENT_SELECTOR | 0x3;
    cpu->segment.gs = segment_value;
    cpu->segment.fs = segment_value;
    cpu->segment.es = segment_value;
    cpu->segment.ds = segment_value;

    //eflags litereli copas dr book njer
    new_pcb->context.eflags |= CPU_EFLAGS_BASE_FLAG | CPU_EFLAGS_FLAG_INTERRUPT_ENABLE;

    new_pcb->context.eip = 0; //set eip ke 0 (pointer start)

    process_manager_state.active_process_count++;
exit_cleanup:
    return retcode;
}

bool process_destroy(uint32_t pid) {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if (_process_list[i].metadata.pid == pid) {
            memset(&_process_list[i], 0, sizeof(struct ProcessControlBlock));
            _process_list[i].metadata.state = Inactive;
            process_manager_state.active_process_count--;
            return true;
        }
    }
    return false;
}

void process_exit(int exit_code) {
    struct ProcessControlBlock* current_pcb = process_get_current_running_pcb_pointer();
    
    if (current_pcb != NULL) {
        // Set process state menjadi terminated
        current_pcb->metadata.state = Terminated;
        
        // Store exit code (optional, untuk debugging/monitoring)
        current_pcb->metadata.exit_code = exit_code;
    }
}

/**
 * Get list of process information
 * @param info_buffer Buffer to store process info
 * @param max_count Maximum number of processes to return
 * @param actual_count Actual number of processes returned
 * @return 0 if success, negative error code if failed
 */
int32_t process_get_info_list(struct ProcessInfo* info_buffer, uint32_t max_count, uint32_t* actual_count) {
    if (!info_buffer || !actual_count) {
        return -1; // Invalid parameters
    }
    
    uint32_t count = 0;
    
    for (int i = 0; i < PROCESS_COUNT_MAX && count < max_count; i++) {
        if (_process_list[i].metadata.state != Inactive) {
            info_buffer[count].pid = _process_list[i].metadata.pid;
            info_buffer[count].state = _process_list[i].metadata.state;
            info_buffer[count].exit_code = _process_list[i].metadata.exit_code;
            info_buffer[count].memory_usage = _process_list[i].memory.page_frame_used_count;
            
            // Copy process name safely
            memcpy(info_buffer[count].process_name, 
                   _process_list[i].metadata.process_name, 
                   sizeof(_process_list[i].metadata.process_name));
            info_buffer[count].process_name[15] = '\0'; // Ensure null termination
            
            count++;
        }
    }
    
    *actual_count = count;
    return 0;
}

char* process_get_name_by_pid(uint32_t pid) {
    for (int i = 0; i < PROCESS_COUNT_MAX; ++i) {
        if (_process_list[i].metadata.pid == pid) {
            return _process_list[i].metadata.process_name;
        }
    }
    return NULL;
}