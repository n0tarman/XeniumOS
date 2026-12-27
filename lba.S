/* Large hard drives (LBA=1): FATX cluster size, partition table, LBA48 boundary. */
    .intel_syntax noprefix
    .globl s_lba48, s_mount, s_clust, s_fmt1, s_fmt2, s_fmt3, s_parts
    .set SECTOR, 0x8005753A               /* ecx = drive, edx = sector, push 0: eax = data */
    .set FAIL, 0x800555AB                 /* throws error ecx */
    .set F_START, 0xEE8AB0
    .section .items, "ax"

/* 0x8005F26E: LBA48 as soon as the transfer needs sector 0x0FFFFFFF or later
   (was: only when it starts after it). edi = sector, [ebp+8] = count; "ja" follows. */
s_lba48:
    mov ecx, [ebp+8]
    add ecx, edi
    jc 1f
    cmp ecx, 0x0FFFFFFF
    ret
1:  or ecx, 1                             /* CF = 0, ZF = 0: above */
    ret

/* 0x80056B93, mount FATX, esi = volume: sectors per cluster from the superblock (was: 32) */
s_mount:
    mov ecx, [esi]
    mov edx, [esi+0x4C]
    push 0
    call SECTOR
    cmp dword ptr [eax], 0x58544146
    mov ecx, [eax+8]
    je 1f
    push 32                               /* G without a superblock, accepted by 0x800596C8 */
    pop ecx
1:  lea eax, [ecx-2]
    cmp eax, 254                          /* 2-256, power of 2 */
    ja 2f
    lea eax, [ecx-1]
    test eax, ecx
    jnz 2f
    mov [esi+0x20], ecx
    mov eax, [esi]
    ret
2:  push -8
    pop ecx
    jmp FAIL

/* 0x80056BDE: ebx = FAT entries. ecx = sectors, [ebp-4] = cluster shift.
   The Xbox counts one reserved entry, XeniumOS did not. */
s_clust:
    push ecx
    mov ebx, ecx
    mov ecx, [ebp-4]
    shr ebx, cl
    inc ebx
    pop ecx
    ret

/* Format: ecx = cluster shift for eax sectors. 16K up to 256 GB, 32K up to
   512 GB, 64K up to 1 TB, then 128K, as PrometheOS and XBPartitioner do. */
shift:
    push 5
    pop ecx
    cmp eax, 0x20000000
    jbe 1f
    inc ecx
    cmp eax, 0x40000000
    jbe 1f
    inc ecx
    cmp eax, 0x80000000
    jbe 1f
    inc ecx
1:  ret
spc:                                      /* eax = sectors per cluster, from [ebp-20h] */
    mov eax, [ebp-0x20]
    call shift
    xor eax, eax
    inc eax
    shl eax, cl
    ret

/* 0x80054890: eax = sectors -> FAT entries, CF = FATX16 */
s_fmt1:
    call shift
    shr eax, cl
    inc eax
    cmp eax, 0xFFF0
    ret
/* 0x80054912: superblock, sectors per cluster */
s_fmt2:
    call spc
    mov [ebp-0x240], eax
    ret
/* 0x800549C1: fill the buffer with FF, eax = sectors in the root directory */
s_fmt3:
    mov ecx, 0x80
    or eax, -1
    lea edi, [ebp-0x248]
    rep stosd
    jmp spc

/* 0x80059BD8, drive esi: F and G. With a partition table ("****PARTINFO****" in
   sector 0) they are entries 5 and 6, and exist only if in use, behind E, and
   inside the drive. Without one: as before. */
s_parts:
    mov ecx, esi
    xor edx, edx
    push edx
    call SECTOR
    mov ecx, 0x2A2A2A2A
    cmp [eax], ecx
    jne 1f
    cmp dword ptr [eax+4], 0x54524150     /* PART */
    jne 1f
    cmp dword ptr [eax+8], 0x4F464E49     /* INFO */
    jne 1f
    cmp [eax+12], ecx
    je 2f
1:  mov eax, 0x0FFFFFFF
    jmp 0x80059BDD
2:  add eax, 0x30 + 5*32 + 16             /* flags, start, size, high words */
    push [eax+32+12]
    push [eax+32+8]
    push [eax+32+4]
    push [eax+32]
    push [eax+12]
    push [eax+8]
    push [eax+4]
    push [eax]
    xor edi, edi                          /* 0 = F, 1 = G */
3:  pop eax                               /* flags */
    pop edx                               /* start */
    pop ecx                               /* size */
    pop ebx                               /* high words: over 2 TB */
    test eax, eax
    jns 5f
    test ebx, ebx
    jnz 5f
    cmp edx, F_START
    jb 5f
    cmp ecx, 0x1000
    jb 5f
    mov eax, edx
    add eax, ecx
    jc 5f
    cmp eax, [esi+0x30]
    ja 5f
    push ecx
    push edx
    push 16
    call 0x80108C17                       /* malloc */
    pop ecx
    mov ebx, eax
    pop edx
    pop ecx
    and dword ptr [ebx], 0
    mov dword ptr [ebx+4], 0x0E
    mov [ebx+8], edx
    mov [ebx+12], ecx
    cmp ecx, 0x1FFE80
    jb 4f
    mov byte ptr [ebx+4], 0x0C
4:  lea eax, [edi+0x46]                   /* F, G; second drive: S, T */
    cmp dword ptr [esi+4], 0
    je 6f
    add eax, 0x53 - 0x46
6:  push 0
    push eax
    mov eax, esi
    call 0x8005613B
5:  inc edi
    cmp edi, 2
    jb 3b
    jmp 0x80059CD7
