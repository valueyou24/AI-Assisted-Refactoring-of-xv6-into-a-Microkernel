ENTRY(service_main)
PHDRS {
  text PT_LOAD FLAGS(5);
  data PT_LOAD FLAGS(6);
}
SECTIONS {
  . = 0;
  .text : { *(.text .text.*) *(.rodata .rodata.* .srodata .srodata.*) } :text
  . = ALIGN(4096);
  /* The file-backed part of RW is the bounded checkpoint region. */
  .state : {
    *(.data .data.* .sdata .sdata.* .got .got.*)
    *(.bss .bss.* .sbss .sbss.* COMMON)
    BYTE(0)
    . = ALIGN(8);
  } :data
  .scratch (NOLOAD) : { *(.scratch) } :data
  /DISCARD/ : { *(.eh_frame*) *(.comment) }
}
