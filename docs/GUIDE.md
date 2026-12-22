# From nothing to an app of your own

This is the order that worked. Each step answers one question, and the answer decides what comes next. How each step looked on a real unit is in [CASE_STUDY.md](CASE_STUDY.md).

## 1. What do you have?
Find out how to get to a desktop or a file manager on your unit. That is different for every maker. Search for your model together with "engineering mode" or "dealer mode". [The one of our unit](CASE_STUDY.md#1-the-hidden-menu-and-the-windows-desktop) shows what to expect.

Then copy a few programs to a USB stick and look at them on your computer:

```bash
python3 tools/peinfo.py FOLDER
```

This tells you the processor. `--imports` shows which DLLs and functions a program needs, `--exports` what it offers. [Ghidra](https://ghidra-sre.org) (free) can read the code itself, as MIPS, 32 bit, little endian.

## 2. Does the unit run your code at all?
Start `hello.exe` from the stick. It writes `hello_report.txt` next to itself. The file counts, not the message box: that one may be hidden behind the factory's screen.

**Nothing happens, or an error?** Some units only start signed programs. Compare your file with one of theirs using `peinfo.py`: processor and system version should match (`celd.py` has `--osver` and `--subver`).

## 3. What is on the unit?
Put `sysinfo.exe` and `hello_dll.dll` into the same folder and start `sysinfo`. The report lists memory, disks, drivers, running programs and sound formats, and says whether your own DLLs load. Nothing gets changed.

## 4. Draw something
`samples/window` is the skeleton: one window, one button, a way out. Copy the folder, rename it, build it with `./build.sh YOURNAME`.

**You need a function that isn't in `include/wince.h`?** Declare it there and add its number to `ordinals/coredll.dll.txt`. The numbers in there come from one Windows CE 6 unit. They are meant to be the same everywhere, but check them if you have the DLL as a file: `peinfo.py --ordinals`. The same command makes a list for any other DLL, so you can use that one too (`IMPORT_DLLS` in `build.cfg`).

## 5. Video
`play264` plays `test.h264` from its own folder and measures the time per picture. Make a test video with `decoder/test.sh` and copy `build/video/pattern.h264` next to the program as `test.h264`.

- **The checksum in the report must match** the one `decoder/test.sh` printed. Then the decoder works correctly on your processor.
- **Speed:** an Au1300 with 792 MHz needed about 11 ms for an ordinary 800x480 CarPlay picture and 27 ms for a busy one, decoding only. Turning the colours and drawing with GDI comes on top. If that is too slow, look for a video layer or a scaler in your unit's display driver. That made the difference in our case.
- The decoder needs a **MIPS32** processor. It handles pictures up to 800 pixels wide, no B pictures, CABAC only. That is what a CarPlay dongle sends, but not every video file.
- Your unit's own video chip may be faster. Try it first, if you find out how to use it. Ours couldn't decode this kind of stream (High profile with the 8x8 transform).

## 6. Living next to the factory's software
This is the hard part, and it is different on every unit. What helped:

- **Read before you try.** Find out which program owns the screen, how the programs talk to each other, and who tells them about buttons and reverse gear. The unit's own debug output is worth gold.
- **Look for a door that is already there.** Some programs load an optional plugin at start and don't mind if it is missing. Adding a file is much safer than replacing one. [This is how we found ours](CASE_STUDY.md#3-the-door-a-plugin-nobody-ships).
- **Keep the plugin tiny and put your app into a program of its own.** If your app crashes, the factory's software doesn't even notice.
- **The camera comes first.** When reverse gear is in, get off the screen at once. If your program hangs, something else has to end it.
- **Be polite about buttons and sound.** Take only what is yours right now, and give it back when your program is gone.
- **Think about a bad start before you install anything.** A rule that worked: write down "running" at the start and "ended well" at the end. If the last run didn't end well, stay out of the way once. That way a crash never costs more than one start.

## 7. Rehearse at your desk
`tools/cerun.py` runs a program on your computer, with taps (`--tap`) and a picture of the screen (`--png`). After a crash it names the function. It imitates only about a hundred Windows functions, and it says so when one is missing. Each new one is a few lines of Python.

Our project grew a much bigger one that ran the factory's real programs. It saved many trips to the car, and it was wrong exactly where we had guessed instead of read. **Whenever the unit behaves differently from your simulator, fix the simulator first.**
