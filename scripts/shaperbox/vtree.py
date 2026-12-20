"""Read JUCE ValueTree binary (what ShaperBox stores as its state)."""
import struct


def _cint(b, p):
    n = b[p]; p += 1
    neg = n & 0x80; n &= 0x7F
    v = int.from_bytes(b[p:p + n], "little") if n else 0
    return (-v if neg else v), p + n


def _str(b, p):
    e = b.index(b"\0", p)
    return b[p:e].decode("utf-8", "replace"), e + 1


def _var(b, p):
    size, p = _cint(b, p)
    d = b[p:p + size]; p += size
    if not d:
        return None, p
    t, x = d[0], d[1:]
    if t == 1: v = struct.unpack("<i", x[:4])[0]
    elif t == 2: v = True
    elif t == 3: v = False
    elif t == 4: v = struct.unpack("<d", x[:8])[0]
    elif t == 5: v = x.rstrip(b"\0").decode("utf-8", "replace")
    elif t == 6: v = struct.unpack("<q", x[:8])[0]
    else: v = x
    return v, p


def parse(b, p=0):
    """Returns (node, end) where node = {"type", "props", "children"}."""
    typ, p = _str(b, p)
    nprops, p = _cint(b, p)
    props = {}
    for _ in range(nprops):
        k, p = _str(b, p)
        props[k], p = _var(b, p)
    nkids, p = _cint(b, p)
    kids = []
    for _ in range(nkids):
        k, p = parse(b, p)
        kids.append(k)
    return {"type": typ, "props": props, "children": kids}, p
