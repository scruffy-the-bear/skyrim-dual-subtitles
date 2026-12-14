"""Read/write Bethesda localized string tables (.STRINGS / .DLSTRINGS / .ILSTRINGS).

Layout:
    u32 count
    u32 data_size
    count x (u32 id, u32 offset)      offsets are relative to the data block
    data block
        .STRINGS            : zero-terminated string
        .DLSTRINGS/.ILSTRINGS: u32 length (incl. terminator) + string + \0
"""
import struct


def is_lengthed(name):
    n = name.lower()
    return n.endswith(".dlstrings") or n.endswith(".ilstrings")


def parse(raw, lengthed):
    count, size = struct.unpack_from("<II", raw, 0)
    base = 8 + count * 8
    out = {}
    for k in range(count):
        sid, off = struct.unpack_from("<II", raw, 8 + k * 8)
        p = base + off
        if lengthed:
            (ln,) = struct.unpack_from("<I", raw, p)
            s = raw[p + 4:p + 4 + ln]
            s = s[:-1] if s.endswith(b"\x00") else s
        else:
            e = raw.index(b"\x00", p)
            s = raw[p:e]
        out[sid] = s
    return out


def build(table, lengthed):
    """table: dict id -> bytes (without terminator). Returns file bytes."""
    ids = sorted(table)
    data = bytearray()
    directory = bytearray()
    cache = {}
    for sid in ids:
        s = table[sid]
        off = cache.get(s)
        if off is None:
            off = len(data)
            cache[s] = off
            if lengthed:
                data += struct.pack("<I", len(s) + 1)
            data += s + b"\x00"
        directory += struct.pack("<II", sid, off)
    return struct.pack("<II", len(ids), len(data)) + bytes(directory) + bytes(data)
