# How it was done on a 2015 Hyundai Santa Fe Sport

This is the story of one unit: how we got in, how the CarPlay button got into the factory menu, and how our program starts. **It is an example to learn from, not a recipe.** Names, codes and messages come from one software version. On another unit, even from the same maker, they can be different, and trying them blindly can cost you the radio or the backup camera. Read [SAFETY.md](SAFETY.md) first.

| | |
|---|---|
| Unit | Factory 8" navigation unit, "AVN G3" by Hyundai Mobis |
| System | Windows CE 6, Korean shell |
| Processor | Alchemy Au1300, 32-bit MIPS, 792 MHz |
| Screen | 800x480 |
| Software | `DM.USA.SOP.14.109` |
| CarPlay | Carlinkit CPC200-CCPA dongle in the car's USB port |

## 1. The hidden menu and the Windows desktop

**Engineering menu**
1. Engine on. Press **SETUP** and open **System Update**. Do not touch Update or Reset there.
2. Tap the empty area in the **top right corner 3 times**, **top left 3 times**, **top right 2 times**.

**Desktop**
1. In the engineering menu, open the tab **Debug1**.
2. At **Window Mode**, tap **GO**. The Windows taskbar appears at the bottom.
3. Tap **Start** (시작), the first entry **Programs** (프로그램), then **Windows Explorer** (Windows 탐색기). That is the only program in there.

**Leave these alone:** "Touch Calib > Run" on the same page (a bad calibration makes the touch screen useless), everything on the "System" tab, and "Suspend" (일시 중단) at the bottom of the Start menu, which blanks the screen. In Explorer, the X in the toolbar means **Delete**.

A USB stick (MBR, FAT32) shows up as `DiskB`. A double tap on a program starts it. Unsigned programs were accepted.

**The catch:** opening Explorer ends most of the factory's software, so there is probably no backup camera until the car has been off and on again. That is fine for tests in a parked car, but not for daily use.

## 2. Who does what in there

Copying `\DiskA\Application` to the stick and reading it on a computer showed this:

| Program | Job |
|---|---|
| `ModeManager.exe` | The conductor. Starts the others, decides who gets the screen, hands out the messages of the controller |
| `mmMedia.exe` | Radio, media, phone, setup, and the engineering menu too |
| `Navi.exe` | The map |
| `Volume.exe`, `OSD.exe`, `Popup.exe` | The bars and messages on top of everything |
| `VoiceHandler.exe` | Voice control |
| The controller ("Micom") | A small processor of its own: buttons, power, sound path, reverse gear |

The controller sends short messages: device, length, command, data. `ModeManager` passes them on as `WM_COPYDATA`. The unit's own debug logs were the best teacher here, because they print many of these messages. The most useful ones:

| Message | Meaning |
|---|---|
| `E0 .. 14 <source>` | this source plays now: `71` radio, `C0` AUX, `C5` My Music, `C9` Bluetooth |
| `E0 .. 1B <screen>` | show this kind of screen: `02` map, `03` media, `0E` camera, `11` media menu |
| `E0 .. 95 <bits>` | bit 0 headlights, bit 2 reverse gear |
| `E0 .. 15 00` | the car is being switched off, about 5 seconds left |
| `C5 .. 52 01` / `00` | next / previous track |
| `EB .. 71` / `70` | voice button, short / held |
| `C9 .. 13` / `15` | answer / hang up |
| `AD .. 59 01` | something was plugged into the USB port |

## 3. The door: a plugin nobody ships

The first plan was to replace `LibAUX.dll`, the smallest of the media program's DLLs. **That would have been a trap.** The engineering menu is drawn by the same media program. If the replacement hadn't loaded, the only way back to Explorer would have been gone.

Reading `mmMedia.exe` turned up something much better. At start it tries to load an optional plugin, and it doesn't mind if the file is missing:

- The file: `/DiskA/Isv/MatMessage.dll`. The folder doesn't exist on the unit.
- For every window message it calls the plugin's function `MatM_WndProc`, **before** it handles the message itself, on the thread that draws the screens.

So one additional file is enough, and nothing of Hyundai's gets changed. The smallest plugin looks like this (`KIND=dll`, `ENTRY=DllEntry`, `EXPORTS="MatM_WndProc"` in `build.cfg`):

```c
#include "wince.h"

void MatM_WndProc(MSG *m) {
    /* 0xB003: a message of the controller has arrived. LibComm.dll's lCommGetProtocol(m->lParam >> 8 & 0xff) returns its bytes,
     * and they can still be changed at this point */
}
BOOL DllEntry(HINSTANCE inst, DWORD reason, LPVOID reserved) { return TRUE; }
```

**Trying it without writing anything:** Windows CE recognizes a DLL that is already loaded by its file name alone. A test program on the stick loaded our `MatMessage.dll` from there and then started the factory's software again. The media program asked for its plugin and got ours. After the next start of the car, everything was as before.

`Popup.exe` has the same door, so the plugin first checks which program it is in and does nothing anywhere else.

**The risk:** a missing or broken file is ignored, but a plugin that loads and then crashes takes the media program with it. Once it is installed, that would happen at every start.

## 4. The CarPlay button

The media menu has room for eight buttons and uses seven. Its buttons are compiled in, so there is no list to add one to. The eighth one is simply **a small window of ours, lying exactly on the empty spot**:

- The plugin asks the media program which page is up, with functions that its DLLs offer anyway (`lGuiUGetActiveFormID`, `lSystemGetMainDispMode`), and tells our program.
- When the media menu is up, our program shows its little window. It reads the background from the screen first, so the button blends in.
- When the page changes, the window disappears before the next page is drawn.

To the driver it looks like it has always been there. AUX and all other buttons keep working.

## 5. What happens after a tap

The media program and the controller only know their fixed sources, and "CarPlay" isn't one of them. So CarPlay **borrows two things**:

1. **The sound path of "My Music"**, the unit's own music player. It is the path for sound that comes from software, and the controller switches to it even without any music on the unit. AUX didn't work: with an empty socket, the controller never answered.
2. **The AUX page**, because there is nothing on it. The plugin changes the controller's answer from "My Music is on" to "AUX is on" before the media program reads it. It shows its AUX page, and our window lies on top.

The benefit: for the factory's software this is a normal source. Radio, map, phone and volume keep working, and leaving CarPlay works with the normal buttons.

Three small lies were needed so that nobody notices, all of them in the memory of the running media program (its lists of imported functions), never in a file:
- The controller wants a confirmation of the source it named. It has to get the real one, otherwise it repeats itself every two seconds.
- The media menu must not show AUX as active while CarPlay plays.
- The dongle must not be mistaken for a broken memory stick, see below.

**Our picture sits above the media program but below the factory's popups**, so the volume and climate bars stay visible. On reverse gear it gets out of the way at once. If our program hangs and doesn't, the plugin ends it.

## 6. How the program starts with the car

Installed are one tiny DLL in the plugin's place and a folder with the real files on the partition for the unit's logs. The system partition is write protected. The installer lifts that for a moment, writes the one file, reads it back, compares it, and protects the partition again.

At every start of the car:
1. The media program loads the tiny DLL. It writes the note "running", checks that all files are complete, and loads the real plugin.
2. The plugin starts the CarPlay program and watches it. If it crashes, it starts it again, three times at most.
3. When the car is switched off, the note changes to "ended well".
4. **Does the note still say "running" at the next start?** Then something went badly wrong last time. Everything stays plain Hyundai once, and the start after that tries again.

A USB stick with our program on it brings up a page for updating or switching off. Removing it leaves nothing behind (checked in the simulator, not in the car).

## 7. The rest, in short

- **USB:** the unit uses a USB stack from another company (Jungo) instead of Windows CE's own. Our driver joins it while the system is running, without a registry entry.
- **The dongle lost its power every 45 seconds.** The media program took it for a memory stick, gave up after 43 tries and reported "cannot use it", and the controller cut the power. The plugin now holds back the "something was plugged in" message when it is our dongle. Real memory sticks still work.
- **Video:** the unit has a video chip, but it can't do the 8x8 transform that CarPlay's stream uses. The decoder in this repository runs on the main processor instead. The chip's scaler still helps: it converts the colours and puts the picture on a video layer.
- **Sound:** there are two sound chips. The microphone is on the second one. According to the driver's code, whatever plays on that one gets mixed over the current source by the amplifier. The factory's navigation speaks that way, and so do CarPlay's directions while the radio is on.
- **Voice button:** `ModeManager` hands it only to the voice program. It keeps one window per device number, and a program registers with a short message. While a phone is connected, a small window of ours is registered, keeps the voice button for Siri and passes on everything else.

## 8. What went wrong, and what it taught us

| What happened | The reason | The lesson |
|---|---|---|
| We planned for ARM | It was MIPS | Look at the files before you choose tools |
| No picture from the video chip | A video layer was hidden, and the chip couldn't read the stream | Two faults can look like one |
| The map crashed after a restart of the factory's software | Ended programs don't give back video memory on this unit | Only a problem of our test setup, a normal start doesn't have it |
| The AUX page appeared, ours was behind it | The factory's window was in the foreground | Check what is really on top, don't assume |
| The microphone recorded silence | Wrong sound chip | See which one the factory's own voice program opens |
| Everything passed in the simulator, the voice button did nothing in the car | The simulator sent the button to the wrong program | Build the simulator from what you have read, not from what seems logical |

It took eleven rounds in the parked car. The first ones only read, writing to the unit was saved for the very end.

## 9. Finding the same things on your unit

1. **Search the programs for names of DLLs that don't exist on the unit.** That is how the plugin door was found. `peinfo.py --imports` and a search for `.dll` in the text of a program are a good start.
2. **Find out what draws the menu you depend on**, and never touch that program's files.
3. **Read the unit's own logs**, if it writes any. Press a button, note the time, look what was logged. (And never share those logs.)
4. **Look for free space:** an empty spot in a menu, an unused source, a partition with room.
5. **Test in memory first.** Everything above ran from the stick, without a single write to the unit, until it was solid.
