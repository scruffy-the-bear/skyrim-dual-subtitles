"""Minimal reader for Skyrim Special Edition BSA archives (version 105).

Pure Python, no third-party packages. Supports LZ4-frame compressed files
(SSE) and zlib (LE v104) for completeness.
"""
import struct
import sys
import zlib


def _lz4_block(src, out, dict_start=0):
    """Decode one LZ4 block from bytes `src`, appending to bytearray `out`."""
    i = 0
    n = len(src)
    while i < n:
        token = src[i]
        i += 1
        lit = token >> 4
        if lit == 15:
            while True:
                b = src[i]
                i += 1
                lit += b
                if b != 255:
                    break
        out += src[i:i + lit]
        i += lit
        if i >= n:
            break
        off = src[i] | (src[i + 1] << 8)
        i += 2
        ml = token & 15
        if ml == 15:
            while True:
                b = src[i]
                i += 1
                ml += b
                if b != 255:
                    break
        ml += 4
        start = len(out) - off
        if off >= ml:
            out += out[start:start + ml]
        else:
            for k in range(ml):
                out.append(out[start + k])


def lz4_frame_decompress(data):
    if data[:4] != b"\x04\x22\x4d\x18":
        raise ValueError("not an LZ4 frame")
    flg = data[4]
    bd = data[5]
    i = 6
    if flg & 0x08:  # content size
        i += 8
    if flg & 0x01:  # dict id
        i += 4
    i += 1  # header checksum
    block_checksum = bool(flg & 0x10)
    out = bytearray()
    while True:
        (bsize,) = struct.unpack_from("<I", data, i)
        i += 4
        if bsize == 0:
            break
        uncompressed = bool(bsize & 0x80000000)
        bsize &= 0x7FFFFFFF
        block = data[i:i + bsize]
        i += bsize
        if block_checksum:
            i += 4
        if uncompressed:
            out += block
        else:
            _lz4_block(block, out)
    return bytes(out)


class BSA:
    def __init__(self, path):
        self.path = path
        with open(path, "rb") as f:
            head = f.read(36)
            magic, ver, foff, aflags, nfolders, nfiles, fnlen, filnlen, fflags = struct.unpack_from(
                "<4sIIIIIIIH", head, 0)
            if magic != b"BSA\x00":
                raise ValueError("not a BSA")
            # folder records + folder names/file records + file name block
            frec = 24 if ver == 105 else 16
            dir_size = nfolders * frec + fnlen + nfolders + nfiles * 16 + filnlen
            f.seek(foff)
            d = f.read(dir_size)
        self.version = ver
        self.flags = aflags
        self.compressed_default = bool(aflags & 0x4)
        self.embed_names = bool(aflags & 0x100) and ver != 103
        pos = 0
        folders = []
        for _ in range(nfolders):
            if ver == 105:
                h, cnt, _pad, off = struct.unpack_from("<QIIQ", d, pos)
            else:
                h, cnt, off = struct.unpack_from("<QII", d, pos)
            pos += frec
            folders.append(cnt)
        files = []  # (folder, size_raw, offset)
        for cnt in folders:
            ln = d[pos]
            name = d[pos + 1:pos + ln].rstrip(b"\x00").decode("cp1252")
            pos += 1 + ln
            for _ in range(cnt):
                h, size, off = struct.unpack_from("<QII", d, pos)
                pos += 16
                files.append([name, size, off])
        names = d[pos:pos + filnlen].split(b"\x00")
        self.entries = {}
        for (folder, size, off), nm in zip(files, names):
            full = (folder + "\\" + nm.decode("cp1252")).lower()
            self.entries[full] = (size, off)

    def names(self):
        return list(self.entries.keys())

    def read(self, name):
        size, off = self.entries[name.lower().replace("/", "\\")]
        comp = self.compressed_default
        if size & 0x40000000:
            comp = not comp
        size &= 0x3FFFFFFF
        with open(self.path, "rb") as f:
            f.seek(off)
            d = f.read(size)
        pos = 0
        if self.embed_names:
            ln = d[pos]
            pos += 1 + ln
            size -= 1 + ln
        if not comp:
            return d[pos:pos + size]
        (orig,) = struct.unpack_from("<I", d, pos)
        payload = d[pos + 4:pos + size]
        if self.version == 105:
            out = lz4_frame_decompress(payload)
        else:
            out = zlib.decompress(payload)
        if len(out) != orig:
            raise ValueError(f"size mismatch for {name}: {len(out)} != {orig}")
        return out


if __name__ == "__main__":
    b = BSA(sys.argv[1])
    pat = sys.argv[2].lower() if len(sys.argv) > 2 else ""
    for n in sorted(b.names()):
        if pat in n:
            print(n, b.entries[n][0] & 0x3FFFFFFF)
