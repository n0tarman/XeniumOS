/* Faster drawing. Nothing here changes what is drawn. */
    .intel_syntax noprefix
    .section .text, "ax"
    .globl fb_wc, u_flip, u_load, u_fade
/* The loader leaves 0xF0000000 (screen memory) uncached: one bus cycle per
   pixel. Make it write-combining, as the Xbox kernel does, with the last MTRR
   pair (unused). Standard sequence: caches off, flush, MTRRs off, set, on. */
fb_wc:
    pushf
    cli
    mov ebx, cr0
    mov eax, ebx
    or eax, 0x40000000
    and eax, 0xDFFFFFFF
    mov cr0, eax
    wbinvd
    mov ecx, 0x2FF
    rdmsr
    push eax
    and ah, 0xF7
    wrmsr
    mov ecx, 0x20E
    xor edx, edx
    mov eax, 0xF0000001         /* base, type 1 = WC */
    wrmsr
    inc ecx
    mov dl, 0xF
    mov eax, 0xFC000800         /* 64MB, valid */
    wrmsr
    wbinvd
    mov eax, cr3
    mov cr3, eax
    mov ecx, 0x2FF
    xor edx, edx
    pop eax
    wrmsr
    mov cr0, ebx
    popf
    ret
/* Instead of SDL_LowerBlit(shadow, rect, screen, rect) in SDL_Flip. Both are
   640x480x32 and differ only in the unused top byte: plain copy. */
u_flip:
    push esi
    push edi
    mov esi, [esp+12]
    mov edi, [esp+20]
    mov esi, [esi+20]
    mov edi, [edi+20]
    mov ecx, 640*480
    cld
    rep movsd
    xor eax, eax
    pop edi
    pop esi
    ret
/* Instead of IMG_Load(path) in uiImage::Load: convert the 24-bit picture to
   the screen format once, not on every frame. */
u_load:
    push esi
    push [esp+8]
    call 0x80037C01             /* IMG_Load */
    pop ecx
    mov esi, eax
    test eax, eax
    jz 1f
    test dword ptr [eax], 0x11000  /* colour key or alpha: leave alone */
    jnz 1f
    push eax
    call 0x80033DC5             /* SDL_DisplayFormat */
    pop ecx
    test eax, eax
    jz 1f
    xchg esi, eax
    push eax
    call 0x80032189             /* SDL_FreeSurface */
    pop ecx
1:  mov eax, esi
    pop esi
    ret
/* 0x80086258 in uiText drawing, edi = text surface, eax = its size in bytes,
   [esi-14h] = alpha 0..1: scale the alpha of each pixel. Was three FPU
   operations and two calls per pixel, even for alpha 1. */
u_fade:
    pop ecx                     /* SDL_LockSurface argument */
    push 256
    fild dword ptr [esp]
    fmul dword ptr [esi-0x14]
    fistp dword ptr [esp]
    pop edx
    cmp edx, 256
    jge 2f
    mov ecx, eax
    shr ecx, 2
    jz 2f
    mov ebx, [edi+20]
1:  movzx eax, byte ptr [ebx+3]
    imul eax, edx
    mov [ebx+3], ah
    add ebx, 4
    dec ecx
    jnz 1b
2:  jmp 0x80086295
