# Reference notes

Background for building on a Windows CE head unit, written to be read by a person or an AI. They explain the ideas and the standard Windows CE interfaces, so you can find the right places **on your own unit**. They deliberately do not contain the specific addresses or hook offsets of the one unit this project was built on: those belong to one software version, they would be wrong on yours, and using them blindly can take out the radio or the backup camera.

- [windows-ce.md](windows-ce.md) — what Windows CE 6 on MIPS is, how programs are built and loaded, how to call the system.
- [usb.md](usb.md) — reaching a USB device such as a CarPlay dongle: the standard Windows CE host driver model, and what to do when the maker ships a different stack.
- [video.md](video.md) — getting a picture on the screen: the universal slow way and the fast hardware way.
- [integration.md](integration.md) — the hard part: running next to the factory software without breaking it.

Read [../docs/SAFETY.md](../docs/SAFETY.md) first, and keep it in mind the whole way.
