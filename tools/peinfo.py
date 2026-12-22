#!/usr/bin/env python3
"""peinfo.py - what is this Windows CE program? Start here: it tells you which processor your unit has.

  peinfo.py FILE or FOLDER ...        processor, kind and system version of every .exe and .dll
  peinfo.py FILE --imports            the DLLs and functions it needs (functions by number get their name from ordinals/)
  peinfo.py FILE --exports            the functions it offers
  peinfo.py FILE --ordinals           the same as a list for ordinals/<dll>.txt, so that your own programs can use that DLL

Reads only. Needs nothing but Python."""
import os
import struct
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
MACHINE = {0x166: "MIPS (32 bit, this project fits)", 0x266: "MIPS16", 0x366: "MIPS with FPU", 0x466: "MIPS16 with FPU", 0x1C0: "ARM", 0x1C2: "ARM/Thumb",
           0x1C4: "ARMv7", 0x1A2: "SH3", 0x1A6: "SH4", 0x14C: "x86", 0x8664: "x64"}


class PE:
    def __init__(self, path):
        self.d = d = open(path, "rb").read()
        if d[:2] != b"MZ" or len(d) < 0x40:
            raise ValueError("not a program")
        pe = struct.unpack_from("<I", d, 0x3C)[0]
        if d[pe:pe + 4] != b"PE\0\0":
            raise ValueError("not a Windows program")
        self.machine, n = struct.unpack_from("<HH", d, pe + 4)
        opt, self.dll = pe + 24, bool(struct.unpack_from("<H", d, pe + 22)[0] & 0x2000)
        self.magic, self.system, self.version = struct.unpack_from("<H", d, opt)[0], struct.unpack_from("<H", d, opt + 68)[0], struct.unpack_from("<HH", d, opt + 48)
        self.dirs = [struct.unpack_from("<II", d, opt + 96 + 8 * i) for i in range(2)] if self.magic == 0x10B else [(0, 0)] * 2
        so = opt + struct.unpack_from("<H", d, pe + 20)[0]
        self.secs = [struct.unpack_from("<IIII", d, so + 40 * i + 8) for i in range(n)]

    def at(self, rva):
        for vs, va, rs, ro in self.secs:
            if va <= rva < va + max(vs, rs):
                return ro + rva - va
        raise ValueError("bad address 0x%x" % rva)

    def text(self, rva):
        o = self.at(rva)
        return self.d[o:self.d.index(b"\0", o)].decode("latin1")

    def exports(self):
        if not self.dirs[0][0]:
            return []
        base, _nf, n, _af, an, ao = struct.unpack_from("<6I", self.d, self.at(self.dirs[0][0]) + 16)
        return sorted((base + struct.unpack_from("<H", self.d, self.at(ao) + 2 * i)[0], self.text(struct.unpack_from("<I", self.d, self.at(an) + 4 * i)[0])) for i in range(n))

    def imports(self):
        o = self.at(self.dirs[1][0]) if self.dirs[1][0] else None
        while o is not None:
            names, _t, _c, dll, iat = struct.unpack_from("<5I", self.d, o)
            if not dll:
                return
            p, l = self.at(names or iat), []
            while (v := struct.unpack_from("<I", self.d, p)[0]) != 0:
                l.append(v & 0xFFFF if v >> 31 else self.text(v + 2))
                p += 4
            yield self.text(dll), l
            o += 20


def ordinals(dll):
    p = os.path.join(ROOT, "ordinals", dll.lower() + ".txt")
    return dict((int(l.split("\t")[0]), l.split("\t")[1].strip()) for l in open(p) if l[:1].isdigit()) if os.path.exists(p) else {}


def main():
    args, how = [a for a in sys.argv[1:] if not a.startswith("--")], [a for a in sys.argv[1:] if a.startswith("--")]
    if not args:
        raise SystemExit(__doc__)
    files = []
    for a in args:
        files += sorted(os.path.join(d, f) for d, _s, fs in os.walk(a) for f in fs if f.lower().endswith((".exe", ".dll"))) if os.path.isdir(a) else [a]
    for f in files:
        try:
            p = PE(f)
            if "--ordinals" in how:
                print("# %s: number<TAB>name" % os.path.basename(f))
                print("\n".join("%d\t%s" % e for e in p.exports()))
                continue
            print("%-40s %s, %s, %s %d.%d" % (f if len(files) == 1 else os.path.relpath(f, args[0]) if len(args) == 1 else f, MACHINE.get(p.machine, "processor 0x%x" % p.machine), "DLL" if p.dll else "program",
                                              "Windows CE" if p.system == 9 else "Windows, not CE,", *p.version))
            if "--exports" in how:
                print("\n".join("  %5d  %s" % e for e in p.exports()) or "  offers nothing")
            if "--imports" in how:
                for dll, l in p.imports():
                    known = ordinals(dll)
                    print("  " + dll)
                    print("\n".join("      %s" % (known.get(x, "number %d" % x) if isinstance(x, int) else x) for x in l))
        except (ValueError, struct.error, IndexError) as e:
            print("%-40s %s" % (f, e))


if __name__ == "__main__":
    main()
