/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aa_kind.h: which USB interface belongs to a phone that Android Auto can use. Without anything of Windows, so that it can be tested on a computer.
 *
 * In its normal mode nothing is ever read from or written to the interface itself. Claiming it only keeps the phone with us while the three AOA requests go to the device as a whole.
 * So any interface will do, and USB debugging (the ADB interface) is not needed. A phone without it still offers MTP (file transfer), also when it is set to "charging only": that is what
 * Android itself does then. USBware 9.1.3 has no driver of its own for MTP.
 *
 * iPhones (05ac) have an interface of the same class. They must never be taken here: they belong to cpdrv and to the unit's iPod functions. */
#ifndef AA_KIND_H
#define AA_KIND_H
static int aa_maker(unsigned vid) {
    static const unsigned short v[] = { 0x04e8 /* Samsung */, 0x18d1 /* Google and many others */, 0x2717 /* Xiaomi */, 0x22b8 /* Motorola */, 0x12d1 /* Huawei */, 0x339b /* Honor */, 0x22d9 /* Oppo, Realme */,
        0x2a70 /* OnePlus */, 0x2d95 /* vivo */, 0x0fce /* Sony */, 0x1004 /* LG */, 0x0bb4 /* HTC */, 0x0b05 /* Asus */, 0x17ef /* Lenovo */, 0x2ae5 /* Fairphone */, 0x1bbb /* TCL, Alcatel */, 0x2e04 /* HMD, Nokia */, 0x0e8d /* MediaTek */ };
    unsigned i; for (i = 0; i < sizeof v / sizeof v[0]; i++) if (v[i] == vid) return 1;
    return 0;
}
/* ids: maker << 16 | product. cls: class, subclass, protocol. eps: number of endpoints. 0 not for us, 1 a phone in its normal mode, 2 the accessory (AAD_NOTHING, AAD_PHONE, AAD_ACCESSORY) */
static unsigned aa_kind(unsigned ids, unsigned cls, unsigned eps) {
    unsigned vid = ids >> 16, pid = ids & 0xffff;
    if (vid == 0x05ac) return 0;
    if (vid == 0x18d1 && pid >= 0x2d00 && pid <= 0x2d05) return eps == 2 && cls == 0xffff00 && pid != 0x2d02 && pid != 0x2d03 ? 2 : 0;
    if (cls == 0xff4201 && eps == 2) return 1;                                      /* ADB */
    if (cls == 0x060101 && eps == 3) return 1;                                      /* MTP. Cameras, too: they refuse the first request, and nothing happens */
    return cls == 0xffff00 && eps == 3 && aa_maker(vid);                            /* MTP as some makers describe it */
}
#endif
