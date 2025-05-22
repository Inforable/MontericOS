#include "header/cpu/idt.h"
#include "header/cpu/portio.h"

// IDT
struct InterruptDescriptorTable interrupt_descriptor_table;

// IDTR (IDT Register)
struct IDTR _idt_idtr = {
  .size = sizeof(interrupt_descriptor_table) - 1,  // IDT size
  .address = &interrupt_descriptor_table           // Address of IDT
};

void set_interrupt_gate(uint8_t int_vector, void *handler_address, uint16_t gdt_seg_selector, uint8_t privilege){
  uint32_t handler_addr = (uint32_t) handler_address; //di typecast dl
  struct IDTGate *gate = &interrupt_descriptor_table.table[int_vector];

  gate->offset_low = handler_addr & 0xFFFF;
  gate->offset_high = (handler_addr >> 16) & 0xFFFF;

  gate->segment = gdt_seg_selector;

  gate->_reserved = 0;

  gate->_r_bit_1 = INTERRUPT_GATE_R_BIT_1;
  gate->_r_bit_2 = INTERRUPT_GATE_R_BIT_2;
  gate->_r_bit_3 = INTERRUPT_GATE_R_BIT_3;

  gate->gate_32 = 1;
  gate->present_bit = 1;

  gate->dpl = privilege;

}

void initialize_idt(void) {
  /* 
   * TODO: 
   * Iterate all isr_stub_table,
   * Set all IDT entry with set_interrupt_gate()
   * with following values:
   * Vector: i
   * Handler Address: isr_stub_table[i]
   * Segment: GDT_KERNEL_CODE_SEGMENT_SELECTOR
   * Privilege: 0
   */

   for (int i = 0; i < ISR_STUB_TABLE_LIMIT; i++){
    set_interrupt_gate(i, isr_stub_table[i], GDT_KERNEL_CODE_SEGMENT_SELECTOR, 0);
    
   }
   set_interrupt_gate(0x30, isr_stub_table[0x30], GDT_KERNEL_CODE_SEGMENT_SELECTOR, 0x3);
  __asm__ volatile("lidt %0" : : "m"(_idt_idtr));
  __asm__ volatile("sti");
}