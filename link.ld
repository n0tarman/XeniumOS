SECTIONS {
  . = 0x80268680;
  .all : { *(.text.start) *(.text*) *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  ASSERT(. <= 0x80268FF0, "patch does not fit in the FlashForm.asp page")
  /* unused end of the default.asp page, behind the 2.3.5 web code */
  . = 0x80267500;
  .two : { *(.items) *(.patch) }
  ASSERT(. <= 0x80267FF0, "patch does not fit in the default.asp page")
  /DISCARD/ : { *(.note*) *(.comment) *(.eh_frame*) }
}
