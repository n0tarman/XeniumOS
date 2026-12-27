/* 12 launch items instead of 8. Items 0-7 stay in the original array. Items
   8-11 live in the unused end of the last .bss page (0x8022D414), which is
   1572 items further on, so an index or a pointer only has to be moved by that
   much and the original code works on them unchanged. */
    .intel_syntax noprefix
    .globl x_esi, x_eax, x_launch, x_reset, s_next, s_slot, w_next, s_parse
    .set SKIP, 1572
    .set ITEM, 0x20C
    .set END8, 0x80163304 + 8 * ITEM              /* &item[8].type */
    .set END12, END8 + (SKIP + 4) * ITEM
    .section .items, "ax"
/* Index in esi / eax: above 11 means 11 (the original: above 7 means 7). */
x_esi:
    xchg eax, esi
    call x_eax
    xchg eax, esi
    ret
x_eax:
    cmp eax, 11
    jbe 1f
    push 11
    pop eax
1:  cmp eax, 8
    jb 1f
    add eax, SKIP
1:  ret
/* 0x80002351, launchVirtualBank, index in ecx: above 11 does nothing. */
x_launch:
    cmp ecx, 12
    jae 1f
    xchg eax, ecx
    call x_eax
    xchg eax, ecx
    ret
1:  pop eax
    jmp 0x800023B3
/* 0x8000051C, reset to defaults, eax = 0, ecx = count for rep stos. */
x_reset:
    call clear_extra
    mov edi, 0x801631E0
    ret
    .globl clear_extra
clear_extra:
    push 0
    pop dword ptr [END8 + (SKIP + 0) * ITEM]
    push 0
    pop dword ptr [END8 + (SKIP + 1) * ITEM]
    push 0
    pop dword ptr [END8 + (SKIP + 2) * ITEM]
    push 0
    pop dword ptr [END8 + (SKIP + 3) * ITEM]
    ret
/* eax = &item.type: step from item 7 to item 8. "Less" = there is an item. */
nextp:
    cmp eax, END8
    jl 1f
    jne 2f
    add eax, SKIP * ITEM
2:  cmp eax, END12
1:  ret
/* 0x800026DC, addVirtualBank looks for an empty item. */
s_next:
    call nextp
    jl 0x800026D0
    jmp 0x800026E3
/* 0x8000280C, its index -> item offset. */
s_slot:
    mov esi, [ebp-0xC]
    call x_esi
    imul esi, esi, ITEM
    jmp 0x80002815
/* 0x80001970, end of the loop that writes the items to config.ini. */
w_next:
    mov eax, [ebp-8]
    call nextp
    mov [ebp-8], eax
    jl 0x8000183D
    jmp 0x8000197D
/* 0x80000AB1, config.ini line: ebp = key, ebx = value, [esp+14h] = end of text. */
s_parse:
    mov eax, [esp+0x14]
    push eax
    push ebx
    push ebp
    call parse_item
    add esp, 12
    test eax, eax
    jnz 0x80001428
    push 0x12
    pop eax
    mov edi, 0x80121C00
    jmp 0x80000AB9
