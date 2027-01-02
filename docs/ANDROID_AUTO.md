# Wired Android Auto on a Renault MediaNav Evolution

> **No longer developed. Use [MN2-auto](https://github.com/Alex2610/mn2-auto) instead.** It continues this project: the same Android Auto and CarPlay over the cable, with one installer and one button that recognises the phone. It works without USB debugging (confirmed in the car) and can replace the Android Auto installed from here. It is still a test version, tried in one car: see its table. What is here stays as it is, for reference. Restart the unit when you change from one to the other.

> **Development version (25), less stable.** It adds the microphone for the assistant and does not need USB debugging. It has only been tried briefly in one car, no long session yet. For everyday use take the stable version 20, [branch `android-auto`](https://github.com/Alex2610/window-ce-mips-carplay-starter/tree/android-auto/docs/ANDROID_AUTO.md).

*[Italiano](ANDROID_AUTO.it.md)*

Android Auto over the USB cable, without a dongle, as a program that is started from a USB stick. **Experimental: picture, touch and music work over the cable on one car. Some things are still missing.** Read [SAFETY.md](SAFETY.md) first.

Tested on one car only: Renault Clio IV, MediaNav Evolution, software **9.1.3** (Windows CE 6, MIPS Au13xx, 800×480, one USB port, Jungo USBware stack), with a Samsung Galaxy S25.

> **Only in a parked car.** The program always tells the phone "the car is parked", so Android Auto does not apply its limits for driving.

## Status (2 January 2027, version 25, development)

| Part | State |
|---|---|
| USB connection, switch to accessory mode | Works in the car |
| Unplugging is noticed, the USB stick works again afterwards | Works in the car |
| TLS and certificate | Accepted by the phone |
| Video, 800×480 | Works in the car, no decoder errors. In version 15, with music, the delay grew up to 3 seconds and pictures were lost. Version 16 keeps back the answers that let the phone send too much, sends in a thread of its own and decrypts faster: in the car the delay is almost gone |
| Damaged data that arrives | Found and repaired, all of them (37 in the longest session). The original project saw the same fault on another unit |
| Stable connection | Works in the car since version 10: one session of 5 to 10 minutes, 145 MB, 13,321 writes, none of them stuck. Before, sessions ended after 3 KB to 4.5 MB |
| Touch | Works in the emulator. In the car touches were sent and followed by new pictures |
| Sound over USB | Heard in the car with version 15, with interruptions. The program chooses the Bluetooth source, lifts the unit's media mute, plays on the first sound device and puts the old source back at the end. Only if MicomManager reports version 9.1.3.0210. Version 16 collects 250 ms of sound before it plays. Announced as spoken directions, sound is heard too (`samples/aa_sound`), and the radio is silent meanwhile |
| Spoken directions | Heard in the car while the phone is the source. Since version 19 the radio stays on until the phone plays music. When the phone speaks, the unit is told so as its own navigation does it: the radio is silent meanwhile and comes back. If somebody chooses another source while the phone plays, the phone is told to pause. Works in the car |
| Keys on the steering wheel | Since version 20 the factory menu itself changes to Bluetooth: the program sends it the message of the source key, nothing else. The menu then knows the source, so the source key goes back to the radio and next/previous go to the phone over Bluetooth. The phone has to be connected over Bluetooth too. Without it the program changes the source as before and the keys do not work. Works in the car |
| Installing in the unit | Done in the car: all files written, ten factory programs compared and unchanged |
| Floating button at power on, without a stick | Works in the car |
| Rear camera | Works in the car: the button and Android Auto make room for it |
| A second session without switching the unit off | Works in the car |
| Microphone | Works in the car, tried briefly. When the phone wants to listen, the unit is asked for its assistant mode with the message that the factory menu sends for Siri. That switches the microphone on without a call. It is read from sound input 1 (16000 Hz, telephone quality), sent to the phone, and switched off afterwards, after two minutes at the latest. During a call nothing is touched. Input 2 is the sound of a call and is never opened: whoever holds it before a call takes the microphone away from the call |
| USB cable | Use a good, short data cable. With one cable the unit switched its USB port off after an error (port status 0501 instead of 0503) after one to fifty seconds, when the unit's own programs were running. With another cable this was not seen in short tests |
| Without USB debugging | The driver recognises the phone by its file transfer interface (MTP), too, and never takes an iPhone. Taken from MN2-auto, where it works in the car with a Samsung Galaxy S25. This program with it: emulator only so far |
| The connection breaks | The program takes it up again by itself, in about ten seconds: seen in the car |

## In the unit's memory, with a floating button

The English program calls the uninstaller `aa_remove.exe` and the check report `aa_check.txt`; both uninstaller names work in both languages.

`aa_button.exe` started from the stick offers to copy Android Auto to `\Storage Card4\AndroidAuto`, and later to update or remove it. It writes only in that folder and asks first. Started from there it shows a small button above everything: a tap starts Android Auto, which waits for the phone. Drag it to move it, hold it for 3 seconds to close it. To have the button without starting anything by hand, put a copy of `aa_button.exe` named `ULC2_recovery.exe` next to the other files in the main folder of the stick: the unit runs a file of that name whenever a stick appears. Once the button is there, the stick can go.

For a button that appears at power on, without a stick, `aa_button.exe` offers to write one more file: `\Storage Card\iTaskMgr.exe` (2.5 KB, `samples/aa_boot`). According to its code, `ULC_launcher.exe` of software 9.1.3 runs a file of that name at power on, and the factory left it empty. It hands over and ends at once, so it does not hold up the unit. After five starts in a row that did not last, the button stays away until it is installed again. A file of that name that is not ours is never touched. Confirmed in the car: the button appears at power on.

**Uninstalling:** a copy of `aa_button.exe` named `aa_remove.exe`, started from the stick, removes the folder and `iTaskMgr.exe` after a question. It removes only files that we wrote.

**Nothing is overwritten.** New files are created with `CREATE_NEW`, which Windows refuses when the name exists. On an update, only our own files are deleted first, recognised by the checksums in `installati.txt`. If the folder or `iTaskMgr.exe` is not ours, nothing is written there. Installing and uninstalling read ten factory programs before and after, compare their checksums and write the result to `aa_check.txt` on the stick.

From there `aa_run.exe` ends by itself when the phone goes, gives up after ten minutes without a phone, has no time limit while a phone is connected, and leaves `aa_report.txt` in that folder. The phone is told that the car is parked at all times, so its own limits while driving do not work: do not operate it while driving.

While the rear camera is on the screen (window `RVC WND`), Android Auto and the button hide themselves, and the music goes on. Confirmed in one car: check it in yours with the car standing before you rely on it.

## Still to do

1. A session of 30 minutes or more without a loss, with a report.
2. Long sessions with the microphone version.
3. Live next to the factory software: volume, calls, switching off.
4. The real driving state of the car.

## The certificate

The phone only accepts a head unit with a certificate from Google's chain. `aa_run` needs `aa_cert.pem` and `aa_key.pem` next to the program. **They are not in this repository, and please don't add them:** `.gitignore` keeps them out. With a pair you make yourself `aa_usb` works, and `aa_run` stops at the TLS handshake.

## Build

```bash
XFLAGS="-DAA_ENGLISH" ./build.sh aadrv aa_run aa_button aa_boot aa_usb aa_sound play264
```

Without `-DAA_ENGLISH` the program is Italian. The texts are side by side in the sources, as `TR("italiano", "english")`.

For the stick, copy `build/aa_button.exe` twice more, as `ULC2_recovery.exe` and as `aa_remove.exe`. All of it goes into the main folder of the stick: `aadrv.dll`, `aa_run.exe`, `aa_button.exe`, `aa_boot.exe`, the two copies and your two PEM files. If you use [MN2-alt-launcher](https://github.com/Alex2610/MN2-alt-launcher), it needs the name `ULC2_recovery.exe` too: keep a copy of yours.

The files are in `build/`. Values you can change with `XFLAGS="-D..."`: `AAP_DPI=140`, `AAP_VIDEO_UNACKED=1`, `AA_MINUTES=30`, `AA_NO_SOUND`, `AA_SOURCE=5` (`-1` leaves the sound source alone).

## Test

Rules: car parked, engine running (outdoors) or a battery charger, **switch the unit off completely and on again before and after every test**. A driver stays loaded until then, and the program refuses an old one.

| Program | Changes the USB state | What it shows |
|---|---|---|
| `play264.exe` | no | Is the decoder right and fast enough? |
| `aa_usb.exe` | **yes** | Does the phone switch to accessory mode and answer? Needs no certificate |
| `aa_run.exe` | **yes** | Everything |

1. Put the program, `aadrv.dll` and, for `aa_run`, the two PEM files in one folder on the stick, and start the program from there. It copies itself to `\Temp`.
2. Remove the stick when it says so. **Wait** until it asks for the phone.
3. Connect the phone, unlocked. USB debugging is not needed. If nothing opens, choose "File transfer" in the USB notification of the phone, unplug it and plug it in again.
4. To leave, hold the top left corner for 3 seconds.
5. Unplug the phone when asked. After `END`, put the stick back **before you switch off** and wait for `Report copied to the stick`.

`aa_report.txt` is the report. `aa_dump.bin` holds the last encrypted data of a session that broke. Keep both to yourself or look through them before you share them.

## What the report says

| Line | Meaning |
|---|---|
| `USBware recognised: 0` | Other software version. Nothing was touched |
| `driver in memory, version` | An older driver is still loaded: switch off and on |
| `TLS, handshake failed` | Certificate refused, or no common cipher suite |
| `REPAIRED at byte` | A block arrived damaged and was corrected; which bits changed |
| `damaged blocks, used anyway` | Damaged blocks of video or sound that could not be repaired |
| `USB write, result: c` | A write ran out of time (5 s) |
| `controller queue, state` | The controller's queue token. Bit 7 set: it is trying, the phone refuses |
| `writes not a multiple of 4` | Should be 3, all at the beginning |
| `... s: arrived ... shown ...` | One line for every 10 seconds: pictures that arrived and were shown, KB of video and of everything, time for decoding and for the screen |
| `from touch to picture` | Time from a touch to the next picture that arrived after it |
| `disconnection received` | The unit noticed that the phone was unplugged |

## What we learned about USBware 9.1.3

All addresses belong to this one version. The driver compares the first instructions of every function it uses and does nothing when one differs.

**The lock.** USBware lets one thread work at a time (semaphore at `0xC0AFBDD4`). Code from outside has to call `0xC09BB31C` before and `0xC09BB33C` after, on every way out. USBware's own waits (`0xC09B782C`, `0xC09B7768`) release the lock and *take it again*. Without the first call it stays taken forever after one synchronous transfer, the hub thread stops, and no device comes or goes until the unit is switched off. `probe`, `attach` and `detach` are called with the lock already taken. *Proven in the car.*

**Short reads** end with status `0x14` unless the request has flag 4.

**The spoiled byte.** Five damaged blocks out of five had one wrong byte: the first of the last, incomplete 32 bit word of the transfer. The likely reason is that the controller holds back that last piece until its memory is read, and the first read still sees the old value. For the data that arrives, the program finds the changed bits from the difference between the two GCM tags, repairs them and checks the whole block again.

The original project describes the same thing for its dongle, on a unit with the same kind of processor and USB stack: about 1 of 100 pictures arrived with a wrong last byte ([CARPLAY.md](CARPLAY.md)).

**Why the connection broke.** The same thing can happen to what we send. The phone cannot repair it, ends TLS and takes no more data: the controller's queue then stands at `80278c81`, active, in PING state, without errors. With this fault simulated in the emulator, version 9 stops the way it does in the car. Version 10 fills every encrypted message to a multiple of 4 bytes with an unknown protobuf field (2047), and gets through; in the car it ran for 145 MB without a stuck write. That fits, but the phone itself was never asked.

**Relaxed check.** A block of video or sound that stays damaged is used anyway, without its integrity check. That is a choice for a cable in your own car, not for a network. Control messages are never accepted like that. See `aa/tls/library/ssl_msg.c`.

## Checked on a computer

- The decoder gives the same pictures as ffmpeg on 12 videos and on two intact recordings of the phone.
- Protocol and TLS against a simulated phone, with 4 cipher suites.
- The real MIPS programs in an emulator with a simulated USBware: connection, session, touch, sudden unplugging, clean exit, damaged data, lost and refused transfers. The emulator setup for this is not in the repository, because it needs a copy of the unit's own code.

## Where things are

| File | What it is |
|---|---|
| `aa/aap.c` | Android Auto protocol |
| `aa/aa_tls.c`, `aa/tls/` | TLS 1.2, parts of Mbed TLS 2.28 with small changes |
| `aa/app.c` | Window, threads, video, sound, report |
| `aa/aadrv.h` | What the driver `AAD1:` understands |
| `samples/aadrv/` | The USB driver |
| `samples/aa_usb/`, `samples/aa_run/` | Cable test and main program |
| `samples/aa_button/`, `samples/aa_boot/` | Floating button, installer, uninstaller; start at power on |
| `aa/lang.h` | Italian and English texts |
| `decoder/` | H.264 decoder, now also with CAVLC and the stream's own colours |

If the connection breaks, the phone may know why. Right after it, without restarting the phone: `adb logcat -d`. It can contain personal data, so only share the lines about Android Auto.
