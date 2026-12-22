#!/usr/bin/env python3
"""hive.py - read a Windows CE 6 registry hive (default.hv, user.hv, boot.hv). Read only.

  hive.py HIVE                      roots and record counts
  hive.py HIVE ls  'PATH'           subkeys and values of a key, for example 'HKLM\\Drivers\\Display'
  hive.py HIVE find TEXT            keys and values whose name or string data contains TEXT

Record layout, worked out from such a file (all little endian, 4 byte aligned; size excludes the first 12 bytes):
  key    [size|0xC0000000] [0] [id] [previous sibling|0x20000000] [last subkey] [last value] [name chars] name
  value  [size|0xD0000000] [0] [id] [previous value] [u16 type] [u16 data bytes] [u16 name chars] name data
"""
import struct
import sys

ROOTS = {"HKCR": 0x80000000, "HKCU": 0x80000001, "HKLM": 0x80000002, "HKU": 0x80000003}


class Hive:
    def __init__(self, path):
        d = self.d = open(path, "rb").read()
        self.keys, self.vals = {}, {}
        o, n = 0, len(d)
        while o + 28 <= n:
            w, z = struct.unpack_from("<II", d, o)
            tag, size = w >> 28, w & 0x0FFFFFFF
            if tag in (0xC, 0xD) and z == 0 and 10 <= size < 0x20000 and o + size + 12 <= n:
                rid = struct.unpack_from("<I", d, o + 8)[0] & 0x0FFFFFFF
                if tag == 0xC:
                    prev, sub, val, nl = struct.unpack_from("<IIII", d, o + 12)
                    ok = nl < 512 and 28 + 2 * nl <= size + 12
                    if ok:
                        nm = d[o + 28:o + 28 + 2 * nl].decode("utf-16-le", "replace").rstrip("\0")
                        self.keys[rid] = (nm, prev & 0x0FFFFFFF, sub & 0x0FFFFFFF, val & 0x0FFFFFFF, o)
                else:
                    prev, ty, dl, nl = struct.unpack_from("<IHHH", d, o + 12)
                    ok = nl < 512 and 22 + 2 * nl + dl <= size + 12
                    if ok:
                        p = o + 22
                        nm = d[p:p + 2 * nl].decode("utf-16-le", "replace").rstrip("\0")
                        self.vals[rid] = (nm, prev & 0x0FFFFFFF, ty, d[p + 2 * nl:p + 2 * nl + dl], o)
                if ok:
                    o += (size + 12 + 3) & ~3
                    continue
            o += 4
        linked = set()
        for k in self.keys:
            linked.update(self.children(k))
        self.tops = [k for k in self.keys if k not in linked]

    def _chain(self, table, r):
        out, seen = [], set()
        while r in table and r not in seen:
            seen.add(r)
            out.append(r)
            r = table[r][1]
        return out[::-1]

    def children(self, kid):
        return self._chain(self.keys, self.keys[kid][2])

    def values(self, kid):
        return self._chain(self.vals, self.keys[kid][3])

    def find_key(self, path, start=None):
        """path without the root name; every top level key is tried"""
        cur = self.tops if start is None else self.children(start)
        k = None
        for part in [p for p in path.split("\\") if p]:
            k = next((c for c in cur if self.keys[c][0].lower() == part.lower()), None)
            if k is None:
                return None
            cur = self.children(k)
        return k

    def value(self, kid, name):
        for v in self.values(kid):
            nm, _p, ty, data, _o = self.vals[v]
            if nm.lower() == (name or "Default").lower() or (not name and nm in ("", "Default")):
                return ty, data
        return None


def show(ty, data):
    if ty in (1, 2):
        return repr(data.decode("utf-16-le", "replace").rstrip("\0"))
    if ty == 4 and len(data) >= 4:
        v = struct.unpack_from("<I", data)[0]
        return "0x%x (%d)" % (v, v)
    if ty == 7:
        return repr([s for s in data.decode("utf-16-le", "replace").split("\0") if s])
    return "type %d %s" % (ty, data[:64].hex(" "))


if __name__ == "__main__":
    h = Hive(sys.argv[1])
    if len(sys.argv) < 3:
        print(len(h.keys), "keys", len(h.vals), "values, top level:")
        for k in h.tops:
            print("  %06x %s (%d subkeys, %d values)" % (k, h.keys[k][0], len(h.children(k)), len(h.values(k))))
    elif sys.argv[2] == "ls":
        k = h.find_key(sys.argv[3])
        if k is None:
            raise SystemExit("no such key")
        for v in h.values(k):
            nm, _p, ty, data, _o = h.vals[v]
            print("  %-28s %s" % (nm, show(ty, data)))
        for c in h.children(k):
            print("  [%s]" % h.keys[c][0])
    elif sys.argv[2] == "find":
        t = sys.argv[3].lower()

        def walk(kids, path):
            for k in kids:
                p = path + "\\" + h.keys[k][0]
                if t in h.keys[k][0].lower():
                    print("KEY  ", p)
                for v in h.values(k):
                    nm, _p, ty, data, _o = h.vals[v]
                    s = show(ty, data)
                    if t in nm.lower() or t in s.lower():
                        print("VALUE", p, "|", nm, "=", s)
                walk(h.children(k), p)
        walk(h.tops, "")
