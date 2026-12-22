# Reaching a USB device (the CarPlay dongle)

A Carlinkit-style dongle is a USB device. It does Apple's authentication inside itself; your code only moves bytes to and from it over USB. The protocol is in [../docs/CARPLAY.md](../docs/CARPLAY.md) and the message builder in `carplay/cpproto.c`. This note is about the harder half: getting a pipe to the device on the unit.

## Learn the dongle on a computer first

Before any car work, get to know the dongle on your laptop, where mistakes cost nothing. It appears as USB vendor/product `1314:1520` or `1314:1521` with one bulk IN and one bulk OUT endpoint. The open-source projects **node-CarPlay** (`rhysmorgan134/node-CarPlay`) and **pycarplay** (`electric-monk/pycarplay`) already drive it; running one of them, or a short `pyusb` script, shows you the greeting sequence, the heartbeat, and the video and audio framing in practice. Everything in `carplay/cpproto.c` matches what those projects do. This is ordinary interoperability with a device you own.

## On the unit: the standard Windows CE way

Windows CE 6 has a documented USB Host stack. A **USB client driver** is a DLL the USB host loads when a matching device is attached. The shape:

- You register interest (by vendor/product or by interface class) so the host calls your `USBDeviceAttach` when the dongle appears.
- The host hands you the device and its pipes. You open the bulk IN and bulk OUT pipes and use `IssueBulkTransfer` (or the `Transfer` functions the host exposes) to read and write.
- A read loop pulls frames from bulk IN; a few writes send the greeting and heartbeats on bulk OUT.

The Microsoft documentation for "Windows CE USB Host Client Drivers" (`USBDI`, `USBInstallDriver`, `USBDeviceAttach`, `OpenPipe`, `IssueBulkTransfer`) is the reference. These are standard entry points, not anything specific to one unit.

## When the maker shipped a different stack

Some units replace Microsoft's USB stack with a third-party one (ours used a stack from another vendor, so the standard client-driver registration did not apply). You find this out by looking:

- `samples/sysinfo` lists the active drivers and their registry keys.
- The driver DLLs in the unit's files, read in a disassembler, show the registration function a driver must call and the structure it must fill in. That is how you learn to attach to a non-standard stack.
- A stream-interface driver (one that exposes a name like `XXX1:`) can be registered at runtime with `RegisterDevice`, without a registry change — useful for testing without writing to the unit. Our project did this; the details were specific to that unit's stack and are not in here, because yours will differ. The method is: read the stack, find how a client attaches, mirror it.

**This is kernel-adjacent code.** A mistake can wedge the unit until a power cycle, and in rare cases worse. Do the dongle-on-a-laptop work first, keep the on-unit driver as small as possible, and test from a USB stick so a power cycle is your undo.

## The two ends meet

Once bytes flow both ways, the rest is the protocol in `../docs/CARPLAY.md`: send the greeting, keep the heartbeat, decode the video (`decoder/`), play the audio, send touches back. `carplay/cpproto.c` builds every message you need to send.
