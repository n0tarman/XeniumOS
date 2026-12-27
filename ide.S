/* No 5 s wait per drive letter (D, Q-W) when there is no second IDE device. */
    .intel_syntax noprefix
    .globl s_ident
    .set STAMP, 0x8022D280                /* unused end of .bss: time of the last timeout */
    .set TICKS, 0x800DFD40
    .section .items, "ax"
/* 0x8005F1EA, IDENTIFY (PACKET) DEVICE was just sent: wait for the interrupt.
   edi = drive, esi = channel, [esp+4] = timeout; replaces the call to 0x8005EF06. */
s_ident:
    cmp dword ptr [edi+0x2C], 0           /* master: as before */
    je 0x8005EF06
    /* A device that took the command shows BSY, DRQ or ERR until its data is
       read. Alternate status, because reading 1F7h would clear the interrupt. */
    mov edx, [edi+8]
    add edx, 0x206
    mov ecx, 20000                        /* some 10-20 ms */
#ifndef T_NOPOLL
1:  in al, dx
    test al, 0x89
    jnz 2f
    dec ecx
    jnz 1b
    jmp 0x8005EF1C                        /* nobody there: timeout error */
#endif
    /* Looks busy, but timed out less than 3 s ago: do not wait again. */
2:  mov ecx, [STAMP]
    jecxz 3f
    call TICKS
    sub eax, [STAMP]
    cmp eax, 3000
    jb 0x8005EF1C
3:  push [esp+4]
    push [esi*4+0x8021E5A4]
    call 0x800E01B0
    pop ecx
    pop ecx
    test eax, eax
    jz 0x8005EF24                         /* interrupt: return the status */
    call TICKS
    or al, 1
    mov [STAMP], eax
    jmp 0x8005EF1C
