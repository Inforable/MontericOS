#include "header/cpu/gdt.h"

// Global Descriptor Table
struct GlobalDescriptorTable global_descriptor_table = {
    .table = {
        { 0, 0, 0, 0, 0, 0, 0, 0, 0 },        // Null Descriptor
        { 0xFFFF, 0, 0xA, 1, 0, 1, 0, 1, 1 }, // Kernel Code Segment (Execute/Read)
        { 0xFFFF, 0, 0x2, 1, 0, 1, 0, 1, 1 }  // Kernel Data Segment (Read/Write)
    }
};

// GDTR (GDT Register)
struct GDTR _gdt_gdtr = {
    sizeof(global_descriptor_table) - 1,      // GDT size
    &global_descriptor_table                  // Address of GDT
};