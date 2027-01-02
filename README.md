# Windows CE on MIPS: a starting point

*[Italiano](README.it.md)*

Write your own programs for old car head units and other devices that run **Windows CE 6 on a 32-bit MIPS processor**, from a normal Mac or Linux computer. No Microsoft SDK, no virtual machine.

This is what was left over, in a good way, from getting CarPlay onto the factory head unit of a 2015 Hyundai Santa Fe Sport. **It is not a ready-made CarPlay app and it installs nothing.** It is the part that isn't tied to that one car.

![The window sample in the emulator](docs/window.png)

## This fork: Android Auto over USB (experimental)

> **No longer developed. Use [MN2-auto](https://github.com/Alex2610/mn2-auto) instead.** It continues this project: the same Android Auto and CarPlay over the cable, with one installer and one button that recognises the phone. It works without USB debugging (confirmed in the car) and can replace the Android Auto installed from here. It is still a test version, tried in one car: see its table. What is here stays as it is, for reference. Restart the unit when you change from one to the other.

**Development version, less stable:** this branch holds version 25 with the microphone for the assistant and without the need for USB debugging, tried only briefly. The stable version 20 is on [branch `android-auto`](https://github.com/Alex2610/window-ce-mips-carplay-starter/tree/android-auto).

Wired Android Auto without a dongle for one unit: Renault MediaNav Evolution, software 9.1.3. In the car it shows the phone with little delay, plays its music over the cable, and can be installed with a floating button and an uninstaller. **It is still experimental**, tested on one car. The program speaks English or Italian. Status, open points, tests and what we learned about the USB stack: **[docs/ANDROID_AUTO.md](docs/ANDROID_AUTO.md)**. Only in a parked car.

New here: `aa/` (protocol, TLS, program), `samples/aadrv` (USB driver), `samples/aa_usb` (cable test), `samples/aa_run` (the program), `samples/aa_button` and `samples/aa_boot` (floating button, installer, uninstaller, start at power on), `samples/aa_sound` (sound test), and CAVLC and colour support in `decoder/`. Unlike the original project, this fork does contain a USB driver with fixed addresses. It checks for that one software version and refuses to start on any other.

No certificate or private key is included. `aa/tls` holds parts of [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 2.28 with small changes, under its own licence (`aa/tls/LICENSE`). Android Auto is a trademark of Google LLC; this project has nothing to do with Google or Renault.

## What's inside

| Folder | What it is |
|---|---|
| `build.sh`, `tools/celd.py` | Compiles with a normal clang. `celd.py` is a small linker that writes Windows CE programs and DLLs |
| `include/`, `ordinals/` | The Windows CE functions you can call, declared without any SDK |
| `samples/` | `hello`, `window` (a page with a button), `sysinfo` (looks around on your unit, read only), `hello_dll`, `play264` (plays a video) |
| `decoder/` | An H.264 decoder in C with hand-written MIPS parts, for units whose video chip can't handle the stream |
| `carplay/` | The messages of a Carlinkit CarPlay dongle, see [docs/CARPLAY.md](docs/CARPLAY.md) |
| `tools/cerun.py` | Runs your program on your computer first |
| `tools/scan.py` | Reads your unit's own binaries to find where to hook in |
| `reference/` | Background notes on the system, USB, video and integration |
| `tools/peinfo.py`, `tools/hive.py` | Look into programs and registry files from your own unit |

## Does it fit your unit?

Copy any `.exe` or `.dll` from your unit to your computer and ask:

```bash
python3 tools/peinfo.py THE_FILE.exe
```

It has to say **MIPS (32 bit)** and **Windows CE**. Many head units with Windows CE have an ARM processor instead. For those the ideas in here still help, but the build script and the MIPS code don't.

## Quick start

On a Mac you need [Homebrew](https://brew.sh)'s LLVM, because Apple's own clang can't do MIPS:

```bash
brew install llvm
```

On Debian or Ubuntu: `sudo apt install clang python3-venv`. Then:

```bash
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt
```

```bash
./build.sh
```

```bash
.venv/bin/python tools/cerun.py build/hello.exe
```

If that ends with `code 0`, copy `build/hello.exe` to a USB stick and start it on the unit. **Read [docs/SAFETY.md](docs/SAFETY.md) before you do.** The way from there to a real app is in [docs/GUIDE.md](docs/GUIDE.md).

**How did the CarPlay button get into the car's menu?** The whole story, from the hidden menu to the installed app, is in [docs/CASE_STUDY.md](docs/CASE_STUDY.md).

**Want your own AI to guide you?** Hand it [docs/FOR_YOUR_AI.md](docs/FOR_YOUR_AI.md) along with this repository and ask it to walk you through your own unit, one step at a time. It tells the assistant the method and the safety rules.

## What has been tested, and what hasn't

- **On one real unit** (Windows CE 6, Alchemy Au1300): programs and DLLs from this compiler and linker, the decoder and the dongle messages, all as part of a bigger app that works in that car.
- **Only in the emulator:** the samples in exactly this form. They were cleaned up for sharing and haven't been on a real unit since.
- **On no other unit at all.** Yours may behave differently. If you try it, please report what happened, good or bad.

The decoder gives the same pictures as ffmpeg, bit for bit. `decoder/test.sh` checks that on five generated videos (needs ffmpeg).

## What is left out on purpose

- Anything that belongs to the car maker: no programs, no dumps, no firmware, no pictures.
- The code that hooks into the factory's software, the USB driver and the installer. It contains fixed addresses of one software version. On any other version it could take away your radio or your backup camera. How it works is described in the [case study](docs/CASE_STUDY.md).
- Anything about getting around Apple's authentication. A CarPlay dongle does that part, legally bought, and stays untouched.

**When you ask for help, don't post files from your unit either.** They belong to the maker, and the logs of a navigation unit can contain where you live and drive.

## ☕ Support the project

The original project is by [cluth17](https://github.com/cluth17/window-ce-mips-carplay-starter): please refer to it and support it first. This fork adds Android Auto over USB. If that part is useful to you, you can [buy me a coffee on Ko-fi](https://ko-fi.com/alex2610).

Other authors whose work this builds on:

- [opencardev](https://github.com/opencardev/aasdk) (aasdk) and [mrmees](https://github.com/mrmees/openauto-prodigy) (openauto-prodigy), for Android Auto
- [rhysmorgan134](https://github.com/rhysmorgan134/node-CarPlay) (node-CarPlay) and [electric-monk](https://github.com/electric-monk/pycarplay) (pycarplay), for the CarPlay dongle

We have not found a public donation link for cluth17 or these authors. You can still support them with a star or a contribution to their projects. If you know of a link, please open an issue and it will be added here.

## Credits

- Android Auto messages were learned from the open projects [aasdk](https://github.com/opencardev/aasdk) and [openauto-prodigy](https://github.com/mrmees/openauto-prodigy). The code here is new.
- The dongle's protocol was learned from [node-CarPlay](https://github.com/rhysmorgan134/node-CarPlay) and [pycarplay](https://github.com/electric-monk/pycarplay). The code here is new.
- The start values in `decoder/h264_tables.h` are those of the H.264 standard. They were read out of an ffmpeg build instead of typed from the PDF.
- Emulation: [Unicorn](https://www.unicorn-engine.org).
- Most of the code was written by Claude, Anthropic's AI, and tried out by a human in a parked car.

The original project: MIT license, see [LICENSE](LICENSE). The Android Auto part of this fork: GPL 3 or later. Mbed TLS: Apache 2.0. Which file is under which: [LICENSES.md](LICENSES.md). No warranty: you do this to your own device at your own risk. Windows, CarPlay, Hyundai and the other names belong to their owners, who have nothing to do with this project.
