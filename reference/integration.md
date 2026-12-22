# Living next to the factory software

This is the hard part and the part that is most different on every unit. You cannot copy the answer; you have to find it on yours. What transfers is the *method*. [../docs/CASE_STUDY.md](../docs/CASE_STUDY.md) is one worked example of all of this.

## The goal

Show CarPlay on the factory screen **without breaking anything the car needs**: the radio, the reversing camera, the climate display, the steering-wheel buttons. The winning shape is "be a normal source the factory already knows how to manage", so the factory does the hard parts (camera takeover, audio routing, returning to the previous screen) for you.

## Step 1: map the factory software

Copy the unit's application files to a computer (copy only — never move or delete on the unit) and read them. You are looking for:

- **The conductor:** one process usually starts the others, decides who owns the screen, and distributes the controller's messages. Find it by its name and by which process launches the rest.
- **How the programs talk:** window messages, `WM_COPYDATA`, named events, a registry of window handles. Search the binaries for `FindWindow`/`RegisterClass` class names, `CreateEvent` names, and `PostMessage`/`SendMessage` usage. `tools/scan.py` pulls these strings out for you.
- **The controller ("Micom") messages:** a small separate processor handles buttons, power, the sound path and reverse gear, and sends short messages the main software reacts to. If the unit keeps a debug log, pressing a button and reading the log is the fastest way to learn these.

A disassembler (Ghidra reads MIPS little-endian) turns the above from guesses into facts. **Read before you write** — almost every specific in the case study came from reading, not trial and error.

## Step 2: find a door that already exists

In order of safety:

1. **An optional plugin.** Some programs try to `LoadLibrary` an extra module at startup and simply carry on if it is missing. Dropping in that one file changes nothing else and is ignored if it is broken or absent. This was the door on our unit. Find it by searching the main media program for `LoadLibraryW` targets that do not exist on the unit.
2. **An unused slot.** The conductor may know a source or screen type that this market's car doesn't use (an extra viewer, a dead input). Registering as that can hand you a managed screen.
3. **An empty place in a menu.** A fixed grid of buttons with a blank cell can hold a window of your own, laid exactly over the gap.

**Prefer adding a file to replacing one.** A missing or broken *added* file leaves the unit stock. A broken *replacement* of a factory file can stop the program that draws your only way back in — a one-way trip.

## Step 3: test it without writing to the unit

Windows CE matches an already-loaded module by file name only, so a program on your USB stick can load your plugin DLL from the stick and then start the factory software, which then finds your module already in memory. That lets you try the whole integration with **nothing written to the unit's storage** — a power cycle is a full undo. Do all your learning this way; install only once it is boringly reliable.

## Step 4: adjusting what the factory sees, safely

To make your source behave like a real one you sometimes have to change what a factory function returns or what a controller message says — for example to report "connected" or to correct the active-source name. The safe way is to change it **in the writable, per-process memory of the running program** (for instance an entry in a loaded module's import table), never by editing a file on disk. That change lives only while your plugin runs and vanishes on the next start.

Finding *where* to make such a change means locating the exact slot in a disassembler **on your own unit's binaries**. The addresses are different in every software version. This repository does not ship the ones from our unit on purpose: on a different version they point somewhere else and can break the unit. Derive yours; never paste someone else's.

## Step 5: the rules that keep the car usable

- **Camera first.** When reverse gear comes in, get your picture off the screen immediately, and never use the display layer the camera uses. If your program hangs, something else must force it off.
- **Be polite with audio and buttons.** Take a resource only while it is yours, and give it back when your program ends.
- **Stay below the system popups.** The volume and climate overlays must remain visible over your screen.

## Step 6: starting with the car, and a safe mode

When you finally install (one small file plus your program on a writable partition), make the start self-healing:

1. At each start, note "running", check your files are intact, then start.
2. When the car switches off, note "ended well".
3. If a start finds the note still says "running", last time ended badly — stay out of the way this once and let the car be plain factory, then try again next start.

That way a crash costs one start, never a dead unit. The system partition is usually write-protected; lift it for the single install write, write, read back and compare, then protect it again. Keep a USB-stick path to switch your software off or remove it.

## The honest summary

Steps 1–4 are reading and reversible testing — spend most of your time there. Step 6 is the only irreversible part, and it needs a way back planned before the first write. If any step would replace a factory file, flash firmware, or touch the controller, stop: those are the moves that brick a unit.
