// 4MB OpenXenium (CPLD k) support for the XeniumOS 2.3.5 binary.
// Port of ../xeniumos-bindings (flash_map / xenium_hw / config) to code that is
// injected at 0x80268680, behind the HTML of A:\FlashForm.asp.
//
// Differences from the reconstructed source, on purpose:
//  - standard 4-cycle byte program and one erase command per sector, as in
//    PrometheOS, instead of unlock bypass / queued sector erase;
//  - the 4MB chip is recognised by JEDEC ID, not CFI size: CFI size cannot tell
//    top boot from bottom boot, and the settings need the top boot sectors;
//  - slots 5-12 are "used" when a launch item points at them, so there are no
//    new FlashBankNUsed settings that could get out of sync;
//  - erase and program polls time out instead of hanging.
typedef unsigned char u8;
typedef unsigned int u32;

#define acquire  ((void (*)(u32))0x8001EF02)        // take bank lock + select bank
#define release  ((void (*)(void))0x8001ED5E)
#define select_  ((void (*)(u32, u32))0x8001ED79)
#define set_bit7 ((void (*)(u32))0x8001ED2A)
#define reboot   ((void (*)(u32))0x8001CED3)
#define SECTOR_KB ((const u32 *)0x80129170)         // [bank][35], 29LV160T layout
#define USED14   ((volatile u32 *)0x80164264)       // FlashBank1Used..4Used
#define STATE    (*(volatile u8 *)0x80209F89)       // zeroed padding after the 0xEF shadow

enum { UNPROBED, LEGACY, K_2MB, K_4MB };

struct vbank { char name[0x100]; int type; char path[0x100]; u32 bank; u32 led; };
#define VBANK ((struct vbank *)0x80163204)
#define ITEMS 12
#define ITEM(i) VBANK[(i) < 8 ? (i) : (i) + 1572]       // items.S

// Flash accesses go through these two so that every one is a single byte cycle.
__attribute__((noinline, regparm(1))) static u32 rd(u32 a) {
    __asm__ volatile("movzbl -0x1000000(%0), %0" : "+a"(a)); return a;
}
__attribute__((noinline, regparm(2))) static void wr(u32 a, u32 v) {
    __asm__ volatile("movb %b1, -0x1000000(%0)" : : "a"(a), "d"(v) : "memory");
}
static void unlock(u32 cmd) { wr(0xAAAA, 0xAA); wr(0x5555, 0x55); wr(0xAAAA, cmd); }
static inline u32 in_ef(void) { u8 v; __asm__ volatile("inb $0xEF, %0" : "=a"(v)); return v; }
static inline void out_ef(u8 v) { __asm__ volatile("outb %0, $0xEF" : : "a"(v)); }
static u32 read_ef(void) {                          // the first read can miss (0xFF)
    u32 v, i = 4;
    do v = in_ef(); while (v == 0xFF && --i);
    return v;
}

// Must be called without the bank lock.
static u32 probe(void) {
    if (STATE != UNPROBED) return STATE;
    u32 s = LEGACY;
    acquire(1);                                     // writes 0xEF with bit 7 = 0
    // CPLD k: bit 7 reads back 0, bit 6 reads 1. Older CPLDs: 1 and 0.
    if ((read_ef() & 0xCF) == 0x41) {
        __asm__ volatile("cli");
        unlock(0x90);
        u32 id = rd(0) << 8 | rd(2);
        wr(0, 0xF0);
        __asm__ volatile("sti");
        s = id == 0xC2A7 || id == 0x01F6 || id == 0x04F6 || id == 0x20CA ? K_4MB : K_2MB;
    }
    STATE = s;
    release();
    return s;
}

// On CPLD k, check that the bank write arrived. Bank lock held.
static int bank_ok(u32 bank) {
    if (STATE < K_2MB) return 1;
    for (u32 i = 0; i < 4; ++i) {
        if ((read_ef() & 0x8F) == bank) return 1;
        select_(bank, 0);
    }
    return 0;
}

static const u8 C1[12] = {3, 4, 5, 6, 0x83, 0x84, 0x85, 0x86, 0x8D, 0x8E, 0x81, 0x8A};
static const u8 C2[6] = {7, 8, 0x87, 0x88, 0x82, 0x8F};
static const u8 C4[3] = {9, 0x89, 0x8C};

// Bit mask of the user slots that a bank code covers; 0 = not a user bank.
static u32 slots_of(u32 code) {
    u32 i;
    for (i = 0; i < 12; ++i) if (C1[i] == code) return 1u << i;
    for (i = 0; i < 6; ++i) if (C2[i] == code) return 3u << 2 * i;
    for (i = 0; i < 3; ++i) if (C4[i] == code) return 15u << 4 * i;
    return 0;
}

// Slots covered by `code` if this board can select it, else 0.
u32 user_bank(u32 code) {
    if (code > 9 && probe() != K_4MB) return 0;
    return slots_of(code);
}

// AutoFit: first free bank code for a BIOS of `size` bytes, 0 = none.
u32 autofit(u32 size) {
    u32 used = 0, i, n;
    const u8 *c;
    for (i = 0; i < 4; ++i) if (USED14[i]) used |= 1u << i;
    for (i = 0; i < ITEMS; ++i) if (ITEM(i).type == 2) used |= slots_of(ITEM(i).bank) & 0xFF0;
    if (size == 0x40000) c = C1, n = 12;
    else if (size == 0x80000) c = C2, n = 6;
    else if (size == 0x100000) c = C4, n = 3;
    else return 0;
    for (i = 0; i < n; ++i) {
        u32 m = user_bank(c[i]);
        if (m && !(m & used)) return c[i];
    }
    return 0;
}

// config.ini line "VirtualBank<n>.<field>" for items 8-11. 0 = not one of them.
// A file from an 8-item version has no such lines: then items 8-11 become empty.
#define strncpy_ ((char *(*)(char *, const char *, u32))0x80108D70)
#define atoi_    ((int (*)(const char *))0x80108F1C)
extern void clear_extra(void);
__attribute__((section(".items"))) static int is_item(const char *p) {
    const char *k = (const char *)0x80121C00;           // "VirtualBank0.Name"
    for (u32 i = 0; i < 11; ++i) if (p[i] != k[i]) return 0;
    return 1;
}
__attribute__((section(".items"))) int parse_item(const char *key, const char *val, const char *end) {
    u32 n = 0;
    if (!is_item(key)) return 0;
    for (key += 11; (u8)(*key - '0') < 10; ++key) n = n * 10 + *key - '0';
    if (key[0] != '.') return 0;
    if (n == 0 && key[1] == 'N') {
        for (; val < end; ++val) if (is_item(val) && val[11] == '8') return 0;
        clear_extra();
    }
    if (n < 8 || n >= ITEMS) return 0;
    struct vbank *v = &ITEM(n);
    switch (key[1]) {
    case 'N': strncpy_(v->name, val, 0xFF); v->name[0xFF] = 0; break;
    case 'P': strncpy_(v->path, val, 0xFF); v->path[0xFF] = 0; break;
    case 'T': v->type = atoi_(val); break;
    case 'B': v->bank = atoi_(val); break;
    case 'L': v->led = atoi_(val); break;
    }
    return 1;
}

// Before a picture is loaded. The default background has the "4MB" badge; on any
// other board, replace those JPEG blocks in A:\\background.jpg (in RAM) by the ones
// without it. The list is behind the picture, see make_background.py.
__attribute__((section(".items"))) void pick_background(const char *path) {
    u8 *bg = (u8 *)0x80236000;
    const u8 *p = bg + BG_LIST;
    if (*(const u32 *)path != 0x625C3A41 || probe() == K_4MB) return;   // "A:\\b"
    for (u32 at; (at = *(const unsigned short *)p) != 0;) {
        u32 size = ((const unsigned short *)p)[1], n = ((const unsigned short *)p)[2], i;
        p += 6;
        for (i = 0; i < size; ++i) bg[at + i] = i < n ? *p++ : 0xFF;
    }
}

// After addVirtualBank flashed `bank`: set FlashBank1Used..4Used.
void mark_used(u32 bank) {
    u32 m = slots_of(bank);
    for (u32 i = 0; i < 4; ++i) if (m >> i & 1) USED14[i] = 1;
}

// Launch a flash item. Returns only if the bank cannot be selected.
void launch_flash(u32 bank) {
    u32 s = probe();
    if (bank >= 0x10 && !user_bank(bank)) return;
    acquire(bank);
    if (!bank_ok(bank)) { select_(1, 0); release(); return; }
    // Stock sets bit 7 here. With a 4MB chip that selects the other 2MB half.
    if (s != K_4MB) set_bit7(1);
    reboot(0);
}

// Offset inside the 2MB half and size of each bank code's window, in 256K units.
static const u8 WIN[16] = {0, 0x61, 0x42, 0x01, 0x11, 0x21, 0x31, 0x02, 0x22, 0x04, 0x71,
                           0, 0x44, 0x41, 0x51, 0x62};

// Replaces 0x8001CF1C. 0 = ok, -1 erase/program failed, -2 bank write missed,
// -4 does not fit the window, -5 bank not available on this board.
int flash_write(u32 sector, const u8 *buf, u32 len, void *progress, u32 bank, u32 restore) {
    u32 four = probe() == K_4MB, w, size, base, start = 0, a, i, t;
    int r = -1;
    (void)progress;                                 // NULL in every caller
    bank &= 0xFF;
    if (bank > 10 && !user_bank(bank)) return -5;
    w = WIN[bank & 15];
    size = (w & 15) << 18;
    base = (w >> 4) << 18;
    for (i = 0; i < sector; ++i) start += SECTOR_KB[bank * 35 + i] << 10;
    if (start > size || len > size - start) return -4;

    acquire(bank);
    __asm__ volatile("cli");                        // as the original
    if (!bank_ok(bank)) { r = -2; goto out; }
    for (a = start; a < start + len;) {
        u32 p = base + a, ss = 0x10000;
        if (p >= 0x1F0000 && bank < 0x80)           // boot sectors: standard half only
            ss = four ? 0x2000 : p < 0x1F8000 ? 0x8000 : p < 0x1FC000 ? 0x2000 : 0x4000;
        unlock(0x80);
        wr(0xAAAA, 0xAA); wr(0x5555, 0x55); wr(a, 0x30);
        for (t = 40000000; rd(a) != 0xFF;) if (!--t) goto out;
        for (i = 0; i < ss; ++i) if (rd(a + i) != 0xFF) goto out;
        a += ss;
    }
    for (i = 0; i < len; ++i) {
        if (buf[i] == 0xFF) continue;
        unlock(0xA0);
        wr(start + i, buf[i]);
        for (t = 1000000; rd(start + i) != buf[i];) if (!--t) goto out;
    }
    r = 0;
out:
    wr(0, 0xF0);
    __asm__ volatile("sti");
    select_(restore, 0);
    release();
    return r;
}
