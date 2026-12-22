# Windows CE 6 on MIPS

What you need to know to build and run your own code on one of these units. None of this is secret; it is the public shape of the system. The specifics of your unit you find by reading its own files (see [integration.md](integration.md)).

## The system

- **Windows CE 6.0** (also "Windows Embedded CE 6.0") is a small 32-bit Microsoft OS, not related to desktop Windows internals beyond the API names. Car head units from roughly 2010 to 2016 often run it.
- **Processor:** this project targets **32-bit MIPS, little-endian** (PE machine type `0x0166`). Confirm yours with `tools/peinfo.py`. Many CE units are ARM instead; then the method here transfers but the compiler flags and the hand-written decoder parts do not.
- **Memory model:** CE 6 gives each process its own 1 GB+ user space and a shared kernel space. An ordinary application that crashes takes down only itself. **Kernel/driver code is different: a fault there can take down the whole unit.** Keep as much as you can in an ordinary application.
- **No console, usually.** You find out what your program did by writing a file next to it (see `include/report.h`) and, if the unit keeps a debug log, with `OutputDebugStringW`.

## Building without a Microsoft toolchain

You do not need Visual Studio or a CE SDK. A normal `clang` that can target `mipsel` compiles the code; `tools/celd.py` is a tiny linker that writes the Windows CE PE file. `build.sh` wires them together. The important flags (in `build.sh`): freestanding, soft-float, `-fshort-wchar` (CE `WCHAR` is UTF-16), no PIC, MIPS II by default.

## Calling the system

- A CE program calls functions exported by `coredll.dll` (the core API) and other system DLLs. There is no import library; `celd.py` binds each call **by its export ordinal**, read from a small list in `ordinals/`.
- `include/wince.h` declares the functions this project uses, with no SDK. To use another one: declare it there and add its ordinal to `ordinals/<dll>.txt`.
- **Where do the ordinals come from?** The numbers in `ordinals/coredll.dll.txt` are from one CE 6 unit. Microsoft intends them to be stable across CE 6 builds, and in practice they usually are, but if you have the DLL from your own unit, check: `tools/peinfo.py coredll.dll --ordinals` prints the list straight from your file. The same command turns any other system DLL into a list you can import from.
- Useful DLLs besides `coredll.dll`: `toolhelp.dll` (list processes), and on media units the maker's own UI and media DLLs, whose names and functions you discover by reading the unit (`tools/scan.py`, then a disassembler).

## Does the unit run unsigned code?

Some CE units enforce a trust model and refuse to run or load unsigned binaries, or run them "untrusted" (limited). Most car units of this era do not. The way to find out is `samples/hello`: if it runs and writes its report, you are past the first gate. If it silently does nothing, compare your binary against a factory one with `peinfo.py` (same machine, same subsystem version) and look in the unit's registry for a trust policy (`sysinfo` dumps part of it).

## The pieces of a program

- An **.exe** has an entry function (any name; tell `celd.py` with `--entry`). It gets the usual `(instance, prev, cmdline, show)` arguments. Always arrange to exit by yourself.
- A **.dll** has a `DllEntry(instance, reason, reserved)` and names its exported functions (`EXPORTS=` in `build.cfg`). `reason == 1` is attach.
- Threads, events, critical sections, `waveOut`/`waveIn`, files, the registry (read it, don't write it early), GDI drawing, and windows all work through the normal CE API. `include/wince.h` and the samples show the shapes this project needed.

## A realistic picture of the hardware

These are slow machines by modern standards (hundreds of MHz, 128–256 MB RAM, small caches). Software H.264 decode is possible (`decoder/`) but tight; the colour conversion and the trip to the screen cost as much as the decode. If your unit has a usable hardware video path, prefer it (see [video.md](video.md)).
