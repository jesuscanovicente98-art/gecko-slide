/* everything in RAM; the entry point is the first instruction. 0x20007000 upwards belongs to the result. */
ENTRY(entry)
MEMORY { RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 0x7000 }
SECTIONS {
  .text : { KEEP(*(.entry)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } > RAM
  .bss (NOLOAD) : { __bss_start__ = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end__ = .; } > RAM
  __stack_top = ORIGIN(RAM) + LENGTH(RAM);
  ASSERT(__bss_end__ < __stack_top - 1024, "no room for the stack")
}
