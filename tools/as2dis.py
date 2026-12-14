"""Minimal ActionScript 2 disassembler + DefineEditText dumper for SWF inspection.

Usage: as2dis.py file.swf [--fields] [--grep WORD] [--func NAME]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import swf  # noqa: E402

OPS = {
    0x04: "NextFrame", 0x05: "PrevFrame", 0x06: "Play", 0x07: "Stop", 0x0A: "Add", 0x0B: "Subtract",
    0x0C: "Multiply", 0x0D: "Divide", 0x0E: "Equals", 0x0F: "Less", 0x10: "And", 0x11: "Or", 0x12: "Not",
    0x13: "StringEquals", 0x14: "StringLength", 0x15: "StringExtract", 0x17: "Pop", 0x18: "ToInteger",
    0x1C: "GetVariable", 0x1D: "SetVariable", 0x20: "SetTarget2", 0x21: "StringAdd", 0x22: "GetProperty",
    0x23: "SetProperty", 0x24: "CloneSprite", 0x25: "RemoveSprite", 0x26: "Trace", 0x27: "StartDrag",
    0x28: "EndDrag", 0x29: "StringLess", 0x2A: "Throw", 0x2B: "CastOp", 0x2C: "ImplementsOp",
    0x30: "RandomNumber", 0x31: "MBStringLength", 0x32: "CharToAscii", 0x33: "AsciiToChar",
    0x34: "GetTime", 0x35: "MBStringExtract", 0x36: "MBCharToAscii", 0x37: "MBAsciiToChar",
    0x3A: "Delete", 0x3B: "Delete2", 0x3C: "DefineLocal", 0x3D: "CallFunction", 0x3E: "Return",
    0x3F: "Modulo", 0x40: "NewObject", 0x41: "DefineLocal2", 0x42: "InitArray", 0x43: "InitObject",
    0x44: "TypeOf", 0x45: "TargetPath", 0x46: "Enumerate", 0x47: "Add2", 0x48: "Less2", 0x49: "Equals2",
    0x4A: "ToNumber", 0x4B: "ToString", 0x4C: "PushDuplicate", 0x4D: "StackSwap", 0x4E: "GetMember",
    0x4F: "SetMember", 0x50: "Increment", 0x51: "Decrement", 0x52: "CallMethod", 0x53: "NewMethod",
    0x54: "InstanceOf", 0x55: "Enumerate2", 0x60: "BitAnd", 0x61: "BitOr", 0x62: "BitXor",
    0x63: "BitLShift", 0x64: "BitRShift", 0x65: "BitURShift", 0x66: "StrictEquals", 0x67: "Greater",
    0x68: "StringGreater", 0x69: "Extends", 0x81: "GotoFrame", 0x83: "GetURL", 0x87: "StoreRegister",
    0x88: "ConstantPool", 0x8A: "WaitForFrame", 0x8B: "SetTarget", 0x8C: "GoToLabel",
    0x8D: "WaitForFrame2", 0x8E: "DefineFunction2", 0x8F: "Try", 0x94: "With", 0x96: "Push",
    0x99: "Jump", 0x9A: "GetURL2", 0x9B: "DefineFunction", 0x9D: "If", 0x9E: "Call",
    0x9F: "GotoFrame2",
}


def cstr(b, p):
    e = b.index(b"\x00", p)
    return b[p:e].decode("utf-8", "replace"), e + 1


def disasm(code, out, indent="", pool=None):
    if pool is None:
        pool = []
    p = 0
    while p < len(code):
        op = code[p]
        p += 1
        if op == 0:
            out.append(indent + "End")
            break
        payload = b""
        if op >= 0x80:
            (ln,) = struct.unpack_from("<H", code, p)
            p += 2
            payload = code[p:p + ln]
            p += ln
        name = OPS.get(op, f"op_{op:02x}")
        if op == 0x88:
            (n,) = struct.unpack_from("<H", payload, 0)
            q = 2
            pool[:] = []
            for _ in range(n):
                s, q = cstr(payload, q)
                pool.append(s)
            out.append(indent + f"ConstantPool [{len(pool)}]")
        elif op == 0x96:
            vals = []
            q = 0
            while q < len(payload):
                t = payload[q]
                q += 1
                if t == 0:
                    s, q = cstr(payload, q)
                    vals.append(repr(s))
                elif t == 1:
                    vals.append(str(struct.unpack_from("<f", payload, q)[0])); q += 4
                elif t == 2:
                    vals.append("null")
                elif t == 3:
                    vals.append("undefined")
                elif t == 4:
                    vals.append(f"r{payload[q]}"); q += 1
                elif t == 5:
                    vals.append("true" if payload[q] else "false"); q += 1
                elif t == 6:
                    hi, lo = struct.unpack_from("<II", payload, q)
                    vals.append(str(struct.unpack("<d", struct.pack("<II", lo, hi))[0])); q += 8
                elif t == 7:
                    vals.append(str(struct.unpack_from("<i", payload, q)[0])); q += 4
                elif t == 8:
                    i = payload[q]; q += 1
                    vals.append(repr(pool[i]) if i < len(pool) else f"c{i}")
                elif t == 9:
                    (i,) = struct.unpack_from("<H", payload, q); q += 2
                    vals.append(repr(pool[i]) if i < len(pool) else f"c{i}")
                else:
                    vals.append(f"?{t}")
                    break
            out.append(indent + "Push " + ", ".join(vals))
        elif op in (0x8E, 0x9B):
            fname, q = cstr(payload, 0)
            (nparams,) = struct.unpack_from("<H", payload, q)
            q += 2
            params = []
            if op == 0x8E:
                q += 1 + 2  # register count, flags
                for _ in range(nparams):
                    r = payload[q]
                    q += 1
                    s, q = cstr(payload, q)
                    params.append(f"{s}(r{r})" if r else s)
            else:
                for _ in range(nparams):
                    s, q = cstr(payload, q)
                    params.append(s)
            (csize,) = struct.unpack_from("<H", payload, q)
            out.append(indent + f"function {fname or '<anon>'}({', '.join(params)}) {{")
            disasm(code[p:p + csize], out, indent + "    ", pool)
            out.append(indent + "}")
            p += csize
        elif op in (0x99, 0x9D):
            out.append(indent + f"{name} {struct.unpack_from('<h', payload, 0)[0]}")
        elif op == 0x87:
            out.append(indent + f"StoreRegister r{payload[0]}")
        elif op == 0x8B:
            out.append(indent + f"SetTarget {cstr(payload, 0)[0]!r}")
        else:
            out.append(indent + name + (f" {payload.hex()}" if payload else ""))
    return out


class Bits:
    def __init__(self, b, p):
        self.b, self.bit = b, p * 8

    def u(self, n):
        v = 0
        for _ in range(n):
            v = (v << 1) | ((self.b[self.bit >> 3] >> (7 - (self.bit & 7))) & 1)
            self.bit += 1
        return v

    def s(self, n):
        v = self.u(n)
        return v - (1 << n) if n and v & (1 << (n - 1)) else v

    def align(self):
        return (self.bit + 7) // 8


def edit_text(data):
    (cid,) = struct.unpack_from("<H", data, 0)
    bits = Bits(data, 2)
    nb = bits.u(5)
    xmin, xmax, ymin, ymax = (bits.s(nb) for _ in range(4))
    p = bits.align()
    f1, f2 = data[p], data[p + 1]
    p += 2
    info = {"id": cid, "w": (xmax - xmin) / 20, "h": (ymax - ymin) / 20,
            "wordwrap": bool(f1 & 0x40), "multiline": bool(f1 & 0x20), "html": bool(f2 & 0x02),
            "autosize": bool(f2 & 0x40), "outlines": bool(f2 & 0x01)}
    if f1 & 0x01:
        info["font"] = struct.unpack_from("<H", data, p)[0]; p += 2
    if f2 & 0x80:
        info["fontclass"], p = cstr(data, p)
    if f1 & 0x01:
        info["size"] = struct.unpack_from("<H", data, p)[0] / 20; p += 2
    if f1 & 0x04:
        info["color"] = data[p:p + 4].hex(); p += 4
    if f1 & 0x02:
        p += 2
    if f2 & 0x20:
        info["align"] = data[p]; p += 9
    info["var"], p = cstr(data, p)
    if f1 & 0x80:
        info["text"], p = cstr(data, p)
    return info


def place_name(data):
    flags = data[0]
    if not flags & 0x20:
        return None, None
    p = 3
    cid = None
    if flags & 0x02:
        (cid,) = struct.unpack_from("<H", data, p); p += 2
    if flags & 0x04:
        bits = Bits(data, p)
        if bits.u(1):
            n = bits.u(5); bits.u(n); bits.u(n)
        if bits.u(1):
            n = bits.u(5); bits.u(n); bits.u(n)
        n = bits.u(5); bits.u(n); bits.u(n)
        p = bits.align()
    if flags & 0x08:
        bits = Bits(data, p)
        ha, hm = bits.u(1), bits.u(1)
        n = bits.u(4)
        if ha:
            for _ in range(4): bits.u(n)
        if hm:
            for _ in range(4): bits.u(n)
        p = bits.align()
    if flags & 0x10:
        p += 2
    name, p = cstr(data, p)
    return cid, name


def walk(tags, sink, depth=0, owner=0):
    for code, data in tags:
        sink(code, data, depth, owner)
        if code == 39:  # DefineSprite
            sid = struct.unpack_from("<H", data, 0)[0]
            inner = []
            p = 4
            while p < len(data):
                (hdr,) = struct.unpack_from("<H", data, p); p += 2
                c, ln = hdr >> 6, hdr & 0x3F
                if ln == 0x3F:
                    (ln,) = struct.unpack_from("<I", data, p); p += 4
                inner.append((c, data[p:p + ln])); p += ln
                if c == 0:
                    break
            walk(inner, sink, depth + 1, sid)


if __name__ == "__main__":
    path = sys.argv[1]
    args = sys.argv[2:]
    sig, ver, tags = swf.load(open(path, "rb").read())
    fields, names, scripts = {}, [], []

    def sink(code, data, depth, owner):
        if code == 37:
            info = edit_text(data)
            fields[info["id"]] = info
        elif code in (26, 70):
            cid, nm = place_name(data if code == 26 else data[1:])
            if nm:
                names.append((owner, cid, nm))
        elif code in (12, 59):
            body = data[2:] if code == 59 else data
            scripts.append("\n".join(disasm(body, [])))

    walk(tags, sink)
    if "--fields" in args:
        for owner, cid, nm in names:
            if cid in fields:
                print(f"sprite {owner}: instance {nm!r} -> {fields[cid]}")
    if "--dump" in args:
        print("\n\n".join(scripts))
    if "--func" in args:
        want = args[args.index("--func") + 1]
        for s in scripts:
            lines = s.split("\n")
            for i, ln in enumerate(lines):
                if want in ln and ("Push" in ln):
                    print("\n".join(lines[max(0, i - 6):i + 40]))
                    print("-" * 60)
