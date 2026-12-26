/* Artificial address for an original static link experiment, not a console
   memory map or runnable OS image. No C startup or platform libraries. */
ENTRY(bx_probe_entry)
PHDRS {
  probe PT_LOAD FLAGS(5);
}
SECTIONS {
  . = 0x10000;
  .text : { *(.text .text.*) } :probe
  .rodata : { *(.rodata .rodata.* .sdata2 .sdata2.*) } :probe
  .data : { *(.data .data.* .sdata .sdata.* .got .got.* .toc .toc.*) } :probe
  .bss : { *(.bss .bss.* .sbss .sbss.* COMMON) } :probe
  ASSERT(SIZEOF(.data) == 0, "unexpected writable data")
  ASSERT(SIZEOF(.bss) == 0, "unexpected static storage")
  /DISCARD/ : { *(.comment .note.GNU-stack) }
}
