/* FTP server, ported from PrometheOS (Team Resurgent, ftpServer.cpp, GPL) to
   the RTIP-32 sockets and Win32 file calls inside XeniumOS. Optional: FTP=1.
   RTIP's listener and the on/off switch are still the original ones; they call
   ftp_session() in a new thread for every connection. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef unsigned long long u64;
#define CD(a, r, ...) ((r (*)(__VA_ARGS__))(a))
#define WIN(a, r, ...) ((r (__attribute__((stdcall)) *)(__VA_ARGS__))(a))
#define k_malloc   CD(0x80108C17, void *, u32)
#define k_free     CD(0x80108C29, void, void *)
#define n_socket   CD(0x800E1840, int, int, int, int)
#define n_setopt   CD(0x800E1B00, int, int, int, int, const void *, int)
#define n_bind     CD(0x800E19D0, int, int, const void *, int)
#define n_connect  CD(0x800E1930, int, int, const void *, int)
#define n_listen   CD(0x800E18C0, int, int, int)
#define n_accept   CD(0x800E1A60, int, int, void *, int *)
#define n_close    CD(0x800E3110, int, int)
#define n_recv     CD(0x800E3170, int, int, void *, int, int)
#define n_send     CD(0x800EA9F0, int, int, const void *, int)
#define n_port     CD(0x800E9750, u8 *, int)             /* socket -> RTIP port */
#define n_canread  CD(0x800EA0A0, int, int, int)         /* socket, seconds */
#define n_canwrite CD(0x800EA160, int, int, int)
#define ReadFile         WIN(0x80102C98, int, u32, void *, u32, u32 *, void *)
#define WriteFile        WIN(0x80102CA0, int, u32, const void *, u32, u32 *, void *)
#define SetFilePointer   WIN(0x80102CA8, u32, u32, u32, u32 *, u32)
#define GetFileSize      WIN(0x80102CC0, u32, u32, u32 *)
#define CreateFileA      WIN(0x80103930, u32, const char *, u32, u32, void *, u32, u32, u32)
#define CloseHandle      WIN(0x80102FE0, int, u32)      /* also closes a find */
#define FindFirstFileA   WIN(0x80103800, u32, const char *, void *)
#define FindNextFileA    WIN(0x801038B0, int, u32, void *)
#define DeleteFileA      WIN(0x80102C50, int, const char *)
#define MoveFileA        WIN(0x80102C58, int, const char *, const char *)
#define CreateDirectoryA WIN(0x80102C68, int, const char *, void *)
#define RemoveDirectoryA WIN(0x80102C70, int, const char *)
#define GetDiskFreeSpaceA WIN(0x80102C80, int, const char *, u32 *, u32 *, u32 *, u32 *)
#define SetEndOfFile     WIN(0x80102CB0, int, u32)
#define ToDosTime        WIN(*(u32 *)0x800FCD80, int, const void *, u16 *, u16 *)
#define DetectDrives     CD(0x80003086, void, void)
#define DRIVES ((const u8 *)0x80164EC4)                  /* from C: on */
#define CFG_USER ((const char *)0x80164280)
#define CFG_PASS ((const char *)0x80164380)
#define CONNS (*(volatile int *)0x80226910)
#define BAD 0xFFFFFFFFu
#define PMAX 250
#define BUF 0x20000

typedef struct { u32 attr, ct[2], at[2], wt[2], szhi, size, res[2]; char name[260], alt[16]; } Find;
typedef struct { u16 fam, port; u32 ip; u32 pad[2]; } Addr;
/* The head belongs to RTIP: switching the server off aborts both sockets. */
typedef struct { void *link[2]; int cmd, data; } Ctx;
typedef struct {
    Ctx *x; int cmd, pasv, logged, rest, user_ok, have_port;
    Addr port;
    char line[512], cwd[PMAX + 6], v[PMAX + 6], p[PMAX + 6], from[PMAX + 6], out[1024];
    Find f;
} S;

static u32 len(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static char *cpy(char *d, const char *s) { while ((*d = *s++)) d++; return d; }
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }

static char *num(char *d, u64 v, int width, char pad) {
    char t[24]; int n = 0;
    do {
        u32 hi = v >> 32, lo = v, r = hi % 10;
        hi /= 10;
        __asm__("divl %2" : "+a"(lo), "+d"(r) : "r"(10));
        t[n++] = '0' + r; v = (u64)hi << 32 | lo;
    } while (v);
    while (n < width) t[n++] = pad;
    while (n) *d++ = t[--n];
    return d;
}
/* %s string, %u number, %2 two digits, %_ two places, %4 four digits */
static char *fmt(char *d, const char *f, const u32 *a) {
    for (; *f; f++) {
        if (*f != '%') { *d++ = *f; continue; }
        f++;
        if (*f == 's') d = cpy(d, (const char *)*a++);
        else if (*f == 'u') d = num(d, *a++, 0, 0);
        else if (*f == '_') d = num(d, *a++, 2, ' ');
        else d = num(d, *a++, *f - '0', '0');
    }
    *d = 0;
    return d;
}
static int put(int s, const char *b, int n) {
    while (n > 0) {
        int k;
        if (!n_canwrite(s, 60) || (k = n_send(s, b, n)) <= 0) return 0;
        b += k; n -= k;
    }
    return 1;
}
static void say(S *s, const char *f, ...) {
    char *e = fmt(s->out, f, (const u32 *)(&f + 1));
    *e++ = '\r'; *e++ = '\n';
    put(s->cmd, s->out, e - s->out);
}
static void shut(S *s, int *k) {
    int h = *k;
    if (h < 0) return;
    *k = -1;
    if (s->x->data != h) return;                          /* already aborted by the off switch */
    s->x->data = -1;
    n_close(h);
}
/* 1 = line, 0 = too long, -1 = connection gone or 10 minutes idle */
static int getline(S *s) {
    u32 n = 0; u8 c;
    for (;;) {
        if (!n_canread(s->cmd, 600) || n_recv(s->cmd, &c, 1, 0) <= 0) return -1;
        if (c == '\n') break;
        if (c == '\r' || (!n && c >= 0xF0)) continue;    /* telnet codes before ABOR */
        if (n < sizeof s->line - 1) s->line[n] = c;
        n++;
    }
    if (n >= sizeof s->line) return 0;
    s->line[n] = 0;
    return 1;
}
/* s->v = clean virtual path ("/E/dir"), s->p = "E:\dir" ("" for the root) */
static int resolve(S *s, const char *a) {
    char *v = s->v, *d = v;
    if (*a != '/' && *a != '\\') d = cpy(d, s->cwd);
    while (d > v && d[-1] == '/') d--;
    for (;;) {
        const char *b; u32 n;
        while (*a == '/' || *a == '\\') a++;
        if (!*a) break;
        for (b = a; *a && *a != '/' && *a != '\\'; a++);
        n = a - b;
        if (n == 1 && *b == '.') continue;
        if (n == 2 && b[0] == '.' && b[1] == '.') { while (d > v && *--d != '/'); continue; }
        if (d - v + n + 1 > PMAX) return 0;
        *d++ = '/';
        while (b < a) *d++ = *b++;
        if (d == v + 3 && v[2] == ':') d--;              /* "/E:" works too */
    }
    *d = 0;
    s->p[0] = 0;
    if (d == v) { cpy(v, "/"); return 1; }
    if ((v[1] & 0xDF) < 'C' || (v[1] & 0xDF) > 'Z' || (v[2] && v[2] != '/')) return 0;
    v[1] &= 0xDF;
    s->p[0] = v[1]; s->p[1] = ':'; s->p[2] = '\\';
    d = cpy(s->p + 3, v[2] ? v + 3 : "");
    for (d = s->p; *d; d++) if (*d == '/') *d = '\\';
    return 1;
}
/* Look up s->p in its directory. 0 = no, 1 = file, 2 = directory. */
static int look(S *s) {
    u32 h; char *e;
    if (!s->p[0]) return 2;
    if (!s->p[3]) {                                       /* drive: can it be listed? */
        Find *f = &s->f;
        cpy(s->p + 3, "*");
        h = FindFirstFileA(s->p, f);
        s->p[3] = 0;
        if (h != BAD) { CloseHandle(h); return 2; }
        return DRIVES[s->p[0] - 'C'] ? 2 : 0;
    }
    for (e = s->p; *e; e++) if (*e == '*' || *e == '?') return 0;
    h = FindFirstFileA(s->p, &s->f);
    if (h == BAD) return 0;
    CloseHandle(h);
    return s->f.attr & 16 ? 2 : 1;
}
static void opts(int k) {
    int one = 1, zero = 0;
    n_setopt(k, 0x7FFF, 0x200, &one, 4);                  /* SO_REUSESOCK */
    n_setopt(k, 0x7FFF, 4, &one, 4);                      /* SO_REUSEADDR */
    n_setopt(k, 0x7FFF, 1, &zero, 4);                     /* no Nagle delay */
}
static u16 swap(u16 v) { return v << 8 | v >> 8; }

static void pasv(S *s) {
    static const u16 first = 6000;
    u8 *me = n_port(s->cmd) + 0xC2;
    Addr a; int i, k; u32 p;
    shut(s, &s->pasv);
    for (i = 0; i < 1000; i++) {
        p = first + (++*(volatile u32 *)0x80226914) % 1000;  /* was the old server's */
        k = n_socket(2, 1, 0);
        if (k < 0) break;
        opts(k);
        a.fam = 2; a.port = swap(p); a.ip = *(u32 *)me; a.pad[0] = a.pad[1] = 0;
        if (n_bind(k, &a, 16) >= 0 && n_listen(k, 1) >= 0) {
            s->pasv = s->x->data = k;
            say(s, "227 Entering Passive Mode (%u,%u,%u,%u,%u,%u)", me[0], me[1], me[2], me[3], p >> 8, p & 255);
            return;
        }
        n_close(k);
    }
    say(s, "425 Can't open data connection.");
}
static int data_open(S *s) {
    int k = -1, n = 16; Addr a;
    if (s->pasv >= 0) {
        if (n_canread(s->pasv, 60)) k = n_accept(s->pasv, &a, &n);
        shut(s, &s->pasv);
    } else if (s->have_port && (k = n_socket(2, 1, 0)) >= 0) {
        opts(k);
        s->x->data = k;
        if (n_connect(k, &s->port, 16) < 0) shut(s, &k);
    }
    if (k < 0) { say(s, "425 Can't open data connection."); return -1; }
    s->x->data = k;
    say(s, "150 Opened data connection for \"%s\".", s->v);
    return k;
}
static char *entry(char *d, const Find *f, int names) {
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    u16 date = 0, time = 0; char m[4]; u32 i;
    if (!names) {
        u32 a[6];
        ToDosTime(f->wt, &date, &time);
        i = (date >> 5 & 15) - 1; if (i > 11) i = 0;
        m[0] = mon[i * 3]; m[1] = mon[i * 3 + 1]; m[2] = mon[i * 3 + 2]; m[3] = 0;
        a[0] = (u32)(f->attr & 16 ? "drwxrwxrwx" : "-rw-rw-rw-");
        a[1] = f->attr & 16 ? 0 : f->size; a[2] = (u32)m;
        a[3] = date & 31 ? date & 31 : 1; a[4] = 1980 + (date >> 9);
        d = fmt(d, "%s 1 ftp ftp %u %s %_  %4 ", a);
    }
    d = cpy(d, f->name);
    *d++ = '\r'; *d++ = '\n';
    return d;
}
static int list(S *s, int k, int names) {
    u32 h, n; Find *f = &s->f; char *b, *d; int ok = 1;
    if (!(b = d = k_malloc(4096))) return 0;
    if (!s->p[0]) {
        DetectDrives();
        for (n = 0; n < (u32)sizeof *f; n++) ((u8 *)f)[n] = 0;
        f->attr = 16;
        for (n = 0; n < 24; n++) if (DRIVES[n]) { f->name[0] = 'C' + n; d = entry(d, f, names); }
    } else {
        n = len(s->p);
        cpy(s->p + n, s->p[n - 1] == '\\' ? "*" : "\\*");
        h = FindFirstFileA(s->p, f);
        s->p[n] = 0;
        if (h != BAD) {
            do {
                if (f->name[0] == '.' && (!f->name[1] || (f->name[1] == '.' && !f->name[2]))) continue;
                d = entry(d, f, names);
                if (d - b > 3600) { ok = put(k, b, d - b); d = b; }
            } while (ok && FindNextFileA(h, f));
            CloseHandle(h);
        }
    }
    if (ok) ok = put(k, b, d - b);
    k_free(b);
    return ok;
}
static int receive(int k, u32 h) {
    char *b = k_malloc(BUF); u32 n, w; int r, ok = 0;
    if (!b) return 0;
    do {
        for (n = 0, r = 1; n < BUF; n += r) {
            if (!n_canread(k, 60)) { r = -1; break; }
            r = n_recv(k, b + n, BUF - n, 0);
            if (r <= 0) break;
        }
        if (n && (!WriteFile(h, b, n, &w, 0) || w != n)) { r = -1; break; }
        ok = !r;
    } while (r > 0);
    k_free(b);
    return ok;
}
static int transmit(S *s, int k, u32 h) {
    char *b = k_malloc(BUF); u32 n; int ok = 0;
    if (!b) return 0;
    while (ReadFile(h, b, BUF, &n, 0)) {
        if (!n) { ok = 1; break; }
        if (!put(k, b, n)) break;
        if (n_canread(s->cmd, 0)) {
            if (getline(s) < 0) break;
            if ((s->line[0] & 0xDF) == 'A' && (s->line[1] & 0xDF) == 'B') break;
            say(s, "500 Only command allowed at this time is ABOR.");
        }
    }
    k_free(b);
    return ok;
}
static u32 crc(u32 h, int *ok) {
    char *b = k_malloc(BUF); u32 n, i, j, c = ~0u;
    *ok = 0;
    if (!b) return 0;
    while (ReadFile(h, b, BUF, &n, 0)) {
        if (!n) { *ok = 1; break; }
        for (i = 0; i < n; i++)
            for (c ^= (u8)b[i], j = 0; j < 8; j++) c = c >> 1 ^ (0xEDB88320 & -(c & 1));
    }
    k_free(b);
    return ~c;
}
#define C4(a, b, c, d) ((u32)(a) | (b) << 8 | (c) << 16 | (u32)(d) << 24)

static void transfer(S *s, u32 c) {
    int up = c != C4('R','E','T','R'), k, ok = 0; u32 h, rest = s->rest;
    s->rest = 0;
    if (!up) h = CreateFileA(s->p, 0x80000000, 1, 0, 3, 0x80, 0);
    else h = CreateFileA(s->p, 0xC0000000, 0, 0, rest || c == C4('A','P','P','E') ? 4 : 2, 0x80, 0);
    if (h == BAD) { say(s, "550 \"%s\": Unable to open file.", s->v); return; }
    if (c == C4('A','P','P','E')) SetFilePointer(h, 0, 0, 2);
    else if (rest) {
        u32 size = GetFileSize(h, 0);
        if (rest > size) { CloseHandle(h); say(s, "554 Restart offset is past the end of the file."); return; }
        SetFilePointer(h, rest, 0, 0);
        if (up) SetEndOfFile(h);
    }
    k = data_open(s);
    if (k >= 0) ok = up ? receive(k, h) : transmit(s, k, h);
    if (!CloseHandle(h)) ok = 0;
    if (k < 0) return;
    shut(s, &k);
    if (ok) say(s, "226 \"%s\" transferred successfully.", s->v);
    else say(s, "426 Connection closed; transfer aborted.");
}
static int login(S *s, u32 c, const char *a) {
    if (c == C4('U','S','E','R')) {
        s->logged = 0;
        s->user_ok = (!*CFG_USER || same(a, CFG_USER)) + 1;
        say(s, "331 Need password.");
    } else if (c == C4('P','A','S','S')) {
        s->logged = s->user_ok == 2 && (!*CFG_PASS || same(a, CFG_PASS));
        if (s->logged) say(s, "230 Logged in.");
        else say(s, "530 Incorrect user name or password.");
    } else return 0;
    return 1;
}
static void files(S *s, u32 c, char *a) {
    int t, ok = 0; u32 h;
    if ((c == C4('L','I','S','T') || c == C4('N','L','S','T') || c == C4('S','T','A','T')) && *a == '-') {
        while (*a && *a != ' ') a++;
        while (*a == ' ') a++;
    }
    if (c == C4('C','D','U','P') || c == C4('X','C','U','P')) { a = ".."; c = C4('C','W','D',0); }
    if (!resolve(s, a)) { say(s, "550 \"%s\": Path not found.", a); return; }
    switch (c) {
    case C4('L','I','S','T'): case C4('N','L','S','T'): case C4('S','T','A','T'):
        if (look(s) != 2) break;
        if (c == C4('S','T','A','T')) {
            say(s, "212-Directory listing of \"%s\".", s->v);
            list(s, s->cmd, 0);
            say(s, "212 End.");
            return;
        }
        t = data_open(s);
        if (t < 0) return;
        ok = list(s, t, c == C4('N','L','S','T'));
        shut(s, &t);
        if (ok) say(s, "226 Listing sent.");
        else say(s, "426 Connection closed; transfer aborted.");
        return;
    case C4('C','W','D',0): case C4('X','C','W','D'):
        if (look(s) != 2) break;
        cpy(s->cwd, s->v);
        say(s, "250 \"%s\" is now current directory.", s->cwd);
        return;
    case C4('A','V','B','L'): {
        u32 q[4]; char n[24];
        if (!s->p[0]) break;
        s->p[3] = 0;
        if (!GetDiskFreeSpaceA(s->p, q, q + 1, q + 2, q + 3)) break;
        *num(n, (u64)(q[0] * q[1]) * q[2], 0, 0) = 0;
        say(s, "213 %s", n);
        return; }
    }
    /* the rest needs something below a drive */
    if (s->p[0] && s->p[3]) switch (c) {
    case C4('R','E','T','R'): case C4('S','T','O','R'): case C4('A','P','P','E'):
        transfer(s, c);
        return;
    case C4('S','I','Z','E'):
        if (look(s) != 1) break;
        say(s, "213 %u", s->f.size);
        return;
    case C4('M','D','T','M'): {
        u16 d = 0, m = 0;
        if (!look(s)) break;
        ToDosTime(s->f.wt, &d, &m);
        say(s, "213 %4%2%2%2%2%2", 1980 + (d >> 9), d >> 5 & 15, d & 31, m >> 11, m >> 5 & 63, (m & 31) * 2);
        return; }
    case C4('X','C','R','C'):
        h = CreateFileA(s->p, 0x80000000, 1, 0, 3, 0x80, 0);
        if (h == BAD) break;
        {
            u32 v = crc(h, &ok); char n[9];
            CloseHandle(h);
            if (!ok) break;
            for (t = 8, n[8] = 0; t--; v >>= 4) n[t] = "0123456789ABCDEF"[v & 15];
            say(s, "250 %s", n);
        }
        return;
    case C4('R','N','F','R'):
        if (!look(s)) break;
        cpy(s->from, s->p);
        say(s, "350 Ready for RNTO.");
        return;
    case C4('R','N','T','O'):
        ok = s->from[0] && MoveFileA(s->from, s->p);
        s->from[0] = 0;
        goto done;
    case C4('D','E','L','E'): ok = look(s) == 1 && DeleteFileA(s->p); goto done;
    case C4('R','M','D',0): case C4('X','R','M','D'): ok = look(s) == 2 && RemoveDirectoryA(s->p); goto done;
    case C4('M','K','D',0): case C4('X','M','K','D'):
        if (!CreateDirectoryA(s->p, 0)) goto done;
        say(s, "257 \"%s\" created.", s->v);
        return;
    done:
        if (ok) say(s, "250 Command successful.");
        else say(s, "550 \"%s\": Command failed.", s->v);
        return;
    }
    say(s, "550 \"%s\": Not found.", s->v);
}
static u32 number(const char **a) {
    u32 v = 0;
    while (**a >= '0' && **a <= '9') v = v * 10 + *(*a)++ - '0';
    return v;
}
static int command(S *s) {
    char *a = s->line; u32 c = 0, i; const char *q;
    for (i = 0; *a && *a != ' '; a++, i++) {
        if (i > 3) { c = 1; break; }
        c |= (u32)(*a >= 'a' && *a <= 'z' ? *a - 32 : *a) << i * 8;
    }
    if (*a) a++;
    if (login(s, c, a)) return 1;
    switch (c) {
    case C4('Q','U','I','T'): say(s, "221 Goodbye!"); return 0;
    case C4('N','O','O','P'): say(s, "200 OK."); return 1;
    case C4('S','Y','S','T'): say(s, "215 UNIX Type: L8"); return 1;
    case C4('F','E','A','T'):
        say(s, "211-Extensions supported:\r\n SIZE\r\n REST STREAM\r\n MDTM\r\n TVFS\r\n XCRC\r\n AVBL\r\n211 END");
        return 1;
    case C4('O','P','T','S'): say(s, "501 Option not understood."); return 1;
    }
    if (!s->logged) { say(s, "530 Not logged in."); return 1; }
    switch (c) {
    case C4('R','E','I','N'): s->logged = s->user_ok = 0; say(s, "220 Logged out."); return 1;
    case C4('P','W','D',0): case C4('X','P','W','D'): say(s, "257 \"%s\" is current directory.", s->cwd); return 1;
    case C4('T','Y','P','E'): case C4('M','O','D','E'): case C4('S','T','R','U'): say(s, "200 OK."); return 1;
    case C4('A','B','O','R'): shut(s, &s->pasv); s->rest = 0; say(s, "226 ABOR command successful."); return 1;
    case C4('P','A','S','V'): pasv(s); return 1;
    case C4('R','E','S','T'):
        q = a; s->rest = number(&q);
        say(s, "350 Ready to resume transfer at %u bytes.", s->rest);
        return 1;
    case C4('P','O','R','T'): {
        u8 *d = (u8 *)&s->port; static const u8 at[6] = { 4, 5, 6, 7, 2, 3 };
        q = a; s->port.fam = 2;
        for (i = 0; i < 6; i++) { d[at[i]] = number(&q); if (*q != (i < 5 ? ',' : 0)) break; q++; }
        s->have_port = i == 6;
        if (i == 6) { shut(s, &s->pasv); say(s, "200 PORT command successful."); }
        else say(s, "501 Syntax error in parameters or arguments.");
        return 1; }
    case C4('C','W','D',0): case C4('X','C','W','D'): case C4('R','E','T','R'): case C4('S','T','O','R'):
    case C4('A','P','P','E'): case C4('S','I','Z','E'): case C4('M','D','T','M'): case C4('D','E','L','E'):
    case C4('R','N','F','R'): case C4('R','N','T','O'): case C4('M','K','D',0): case C4('X','M','K','D'):
    case C4('R','M','D',0): case C4('X','R','M','D'): case C4('X','C','R','C'):
        if (!*a) { say(s, "501 Syntax error in parameters or arguments."); return 1; }
        /* fall through */
    case C4('C','D','U','P'): case C4('X','C','U','P'): case C4('L','I','S','T'): case C4('N','L','S','T'):
    case C4('S','T','A','T'): case C4('A','V','B','L'):
        files(s, c, a);
        return 1;
    }
    say(s, "502 Command not implemented.");
    return 1;
}
int ftp_session(int cmd, Ctx *x) {
    S *s = k_malloc(sizeof *s); u32 i; int r;
    x->cmd = cmd; x->data = -1;
    __sync_fetch_and_add(&CONNS, 1);
    if (s) {
        for (i = 0; i < sizeof *s; i++) ((u8 *)s)[i] = 0;
        s->x = x; s->cmd = cmd; s->pasv = -1;
        cpy(s->cwd, "/");
        if (CONNS > 8) say(s, "421 Too many connections.");
        else {
            say(s, "220 XeniumOS FTP (PrometheOS server), welcome...");
            while ((r = getline(s)) >= 0) {
                if (!r) say(s, "500 Command line too long.");
                else if (!command(s)) break;
            }
        }
        shut(s, &s->pasv);
        k_free(s);
    }
    if (x->cmd == cmd) { x->cmd = -1; n_close(cmd); }
    CD(0x8008356D, void, void *)(x);                       /* unlink and free x */
    __sync_fetch_and_sub(&CONNS, 1);
    return 1;
}
