/* Space of the original FTP server, which nothing else uses. Kept: listener
   start/stop and the connection list (0x8008356D-0x8008360F, 0x800849CC-0x80084A5B). */
SECTIONS {
  .a 0x80083610 : SUBALIGN(1) { *(.text.ftp_session) *(.text.list) *(.text.entry) }
  ASSERT(. <= 0x800849CC, "ftp: code 1 too big")
  .b 0x80084A5C : SUBALIGN(1) { *(.text*) }
  ASSERT(. <= 0x800854C3, "ftp: code 2 too big")
  .c 0x8013DE30 : SUBALIGN(4) { *(.rodata*) }
  ASSERT(. <= 0x8013F0A0, "ftp: text too big")
  /DISCARD/ : { *(.note*) *(.comment) *(.eh_frame*) }
  .bad : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.bad) == 0, "ftp: no writable data allowed")
}
