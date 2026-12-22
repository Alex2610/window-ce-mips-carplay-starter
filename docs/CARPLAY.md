# CarPlay through a dongle

CarPlay needs an authentication chip from Apple on the car's side. A Carlinkit dongle (CPC200-CCPA and relatives) has one and does all of Apple's part. To your program it is a USB device that sends pictures and sound and takes touches. **Leave the dongle's own software alone**, there is no need to change anything in it.

`carplay/cpproto.c` builds the messages. What is missing is the way to the USB port, see below.

## The conversation
USB device `1314:1520` or `1314:1521`, one bulk endpoint in each direction. Every message starts with 16 bytes: `0x55AA55AA`, length, type, type inverted.

1. Send the 11 messages of `cp_startup()`, about 20 ms apart. Until it is greeted, the dongle restarts itself every 13 seconds or so.
2. Send `cp_heartbeat()` every 2 seconds, and command 1002 (connect) once after a second. No phone after 15 seconds? Command 1012 opens it for pairing.
3. `PLUGGED` says that a phone is there, `VIDEO` and `AUDIO` follow.
4. Touches: `cp_touch()` with 14 = down, 15 = move, 16 = up, and both coordinates from 0 to 10000.

## Video
- 20 bytes of header, then H.264: 800x480, High profile, CABAC, 8x8 transform, no B pictures, one slice per picture. Full range colours, BT.601 matrix.
- Command 12 asks for a picture that stands on its own. Send it at the start, after every gap, and every few seconds.
- About 1 of 100 pictures arrived with a wrong last byte. `h264_single()` tells the decoder to repair that instead of throwing the picture away.

## Sound
12 bytes of header (format, volume, stream), then samples. 13 bytes in total is an announcement instead.

| Format | Sound | | Announcement | Meaning |
|---|---|---|---|---|
| 1, 2 | 44100 Hz stereo | | 4 / 5 | phone call begins / ends |
| 3 | 8000 Hz mono | | 6 / 7 | directions begin / end |
| 4 | 48000 Hz stereo | | 8 / 9 | Siri begins / ends |
| 5 | 16000 Hz mono | | 10 / 11 | music begins / ends |
| 6 | 24000 Hz mono | | 12 / 13 | ringing begins / ends |
| 7 | 16000 Hz stereo | | | |

The microphone goes back as 16000 Hz mono with the header of `cp_mic()`, while a call or Siri is on.

## Useful commands
3 from the dongle: the car icon was tapped. To the dongle: 5 Siri, 16 night, 17 day, 201 play, 202 pause, 204 next, 205 previous, 300 answer, 301 hang up or decline.

## The USB port
Windows CE normally offers USB devices to a client driver, a DLL with `USBDeviceAttach`. Your unit may have a different USB stack: ours had one from another company, and our driver for it contains addresses of that exact version, so it isn't in here. `sysinfo` lists the active drivers, that's where to start looking.

It helps to get to know the dongle on your computer first, for example with [node-CarPlay](https://github.com/rhysmorgan134/node-CarPlay).

*All of this was observed with one CPC200-CCPA, firmware 2025.10.15. Others may differ.*
