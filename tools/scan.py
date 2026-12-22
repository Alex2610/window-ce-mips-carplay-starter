#!/usr/bin/env python3
"""scan.py - read your own unit's programs and point out where the "doors" might be.

  scan.py FILE_or_FOLDER ...        for each program: the DLLs it loads at runtime, window class names,
                                    named events, registry paths, and file paths it mentions

This is static analysis of binaries you copied from your own unit. It runs entirely on your computer and sends
nothing anywhere. KEEP THOSE BINARIES OFF THE INTERNET: they belong to the maker, and a unit's files can carry
personal data. Use this to understand your unit, not to redistribute it.

What to look for in the output:
  - "loads at runtime" names that do NOT exist on your unit  -> a possible optional-plugin door (see
    reference/integration.md). The main media/UI program is the one to read first.
  - window class names and named events                       -> how the programs find and talk to each other.
  - a conductor process                                       -> whatever launches the others.

This only lists strings. The real work is reading the code in a disassembler (Ghidra reads MIPS). Addresses are
specific to your software version; never reuse ones from another unit.
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import peinfo

# runs of printable ASCII and of UTF-16LE, with where they sit
def strings(d):
    out = []
    for m in re.finditer(rb"[\x20-\x7e]{4,}", d):
        out.append(m.group().decode("latin1"))
    for m in re.finditer(rb"(?:[\x20-\x7e]\x00){4,}", d):
        out.append(m.group().decode("utf-16-le"))
    return out


CATEGORIES = [
    ("loads at runtime (LoadLibrary targets)", re.compile(r"(?i)^[\w./\\-]+\.dll$")),
    ("other .dll / .exe mentioned", re.compile(r"(?i)\.(dll|exe)$")),
    ("window class / FindWindow names", re.compile(r"^[A-Za-z][\w ]{2,30}(Window|Wnd|Class|Manager|Mgr|BaseWin|HACO\w*)$")),
    ("registry paths", re.compile(r"(?i)^(HKLM|HKEY|HKCR|Drivers\\|SOFTWARE\\|Software\\)")),
    ("device / disk paths", re.compile(r"^[\\/](Disk|Storage|USB|SD|Temp|Windows|Application|Isv)")),
    ('"ISV" / plugin / addon hints', re.compile(r"(?i)(plugin|\bisv\b|addon|add-in|extension|MatM)")),
]


def scan(path):
    try:
        p = peinfo.PE(path)
    except Exception as e:
        print("%s: %s" % (path, e))
        return
    print("\n=== %s  (%s, %s)" % (path, "DLL" if p.dll else "program", peinfo.MACHINE.get(p.machine, "0x%x" % p.machine)))
    imps = [dll for dll, _ in p.imports()]
    if imps:
        print("  imports from:", ", ".join(imps))
    ss = strings(p.d)
    seen = set()
    for title, rx in CATEGORIES:
        hits = sorted({s for s in ss if rx.search(s) and 3 <= len(s) <= 80 and s not in seen})
        # for the DLL categories, drop the ones it merely imports (already shown): LoadLibrary targets are the interesting extra
        if "runtime" in title:
            hits = [h for h in hits if h.split("\\")[-1].split("/")[-1].lower() not in [i.lower() for i in imps]]
        if hits:
            print("  %s:" % title)
            for h in hits[:40]:
                print("     ", h)
            seen |= set(hits)


def main():
    args = sys.argv[1:]
    if not args:
        raise SystemExit(__doc__)
    files = []
    for a in args:
        if os.path.isdir(a):
            files += sorted(os.path.join(r, f) for r, _s, fs in os.walk(a) for f in fs if f.lower().endswith((".exe", ".dll")))
        else:
            files.append(a)
    for f in files:
        scan(f)
    print("\nRead reference/integration.md for what to do with this. The disassembler is where the real answers are.")


if __name__ == "__main__":
    main()
