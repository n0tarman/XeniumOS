#!/usr/bin/env python3
"""build.py <XeniumOS_2.3.5.bin> <out_dir>
Writes XeniumOS_3.0.0_4MB.bin (2MB image, for Xenium-Tools or xemu) and
XeniumOS_3.0.0_4MB_programmer.bin (4MB chip order, for an external programmer).
With FTP=1 in the environment: the same with the PrometheOS FTP server, as
XeniumOS_3.0.0_4MB_FTP*.bin. With LBA=1: the large hard drive fixes (lba.S), _LBA."""
import hashlib, os, struct, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__))
src, out = sys.argv[1:3]
FTP = os.environ.get('FTP') == '1'
LBA = os.environ.get('LBA') == '1'
img = bytearray(open(src, 'rb').read())
SHA = '7bcf2d4399ee7fb50ed7fdddb52d281941ffd1153ffe774bc02e9b309ebb94c4'
assert hashlib.sha256(img).hexdigest() == SHA, 'not the expected XeniumOS 2.3.5 image'
jpg = open(here + '/background.jpg', 'rb').read()
jpg_2mb = open(here + '/background_2mb.bin', 'rb').read()
with tempfile.TemporaryDirectory() as t:
    run = lambda *a: subprocess.run(a, check=True, cwd=here)
    cc = ('gcc', '-m32', '-march=pentium3', '-mno-sse', '-Os', '-ffreestanding', '-fno-pic', '-fno-pie',
          '-fno-stack-protector', '-fcf-protection=none', '-fno-asynchronous-unwind-tables',
          '-fomit-frame-pointer', '-mpreferred-stack-boundary=2', '-Wall', '-Wextra')
    run(*cc, '-fno-toplevel-reorder', '-DBG_LIST=%d' % len(jpg), '-c', 'patch4mb.c', '-o', t + '/c.o')
    if FTP:
        run(*cc, '-ffunction-sections', '-fno-jump-tables', '-c', 'ftp.c', '-o', t + '/f.o')
        run('ld', '-m', 'elf_i386', '-T', 'ftp.ld', '-e', 'ftp_session', t + '/f.o', '-o', t + '/f.elf')
        nm = subprocess.run(['nm', t + '/f.elf'], check=True, capture_output=True, text=True).stdout
        session = next(int(l.split()[0], 16) for l in nm.splitlines() if l.endswith(' ftp_session'))
        # per connection: call ftp_session, RTIP thread class 10 (16K stack) instead of 8 (4K)
        parts = [(0x80084A06, struct.pack('<I', session)), (0x80084A2F, struct.pack('<I', 10))]
        for n, va in ('.a', 0x80083610), ('.b', 0x80084A5C), ('.c', 0x8013DE30):
            run('objcopy', '-O', 'binary', '-j', n, t + '/f.elf', t + '/f.bin')
            parts.append((va, open(t + '/f.bin', 'rb').read()))
    for n in ['stubs', 'ui', 'items', 'ide'] + ['lba'] * LBA:
        run('gcc', '-m32', *os.environ.get('DEFS', '').split(), *['-DFTP'] * FTP, *['-DLBA'] * LBA, '-c', n + '.S', '-o', t + '/%s.o' % n)
    run('ld', '-m', 'elf_i386', '-T', 'link.ld', '-e', 'install', t + '/stubs.o', t + '/ui.o', t + '/items.o', t + '/ide.o', *[t + '/lba.o'] * LBA, t + '/c.o', '-o', t + '/p.elf')
    run('objcopy', '-O', 'binary', '-j', '.all', t + '/p.elf', t + '/p.bin')
    code = open(t + '/p.bin', 'rb').read()
    run('objcopy', '-O', 'binary', '-j', '.two', t + '/p.elf', t + '/p2.bin')
    two = open(t + '/p2.bin', 'rb').read()
    syms = subprocess.run(['nm', t + '/p.elf'], check=True, capture_output=True, text=True).stdout
install = next(int(l.split()[0], 16) for l in syms.splitlines() if l.endswith(' install'))
assert 0x680 + len(code) <= 0xFF0
# A:\FlashForm.asp: flash 0x189000 = FFCCCCCC, length, data XOR 0x32 -> 0x80268000
B = 0x189000
assert img[B:B + 8] == bytes.fromhex('ccccccffb4050000') and set(img[B + 0x5BC:B + 0x1000]) == {0xCC}
page = bytes(x ^ 0x32 for x in img[B + 8:B + 8 + 0x5B4]).ljust(0x680, b'\0') + code
img[B + 4:B + 8] = struct.pack('<I', len(page))
img[B + 8:B + 8 + len(page)] = bytes(x ^ 0x32 for x in page)
# A:\\default.asp: flash 0x188000 -> 0x80267000, same format; filler from 0x4EB on
D = 0x188008 + 0x500
assert img[0x188000:0x188008] == bytes.fromhex('ccccccfff00f0000') and len(set(img[D:0x188008 + 0xFF0])) == 1
assert len(two) <= 0xAF0
img[D:D + len(two)] = bytes(x ^ 0x32 for x in two)
xor = lambda b: bytes(x ^ 0x32 for x in b)
# A:\\background.jpg: section 0x1C7E00-0x1CD900 in RAM, flash 0x1EAE00 (same format as FlashForm.asp)
BG, SLOT = 0x1EAE00, 0x5B00
# the picture, then the blocks for boards without 4MB (pick_background)
jpg += jpg_2mb
assert img[BG:BG + 5] == bytes.fromhex('001f5d0000') and len(jpg) <= SLOT - 8
img[BG:BG + SLOT] = (bytes.fromhex('ccccccff') + struct.pack('<I', len(jpg)) + xor(jpg)).ljust(SLOT, b'\xcc')
# end of the boot patches (RAM 0x1029A0, flash 0x1859A0): popa; jmp 0x101E45
J = 0x1859A0
assert img[J:J + 6] == bytes.fromhex('61e99ff4ffff')
img[J + 2:J + 6] = struct.pack('<I', (install - 0x1029A6) & 0xFFFFFFFF)
if FTP:
    blob = b''.join(struct.pack('<II', a, len(b)) + b for a, b in parts) + bytes(4)
    blob += bytes(-len(blob) % 4)
    d = struct.unpack('<%dI' % (len(blob) // 4), blob)
    blob = struct.pack('<III', 0x33505446, len(d), sum(d) & 0xFFFFFFFF) + blob
    assert len(blob) <= 0x4000 and set(img[0x1F8000:0x1FC000]) == {0x63}   # unused, in front of the settings
    img[0x1F8000:0x1F8000 + len(blob)] = blob
    # loader: copy flash 0x1E0000-0x1FBFFF to RAM instead of 0x1E0000-0x1F7FFF
    assert img[0x182206:0x18220D] == bytes.fromhex('817decff7f0100')
    img[0x182209:0x18220D] = struct.pack('<I', 0x1BFFF)
    print('ftp %d bytes, sections' % len(blob), [len(b) for _, b in parts[2:]])
NAME = '/XeniumOS_3.0.0_4MB' + '_FTP' * FTP + '_LBA' * LBA
os.makedirs(out, exist_ok=True)
open(out + NAME + '.bin', 'wb').write(img)
open(out + NAME + '_programmer.bin', 'wb').write(b'\xff' * 0x200000 + img)
open(out + '/patch4mb.sym', 'w').write(syms)
print('patch %d + %d bytes, %d + %d free' % (len(code), len(two), 0xFF0 - 0x680 - len(code), 0xAF0 - len(two)))
