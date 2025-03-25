#include "header/cpu/gdt.h"

struct SegmentDescriptor create_gdt_entry(
        uint32_t limit,
        uint32_t base,
        uint16_t type,
        uint8_t s,
        uint8_t dpl,
        uint8_t present,
        uint8_t l,
        uint8_t db,
        uint8_t g
    ) 
    {
    struct SegmentDescriptor entry;

    entry.segment_low       = limit & 0xFFFF;
    entry.segment_high      = (limit >> 16) & 0xF;

    entry.base_low          = base & 0xFFFF;
    entry.base_mid          = (base >> 16) & 0xFF;
    entry.base_high         = (base >> 24) & 0xFF;

    entry.type_bit          = type & 0xF;
    entry.non_system        = s & 0b1;
    entry.dpl               = dpl & 0b11;
    entry.present           = present & 0b1;
    
    entry.long_mode         = l & 0b1;
    entry.default_operation = db & 0b1;
    entry.granularity       = g & 0b1;

    return entry;
}

// Global Descriptor Table
struct GlobalDescriptorTable global_descriptor_table;

void init_gdt(){
    global_descriptor_table.table[0] = create_gdt_entry(0, 0, 0, 0, 0, 0, 0, 0, 0);         // Null Descriptor
    global_descriptor_table.table[1] = create_gdt_entry(0xFFFFF, 0, 0xA, 1, 0, 1, 0, 1, 1); // Kernel Code Segment (Execute/Read)
    global_descriptor_table.table[2] = create_gdt_entry(0xFFFFF, 0, 0x2, 1, 0, 1, 0, 1, 1); // Kernel Data Segment (Read/Write)
}
        
// GDTR (GDT Register)
struct GDTR _gdt_gdtr = {
    .size = sizeof(global_descriptor_table) - 1,    // GDT size
    .address = &global_descriptor_table             // Address of GDT
};