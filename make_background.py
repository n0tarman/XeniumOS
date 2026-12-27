#!/usr/bin/env python3
"""make_background.py <with badge> <without badge>   (needs Pillow)
Writes background.jpg (with the "4MB" badge) and background_2mb.bin, the JPEG blocks
that turn it into the version without the badge. Both share one set of Huffman
tables and have a restart marker every 160 pixels, so the badge corner can be
replaced in place.
background_2mb.bin: u16 offset, u16 size, u16 count, data[count]; the rest of `size`
is filled with FF (allowed in front of a marker). Offset 0 ends the list."""
import io, os, struct, sys
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__))
MAX = 0x5B00 - 8                        # space for both files
X, ROW0, ROW1 = 480, 1, 8               # badge corner: x from 480, 16-pixel rows 1-7
badge, other = (Image.open(f).convert('RGB') for f in sys.argv[1:3])
assert badge.size == other.size == (640, 480)
box = (X, ROW0 * 16, 640, ROW1 * 16)
plain = badge.copy()
plain.paste(other.crop(box), box)
# the replacement rows go below the picture, to get the same tables for both
tall = Image.new('RGB', (640, 480 + (ROW1 - ROW0) * 16))
tall.paste(badge, (0, 0))
tall.paste(plain.crop((0, box[1], 640, box[3])), (0, 480))

def make(q):
    f = io.BytesIO()
    tall.save(f, 'JPEG', quality=q, subsampling=2, optimize=True, restart_marker_blocks=10)
    d = bytearray(f.getvalue())
    p = 2
    while d[p + 1] != 0xDA:
        if d[p + 1] == 0xC0:
            d[p + 5:p + 7] = struct.pack('>H', 480)
        p += 2 + int.from_bytes(d[p + 2:p + 4], 'big')
    p += 2 + int.from_bytes(d[p + 2:p + 4], 'big')
    head, segs, s = bytes(d[:p]), [], p
    while len(segs) < 4 * (30 + ROW1 - ROW0):
        p = d.index(0xFF, p)
        if d[p + 1]:                    # not a stuffed FF
            segs.append(bytes(d[s:p]))
            s = p + 2
        p += 2
    assert d[s - 1] == 0xD9 and s == len(d)
    jpg, delta = head, b''
    for i, seg in enumerate(segs[:120]):
        row, col = divmod(i, 4)
        if col == 3 and ROW0 <= row < ROW1:
            new = segs[(30 + row - ROW0) * 4 + 3]
            seg = seg.ljust(len(new), b'\xff')
            delta += struct.pack('<HHH', len(jpg), len(seg), len(new)) + new
        jpg += seg + (bytes([0xFF, 0xD0 + i % 8]) if i < 119 else b'\xff\xd9')
    return jpg, delta + bytes(2)

for q in range(95, 0, -1):
    jpg, delta = make(q)
    if len(jpg) + len(delta) <= MAX:
        break
open(here + '/background.jpg', 'wb').write(jpg)
open(here + '/background_2mb.bin', 'wb').write(delta)
print('quality %d: %d + %d bytes, %d free' % (q, len(jpg), len(delta), MAX - len(jpg) - len(delta)))
