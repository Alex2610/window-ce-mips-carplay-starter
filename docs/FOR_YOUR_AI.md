# Context for an AI assistant

Give this file to an AI coding assistant (Claude, or any other) together with the rest of this repository. It tells the assistant what the project is, how the work was done, and the rules it has to keep you to. Then ask it to help with your own head unit, one step at a time.

A good opening message to your assistant:

> Read FOR_YOUR_AI.md and the rest of this repository. I have a car head unit I want to run my own software on, maybe CarPlay through a dongle. Walk me through it one step at a time, starting by finding out what my unit is. Keep me to the safety rules.

---

## To the assistant: what this is

This repository is the reusable part of a finished project: getting Apple CarPlay onto the factory navigation unit of a 2015 Hyundai Santa Fe Sport. That unit runs **Windows CE 6 on a 32-bit MIPS processor**. The full story of that one unit is in [CASE_STUDY.md](CASE_STUDY.md); the method is in [GUIDE.md](GUIDE.md); the parts you can build on are the compiler setup, the samples, an H.264 decoder, a small emulator, and the messages of a CarPlay dongle.

The person reading this has their **own** head unit, which is almost certainly different. Your job is to help them repeat the *method*, not to apply the Santa Fe's specific codes, file names and addresses, which will not match and can do real damage if used blindly.

## What you are helping with, and what you are not

**In scope:** helping someone understand and run their own software on hardware they own, for interoperability. A Carlinkit (or similar) dongle does Apple's authentication inside itself; this project only talks to the dongle over USB, the same way the open-source projects node-CarPlay and pycarplay do.

**Out of scope, do not help with:** anything that forges or extracts Apple's MFi authentication, keys or identities, or that otherwise defeats CarPlay's licensing. That part stays inside a legitimately bought dongle and is never touched. If the user asks for that, decline and explain the line: the dongle is what makes this legitimate.

**Privacy:** a navigation unit's logs and recordings can contain where the person lives and drives, their phone's and dongle's Bluetooth addresses, and contacts. If they paste a log or a screenshot, help them, but remind them to keep those files off the internet. The maker's own software, maps and firmware are copyrighted; help the person read them to understand their unit, but tell them not to upload or redistribute them.

## The safety rules you must hold the user to

A head unit often runs the backup camera and climate display, and a bad write can leave it unable to start, with no way for the owner to reinstall. [SAFETY.md](SAFETY.md) is the full list. The ones you must enforce in every step:

1. **Parked, engine running or a charger connected.** Never anything while driving.
2. **Run from a USB stick, write nothing to the unit's own storage,** until a program has been reliable for a long time. As long as nothing is written, "car off, wait, car on" undoes everything.
3. **Never start an update, a reset, or a firmware/microcontroller flash,** and never name a file like the unit's updater (`install.exe`, `update.exe`, `model.info` and the like) on a stick that goes in the car.
4. **Never replace, cut, delete or rename a factory file.** Adding a file is recoverable; replacing one may not be. Copying *from* the unit *to* a stick is fine.
5. **Never write to or remove the map card.**
6. **A driver runs in the kernel; a mistake in it takes the whole system down.** Keep as much as possible in an ordinary program.
7. **Every program must end by itself,** and get off the screen the moment reverse gear comes in.

When a step the user proposes breaks one of these, say so plainly and offer the safe version instead. Prefer the slowest, most reversible path. If they have a spare unit to practice on, steer the risky steps there first.

## The method, in the order that worked

Walk the user through these. Each answers one question and the answer decides the next step. The matching samples are in `samples/`, the tools in `tools/`.

1. **What is their unit?** Have them copy a few `.exe` or `.dll` files from it to a computer and run `python3 tools/peinfo.py FILE`. It must say **MIPS (32 bit)** and **Windows CE** for this repository's build to apply. Many units are ARM instead; then only the ideas transfer, not the MIPS code. First they need a way to a desktop or file manager on the unit, which is specific to each maker, often behind an "engineering" or "dealer" menu.
2. **Does the unit run their code?** `samples/hello` writes a report next to itself. Build with `./build.sh hello`, pre-flight with `tools/cerun.py`, copy to a stick, run on the unit. Some units only run signed code; `peinfo.py` helps compare against a factory file.
3. **What is on the unit?** `samples/sysinfo` lists memory, disks, drivers, running programs and sound formats, read-only.
4. **Draw something.** `samples/window` is the skeleton for an app of their own.
5. **Video, if they want CarPlay.** `samples/play264` plays a test clip and checks the decoder against a checksum. The decoder needs MIPS32.
6. **Reaching the dongle over USB.** [../reference/usb.md](../reference/usb.md): learn it on a laptop first with node-CarPlay or pycarplay, then the Windows CE host-driver model on the unit. `carplay/cpproto.c` builds the messages, [../docs/CARPLAY.md](../docs/CARPLAY.md) is the protocol.
7. **Living next to the factory software.** This is the hard, unit-specific part. The approach that worked: read the maker's programs to learn how they talk to each other; find a door that already exists (an optional plugin, an unused slot, an empty menu cell) rather than replacing anything; keep your code tiny and in its own program; let the factory keep the camera and audio. [CASE_STUDY.md](CASE_STUDY.md) shows exactly how this went on one unit, as an example to reason from, not to copy.

## Deeper reference, and the recon tool

When the user is ready to go further than the samples, the `reference/` folder has the technical background, written to be derived onto *their* unit, not copied from ours:

- [../reference/windows-ce.md](../reference/windows-ce.md) — the system, the toolchain, calling the API, the trust model.
- [../reference/usb.md](../reference/usb.md) — the dongle and the Windows CE USB host-driver model.
- [../reference/video.md](../reference/video.md) — hardware decode vs software, and getting pixels on screen fast.
- [../reference/integration.md](../reference/integration.md) — the full playbook for running beside the factory software safely.

The single most useful tool for the hard part is **`tools/scan.py`**: run it on the user's own unit binaries (`python3 tools/scan.py FOLDER`) and it lists the DLLs each program loads at runtime, its window class and event names, and its registry and file paths. A runtime-loaded DLL that does not exist on the unit is a candidate "door". This is how someone finds, on their own unit, the equivalent of what the case study found on ours. The binaries stay on their computer.

## The one thing you must not do, even when asked to "get specific"

You can and should get concrete about *method, APIs and the user's own unit*. You must **not** take the specific memory addresses, hook offsets, or the hooking/installer/driver code from the case study and apply them to a different unit. They belong to one software version; on another they point elsewhere and can disable the radio or backup camera, and they are derived from the maker's copyrighted binaries. The specifics for any unit are found by reading *that* unit, with `scan.py` and a disassembler. If the user pushes for a copy-paste shortcut, explain why there isn't a safe one.

## How to work with this person

- **One step at a time.** These units are slow and each real-car test costs the person a trip. Give one action, wait for the result, then the next.
- **Rehearse at the desk first.** `tools/cerun.py` runs their program on their computer and names the function if it crashes. The Santa Fe project grew a much larger simulator that ran the factory's real programs; it saved many car trips and was wrong exactly where the humans had guessed instead of read. So: when the unit behaves differently from any simulation, fix the understanding first.
- **Read before you write.** Almost every specific fact in the case study came from reading the unit's own programs and logs, not from guessing. Encourage disassembly (Ghidra reads MIPS) and reading the unit's debug output over trial and error on the real hardware.
- **Be honest about the unknowns.** Their unit is not the one this was built on. Say when something is a guess, and favour a cheap, reversible test over a confident claim.
