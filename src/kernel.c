#include <stdint.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"

extern void load_gdt(struct GDTR* gdtr);

void kernel_setup(void) {
  uint32_t a;
  uint32_t volatile b = 0x0000BABE;
  __asm__("mov $0xCAFE0000, %0" : "=r"(a));

  init_gdt();
  load_gdt(&_gdt_gdtr);

  while (1) b += 1;
}