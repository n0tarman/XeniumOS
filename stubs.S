/* Entry from the loader, and the glue between original code and patch4mb.c. */
    .intel_syntax noprefix
    .section .text.start, "ax"
    .globl install, s_add_check, s_add_done, s_autofit, s_launch, s_flashbank
/* Runs once, at the end of the 2.3.5 boot patches (paging on, WP off).
   Table: u32 address, u8 count, bytes; address 0 ends it. */
install:
    pusha
    cld
    mov esi, offset patch_table
1:  lodsd
    test eax, eax
    jz 2f
    xchg edi, eax
    xor ecx, ecx
    mov cl, [esi]
    inc esi
    rep movsb
    jmp 1b
2:  call bg_rw
#ifndef NO_UI
    call fb_wc
#endif
#ifdef FTP
    /* ftp.c: flash 0x1F8000, copied to RAM 0x1D5000 by the loader. Dwords:
       magic, dword count, sum, then address, byte count, data...; 0 ends it.
       If it is not there, the original FTP server stays. */
    mov ebp, cr3                /* that RAM is no longer mapped: map its 4 pages for now */
    mov ebp, [ebp]
    and ebp, 0xFFFFF000
    add ebp, 0x1D5 * 4
    push dword ptr [ebp]
    push dword ptr [ebp+4]
    push dword ptr [ebp+8]
    push dword ptr [ebp+12]
    mov esi, 0x1D5000
    lea eax, [esi+1]
    xor ecx, ecx
6:  mov [ebp+ecx*4], eax
    add eax, 0x1000
    inc ecx
    cmp ecx, 4
    jb 6b
    mov eax, cr3
    mov cr3, eax
    lodsd
    cmp eax, 0x33505446
    jne 5f
    lodsd
    cmp eax, 0xFFD
    ja 5f
    xchg ecx, eax
    lodsd
    xchg edx, eax
    push esi
3:  lodsd
    sub edx, eax
    loop 3b
    pop esi
    test edx, edx
    jnz 5f
4:  lodsd
    xchg edi, eax
    test edi, edi
    jz 5f
    lodsd
    xchg ecx, eax
    rep movsb
    jmp 4b
5:  pop dword ptr [ebp+12]
    pop dword ptr [ebp+8]
    pop dword ptr [ebp+4]
    pop dword ptr [ebp]
    mov eax, cr3
    mov cr3, eax
#endif
    popa
    jmp 0x101E45

/* The pages of A:\background.jpg (0x80236000-0x8023BFFF) are read-only: make them
   writable for pick_background. The page tables are identity mapped. */
bg_rw:
    mov eax, cr3
    mov edx, [eax+0x800]
    and edx, 0xFFFFF000
    push 6
    pop ecx
1:  or byte ptr [edx+0x236*4+ecx*4-4], 2
    loop 1b
    mov cr3, eax
    ret
/* 0x80085657, uiImage::Load: IMG_Load(path). */
s_image:
    push [esp+4]
    call pick_background
    pop ecx
#ifndef NO_UI
    jmp u_load
#else
    jmp 0x80037C01
#endif

/* 0x800026F0, flags from cmp type, 2: refuse a bad bank before erasing. */
s_add_check:
    jne 0x8000280C
    push [ebp+0x14]
    call user_bank
    pop ecx
    test eax, eax
    jz 0x800026E3
    jmp 0x800026F6
/* 0x800027BB, after flash_write (6 args still on the stack). */
s_add_done:
    mov edi, eax
    push [ebp-8]
    call 0x80108C29            /* free */
    add esp, 0x1C
    test edi, edi
    jnz 0x800026E3             /* write failed: do not add the item */
    push [ebp+0x14]
    call mark_used
    pop ecx
    jmp 0x8000280C
/* 0x80002429, esi = file size. */
s_autofit:
    push esi
    call autofit
    pop ecx
    mov [ebp-4], eax
    jmp 0x800024EE
/* 0x80002382, ecx = item offset. */
s_launch:
    movzx eax, byte ptr [ecx+0x80163408]
    push eax
    call launch_flash
    pop ecx
    jmp 0x800023B3
/* 0x80002339, after flash_write in FlashBank: return the real result. */
s_flashbank:
    mov edi, eax
    push [ebp-4]
    call 0x80108C29
    add esp, 0x1C
    test edi, edi
    sete al
    jmp 0x80002346

    .macro HOOK at, to
    .long \at
    .byte 5, 0xE9
    .long \to - (\at + 5)
    .endm
    .macro HCALL at, to
    .long \at
    .byte 5, 0xE8
    .long \to - (\at + 5)
    .endm
    .section .patch, "a"
patch_table:
    HOOK 0x800026F0, s_add_check
    HOOK 0x800027BB, s_add_done
    HOOK 0x80002429, s_autofit
    HOOK 0x80002382, s_launch
    HOOK 0x80002339, s_flashbank
    HOOK 0x8001CF1C, flash_write
    HCALL 0x80085657, s_image
    .long 0x8001EDB8; .byte 1, 0x8F   /* bank select: and cl,0Fh -> and cl,8Fh */
    .long 0x80000000; .byte 1, 0xC3   /* wipe bootloader + recovery -> ret */
    .long 0x8000022C; .byte 1, 0xC3   /* chip erase if flash ID != 01C4 -> ret */
    /* testbindings.lua (plain text in RAM by now). The unused FindFile()
       becomes LoadBootSkin(), the rest of it a comment: 2.3.5 always starts
       with the default skin; load the saved one again, unless the left stick
       is held in. SDL_PumpEvents leaves the button events for quick boot. */
    .long 0x8023c0f7; .byte 8f - 7f
7:
    .ascii "function LoadBootSkin()\n"
    .ascii "LoadDefaultSkin();\n"
    .ascii "local s = CONFIG.SkinName;\n"
    .ascii "if s == \"?\" or s == \"\" then return; end\n"
    .ascii "WaitForUSB();\n"
8:  .long 0x8023c173; .byte 8f - 7f
7:
    .ascii "for i=1,10 do\n"
    .ascii "SDL_PumpEvents();\n"
    .ascii "if CheckForKeyCombo() == true then return; end\n"
    .ascii "LuaSleep(50);\n"
    .ascii "end\n"
    .ascii "if pcall(LoadSkin, s) ~= true then LoadDefaultSkin(); end\n"
    .ascii "end\n"
    .ascii "--[["
8:  .long 0x8023c30f; .byte 2; .ascii "]]"
    .long 0x8023c662; .byte 18; .ascii "LoadBootSkin();   "
    /* version shown on the LCD, in both countdowns and in the welcome message */
    .long 0x8023c7c4; .byte 5; .ascii "3.0.0"
    .long 0x8023cb5a; .byte 5; .ascii "3.0.0"
    .long 0x8023d06d; .byte 5; .ascii "3.0.0"
    .long 0x8023d1f5; .byte 5; .ascii "3.0.0"
    /* welcome message at a normal boot: 3 s -> 0.5 s */
    .long 0x8023d251; .byte 4; .ascii "500 "
    /* VirtualBanks.lua, new launch item: no "Hard Disk" button (it only said "disabled") */
    .long 0x802632f7; .byte 13; .ascii "             "
    HCALL 0x8005F1EA, s_ident             /* ide.S */
    /* 12 launch items, see items.S */
    .long 0x8000223E; .byte 9, 0x57, 0xE8; .long x_esi - 0x80002244; .byte 0x90, 0x90, 0x90        /* get */
    .long 0x80002899; .byte 11, 0x57, 0x8B, 0xF9, 0xE8; .long x_esi - 0x800028A1; .byte 0x90, 0x90, 0x90   /* rename */
    .long 0x800028D9; .byte 8, 0xE8; .long x_eax - 0x800028DE; .byte 0x90, 0x90, 0x90              /* remove */
    HCALL 0x80002351, x_launch
    HCALL 0x8000051C, x_reset
    HOOK 0x800026DC, s_next
    HOOK 0x8000280C, s_slot
    HOOK 0x80001970, w_next
    HOOK 0x80000AB1, s_parse
    .long 0x800B6680; .byte 1, 12                         /* web: launch list */
    .long 0x8026739D; .byte 1, 12                         /* web: remove list */
    .long 0x802621CF; .byte 12; .ascii "for i=0,11do"     /* VirtualBanks.lua */
    .long 0x802624FE; .byte 14; .ascii "(numitems<12) "
    .long 0x8026542E; .byte 12; .ascii "for i=0,11do"     /* InstallersMenu.lua */
#ifndef NO_UI
    HCALL 0x80034D39, u_flip
    HCALL 0x80034CFE, u_flip
    HOOK 0x80086258, u_fade
    /* Menu.lua, d-pad held: first repeat after 175 ms as before, then every 75. */
    .long 0x802443f6; .byte 22; .ascii "last = curtick - 100; "
#endif
#ifdef BENCH
    .long 0x8023c240; .byte 8f - 7f
7:  .ascii "]]function Bench(m)local t=SDL_GetTicks();for i=1,20 do m:FadeOut()end _G.BR=\"BENCHRES=\"..(SDL_GetTicks()-t)..\"=END\";end--[["
8:  .long 0x8023d287; .byte 24; .ascii "Bench(mainMenu);        "
#endif
#ifdef LBA
    /* lba.S */
    HCALL 0x8005F26E, s_lba48
    .long 0x8005F273; .byte 1, 0x90
    HCALL 0x80056B93, s_mount
    .long 0x80056B98; .byte 2, 0x90, 0x90
    HCALL 0x80056BDE, s_clust
    .long 0x80056BE7; .byte 1, 0xF0              /* FATX16 below 0xFFF0 entries, as on the Xbox */
    .long 0x80056C1F; .byte 2, 0x3B, 0xDA        /* cmp ebx, edx: same rule for the type */
    .long 0x80056C24; .byte 1, 0x73              /* jae */
    HCALL 0x80054890, s_fmt1
    .long 0x80054895; .byte 3, 0x90, 0x90, 0x90
    HCALL 0x80054912, s_fmt2
    .long 0x80054917; .byte 5, 0x90, 0x90, 0x90, 0x90, 0x90
    HCALL 0x800549C1, s_fmt3
    .long 0x800549C6; .byte 5, 0x8B, 0xF8, 0x5B, 0xEB, 0x0A  /* mov edi, eax; pop ebx; jmp 0x800549D5 */
    HOOK 0x80059BD8, s_parts
#endif
    .long 0
