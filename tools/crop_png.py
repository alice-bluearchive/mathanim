#!/usr/bin/env python3
"""零依赖 PNG 裁剪/放大小工具（仅用于目视验证渲染结果）。

用法: python tools/crop_png.py in.png out.png x y w h [scale]
"""
import struct
import sys
import zlib


def read_png(path):
    with open(path, "rb") as f:
        data = f.read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "not a png"
    pos = 8
    idat = b""
    w = h = bitd = ct = None
    plte = None
    while pos < len(data):
        ln = struct.unpack(">I", data[pos:pos + 4])[0]
        typ = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + ln]
        if typ == b"IHDR":
            w, h, bitd, ct, _, _, ilace = struct.unpack(">IIBBBBB", body)
            assert bitd == 8 and ilace == 0, "only 8bit non-interlaced supported"
        elif typ == b"PLTE":
            plte = body
        elif typ == b"IDAT":
            idat += body
        elif typ == b"IEND":
            break
        pos += 12 + ln
    raw = zlib.decompress(idat)
    nch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ct]
    stride = w * nch
    out = bytearray(h * stride)
    prev = bytearray(stride)
    p = 0
    for y in range(h):
        ft = raw[p]
        p += 1
        line = bytearray(raw[p:p + stride])
        p += stride
        if ft == 1:
            for i in range(nch, stride):
                line[i] = (line[i] + line[i - nch]) & 0xFF
        elif ft == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 0xFF
        elif ft == 3:
            for i in range(stride):
                a = line[i - nch] if i >= nch else 0
                line[i] = (line[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif ft == 4:
            for i in range(stride):
                a = line[i - nch] if i >= nch else 0
                c = prev[i - nch] if i >= nch else 0
                b = prev[i]
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 0xFF
        out[y * stride:(y + 1) * stride] = line
        prev = line
    # 统一转成 RGB
    rgb = bytearray(w * h * 3)
    for i in range(w * h):
        if ct == 2:
            rgb[i * 3:i * 3 + 3] = out[i * 3:i * 3 + 3]
        elif ct == 6:
            rgb[i * 3:i * 3 + 3] = out[i * 4:i * 4 + 3]
        elif ct == 0:
            v = out[i]
            rgb[i * 3:i * 3 + 3] = bytes((v, v, v))
        elif ct == 4:
            v = out[i * 2]
            rgb[i * 3:i * 3 + 3] = bytes((v, v, v))
        elif ct == 3:
            idx = out[i]
            rgb[i * 3:i * 3 + 3] = plte[idx * 3:idx * 3 + 3]
    return w, h, rgb


def write_png(path, w, h, rgb):
    raw = b"".join(b"\x00" + bytes(rgb[y * w * 3:(y + 1) * w * 3]) for y in range(h))
    comp = zlib.compress(raw, 9)

    def chunk(typ, body):
        c = struct.pack(">I", len(body)) + typ + body
        return c + struct.pack(">I", zlib.crc32(typ + body) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", comp)
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    x, y, cw, ch = (int(v) for v in sys.argv[3:7])
    scale = int(sys.argv[7]) if len(sys.argv) > 7 else 1
    w, h, rgb = read_png(src)
    cw = min(cw, w - x)
    ch = min(ch, h - y)
    ow, oh = cw * scale, ch * scale
    out = bytearray(ow * oh * 3)
    for j in range(oh):
        sy = y + j // scale
        for i in range(ow):
            sx = x + i // scale
            si = (sy * w + sx) * 3
            di = (j * ow + i) * 3
            out[di:di + 3] = rgb[si:si + 3]
    write_png(dst, ow, oh, out)
    print(f"{dst}: {ow}x{oh} (src {w}x{h}, crop {x},{y} {cw}x{ch} @{scale}x)")


if __name__ == "__main__":
    main()
