#!/usr/bin/env python3
"""Convert the PPM previews written by preview_ui into PNG files (stdlib only)."""
import glob, os, struct, sys, zlib

def ppm_to_png(src, dst):
    with open(src, 'rb') as f:
        data = f.read()
    # P6\n<w> <h>\n255\n
    parts = data.split(b'\n', 3)
    assert parts[0] == b'P6'
    w, h = map(int, parts[1].split())
    assert parts[2] == b'255'
    rgb = parts[3]
    assert len(rgb) == w * h * 3
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw.extend(rgb[y * w * 3:(y + 1) * w * 3])
    def chunk(tag, payload):
        c = struct.pack('>I', len(payload)) + tag + payload
        return c + struct.pack('>I', zlib.crc32(tag + payload) & 0xffffffff)
    png = b'\x89PNG\r\n\x1a\n'
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(bytes(raw), 9))
    png += chunk(b'IEND', b'')
    with open(dst, 'wb') as f:
        f.write(png)

for src in sorted(glob.glob('build/preview/*.ppm')):
    dst = src[:-4] + '.png'
    ppm_to_png(src, dst)
    print('wrote', dst)
