"""Minimal Skyrim SE plugin (.esm/.esp) reader and writer.

Reader: iterate top-level groups/records, decompress records, list subrecords.
Writer: build records/groups and a TES4 header.
"""
import struct
import zlib

REC_HDR = struct.Struct("<4sIIIIHH")  # type, dataSize, flags, formID, vc, version, unknown
SUB_HDR = struct.Struct("<4sH")


def subrecords(data):
    out = []
    p = 0
    big = None
    while p < len(data):
        typ, size = SUB_HDR.unpack_from(data, p)
        p += 6
        if typ == b"XXXX":
            (big,) = struct.unpack_from("<I", data, p)
            p += size
            continue
        if big is not None:
            size, big = big, None
        out.append((typ.decode("ascii"), data[p:p + size]))
        p += size
    return out


def iter_records(path, want_group=None, want_ids=None):
    """Yield (type, formID, flags, payload_bytes) for records (optionally only inside a top group,
    or only the given form IDs, which skips decompressing everything else)."""
    with open(path, "rb") as f:
        buf = f.read()

    def walk(start, end, depth):
        p = start
        while p < end:
            typ = buf[p:p + 4]
            if typ == b"GRUP":
                gsize, label, gtype = struct.unpack_from("<I4si", buf, p + 4)
                if depth == 0 and want_group and label != want_group:
                    p += gsize
                    continue
                yield from walk(p + 24, p + gsize, depth + 1)
                p += gsize
                continue
            _, size, flags, fid, *_ = REC_HDR.unpack_from(buf, p)
            if want_ids is not None and fid not in want_ids:
                p += 24 + size
                continue
            data = buf[p + 24:p + 24 + size]
            if flags & 0x00040000:
                (orig,) = struct.unpack_from("<I", data, 0)
                data = zlib.decompress(data[4:])
            yield typ.decode("ascii"), fid, flags, data
            p += 24 + size

    # skip TES4 header
    _, size, *_ = REC_HDR.unpack_from(buf, 0)
    yield from walk(24 + size, len(buf), 0)


# ---------------------------------------------------------------- writer

def sub(typ, data):
    if isinstance(data, str):
        data = data.encode("utf-8") + b"\x00"
    return struct.pack("<4sH", typ.encode("ascii"), len(data)) + data


def record(typ, form_id, payload, flags=0):
    return struct.pack("<4sIIIIHH", typ.encode("ascii"), len(payload), flags, form_id, 0, 44, 0) + payload


def group(label, records_bytes, gtype=0):
    lab = label.encode("ascii") if isinstance(label, str) else label
    return struct.pack("<4sI4siHHI", b"GRUP", 24 + len(records_bytes), lab, gtype, 0, 0, 0) + records_bytes


def wstring(s):
    b = s.encode("utf-8")
    return struct.pack("<H", len(b)) + b
