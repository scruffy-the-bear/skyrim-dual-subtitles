"""Tiny SWF / Scaleform GFX tag reader used to inspect Skyrim interface files."""
import struct
import sys
import zlib


def load(raw):
    sig = raw[:3]
    if sig in (b"CWS", b"CFX"):
        body = zlib.decompress(raw[8:])
    elif sig in (b"FWS", b"GFX"):
        body = raw[8:]
    else:
        raise ValueError(f"unknown signature {sig!r}")
    version = raw[3]
    # RECT: 5-bit nbits then 4 fields
    nbits = body[0] >> 3
    rect_bytes = (5 + 4 * nbits + 7) // 8
    pos = rect_bytes + 4  # frame rate + frame count
    tags = []
    while pos < len(body):
        (hdr,) = struct.unpack_from("<H", body, pos)
        pos += 2
        code = hdr >> 6
        ln = hdr & 0x3F
        if ln == 0x3F:
            (ln,) = struct.unpack_from("<I", body, pos)
            pos += 4
        tags.append((code, body[pos:pos + ln]))
        pos += ln
        if code == 0:
            break
    return sig, version, tags


def define_font(code, data):
    """Return (font_id, name, codepoints) for DefineFont2(48) / DefineFont3(75)."""
    fid, flags = struct.unpack_from("<HB", data, 0)
    p = 4  # id, flags, langcode
    nlen = data[p]
    name = data[p + 1:p + 1 + nlen].rstrip(b"\x00").decode("utf-8", "replace")
    p += 1 + nlen
    (nglyphs,) = struct.unpack_from("<H", data, p)
    p += 2
    wide_offsets = bool(flags & 0x08)
    wide_codes = bool(flags & 0x04)
    if nglyphs == 0:
        return fid, name, []
    if wide_offsets:
        offs = struct.unpack_from(f"<{nglyphs}I", data, p)
        p += 4 * nglyphs
        (code_off,) = struct.unpack_from("<I", data, p)
    else:
        offs = struct.unpack_from(f"<{nglyphs}H", data, p)
        p += 2 * nglyphs
        (code_off,) = struct.unpack_from("<H", data, p)
    table_start = 4 + 1 + nlen + 2  # offsets are relative to the offset table start
    cp = table_start + code_off
    if wide_codes:
        codes = list(struct.unpack_from(f"<{nglyphs}H", data, cp))
    else:
        codes = list(data[cp:cp + nglyphs])
    return fid, name, codes


def exports(data):
    (n,) = struct.unpack_from("<H", data, 0)
    p = 2
    out = []
    for _ in range(n):
        (cid,) = struct.unpack_from("<H", data, p)
        p += 2
        e = data.index(b"\x00", p)
        out.append((cid, data[p:e].decode("utf-8", "replace")))
        p = e + 1
    return out


if __name__ == "__main__":
    raw = open(sys.argv[1], "rb").read()
    sig, ver, tags = load(raw)
    print(sig, ver, len(tags), "tags")
    from collections import Counter
    print(Counter(c for c, _ in tags))
