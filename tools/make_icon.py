#!/usr/bin/env python3
# made by Tangsang rai
"""Packs assets/icon.ico from the 256x256 RGBA block written by tools/make_icon.cpp.

    python tools/make_icon.py [<raw-256.bin>] [<out.ico>]

Every size is stored as a classic 32-bit BMP icon entry (bottom-up BGRA + AND mask),
which Windows Explorer, the taskbar and windres all read without surprises.
Sizes: 256, 128, 64, 48, 32, 24, 16.
"""
import os
import struct
import sys

SIZES = [256, 128, 64, 48, 32, 24, 16]
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, ".."))


def read_raw(path):
    data = open(path, "rb").read()
    if len(data) != 256 * 256 * 4:
        raise SystemExit("expected a 256x256 RGBA dump, got %d bytes" % len(data))
    return data


def downsample(data, src, dst):
    """Box filter: averages each source block into one destination pixel."""
    out = bytearray(dst * dst * 4)
    scale = src / dst
    for y in range(dst):
        y0 = int(y * scale)
        y1 = max(y0 + 1, int((y + 1) * scale))
        for x in range(dst):
            x0 = int(x * scale)
            x1 = max(x0 + 1, int((x + 1) * scale))
            r = g = b = a = n = 0
            for yy in range(y0, y1):
                row = yy * src * 4
                for xx in range(x0, x1):
                    i = row + xx * 4
                    r += data[i]
                    g += data[i + 1]
                    b += data[i + 2]
                    a += data[i + 3]
                    n += 1
            o = (y * dst + x) * 4
            out[o] = r // n
            out[o + 1] = g // n
            out[o + 2] = b // n
            out[o + 3] = a // n
    return bytes(out)


def bmp_entry(rgba, size):
    """32-bit DIB icon entry: BITMAPINFOHEADER + bottom-up BGRA + AND mask."""
    header = struct.pack("<IIIHHIIIIII", 40, size, size * 2, 1, 32, 0, size * size * 4, 0, 0, 0, 0)
    pixels = bytearray()
    for y in range(size - 1, -1, -1):
        row = y * size * 4
        for x in range(size):
            i = row + x * 4
            pixels += bytes((rgba[i + 2], rgba[i + 1], rgba[i], rgba[i + 3]))
    mask_row = ((size + 31) // 32) * 4
    mask = bytearray(mask_row * size)
    for y in range(size):
        for x in range(size):
            if rgba[((size - 1 - y) * size + x) * 4 + 3] == 0:
                mask[y * mask_row + x // 8] |= 0x80 >> (x % 8)
    return header + bytes(pixels) + bytes(mask)


def main():
    raw = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, ".build", "icon_256.raw")
    out_path = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "assets", "icon.ico")

    base = read_raw(raw)
    images = []
    for size in SIZES:
        rgba = base if size == 256 else downsample(base, 256, size)
        images.append((size, bmp_entry(rgba, size)))

    count = len(images)
    offset = 6 + 16 * count
    blob = struct.pack("<HHH", 0, 1, count)
    for size, data in images:
        w = 0 if size == 256 else size
        blob += struct.pack("<BBBBHHII", w, w, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    for _, data in images:
        blob += data

    with open(out_path, "wb") as f:
        f.write(blob)
    print("wrote %s (%.1f KB, sizes: %s)" % (out_path, len(blob) / 1024.0,
                                             ", ".join(str(s) for s in SIZES)))


if __name__ == "__main__":
    main()
