"""Most common colours in a screenshot, for ShaperShell's theme slots.

Usage: python3 -I tools/palette.py <png> [count]
Converts with macOS `sips` to BMP (no Python imaging library needed), groups
colours that differ by at most 6 per channel, prints hex, pixel share and the
bounding box of where the colour appears.
"""
import os, struct, subprocess, sys, tempfile, collections


def load_bmp(png):
    with tempfile.TemporaryDirectory() as d:
        out = os.path.join(d, "x.bmp")
        subprocess.run(["sips", "-s", "format", "bmp", png, "--out", out], check=True, capture_output=True)
        b = open(out, "rb").read()
    off, = struct.unpack_from("<I", b, 10)
    w, h = struct.unpack_from("<ii", b, 18)
    bpp, = struct.unpack_from("<H", b, 28)
    step = bpp // 8
    row = (w * step + 3) & ~3
    flip = h > 0
    h = abs(h)
    px = []
    for y in range(h):
        base = off + (h - 1 - y if flip else y) * row
        for x in range(w):
            bb, g, r = b[base + x * step: base + x * step + 3]
            px.append((x, y, (r, g, b_ := bb)))
    return w, h, px


def main(png, count=24):
    w, h, px = load_bmp(png)
    counts = collections.Counter(c for _, _, c in px)
    groups = []  # [rep, count, members]
    for c, n in counts.most_common():
        for g in groups:
            if max(abs(a - b) for a, b in zip(g[0], c)) <= 6:
                g[1] += n; g[2].add(c); break
        else:
            groups.append([c, n, {c}])
    groups.sort(key=lambda g: -g[1])
    boxes = {}
    member_of = {m: i for i, g in enumerate(groups[:count]) for m in g[2]}
    for x, y, c in px:
        i = member_of.get(c)
        if i is not None:
            x0, y0, x1, y1 = boxes.get(i, (x, y, x, y))
            boxes[i] = (min(x0, x), min(y0, y), max(x1, x), max(y1, y))
    total = w * h
    for i, (c, n, _) in enumerate(groups[:count]):
        print(f"#{c[0]:02x}{c[1]:02x}{c[2]:02x}  {100 * n / total:5.2f}%  box {boxes[i]}")


if __name__ == "__main__":
    main(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 24)
