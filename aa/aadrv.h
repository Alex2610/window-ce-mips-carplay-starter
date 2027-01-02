/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aadrv.h: what aadrv.dll (device AAD1:) understands. All numbers are 32 bit */
#ifndef AADRV_H
#define AADRV_H
#define AAD_VERSION  0x00222000     /* -> version */
#define AAD_THIS     0x00060000     /* the version that belongs to this program */
#define AAD_CHECK    0x00222004     /* -> AadCheck. Is this the USBware that we know? Changes nothing */
#define AAD_REGISTER 0x00222008     /* -> rc. Only works after a good AAD_CHECK */
#define AAD_STATE    0x0022200C     /* -> AadState */
#define AAD_CONTROL  0x00222010     /* 8 bytes setup + data -> rc + data (only for AOA requests 51, 52, 53) */
#define AAD_OUT      0x00222014     /* data (1 to 4096) -> rc, bytes sent */
#define AAD_IN       0x00222018     /* length (up to 4096), timeout in ms -> rc, bytes, data */
#define AAD_RELEASE  0x0022201C     /* stops transfers and gives the pipes back, while the phone is still connected */
#define AAD_LOG      0x00222020     /* -> count, then 24 entries of AadProbe */
#define AAD_DIAG     0x00222024     /* 1 = also ask the port, 2 = wake USBware's event thread -> AadDiag. For the case that a disconnection does not arrive */
#define AAD_KICK     0x00222028     /* -> AadKick. Look at the running transfers; when the controller has finished one and USBware did not notice, let it look again */
#define AAD_BLOCK 4096
#define AAD_TIMEOUT_OUT 5000
#define AAD_LATE 0x0C               /* USBware: nothing came in time */
#define AAD_GONE 0xFFFF0010u        /* own error numbers: phone not there, */
#define AAD_BUSY 0xFFFF0011u        /* a transfer in this direction is running, */
#define AAD_NOREQ 0xFFFF0012u       /* no request object, */
#define AAD_REFUSED 0xFFFF0013u     /* not allowed */
enum { AAD_NOTHING, AAD_PHONE, AAD_ACCESSORY };                   /* AAD_PHONE: still in its normal mode, claimed through its MTP or ADB interface */
typedef struct { unsigned ok, ops[3], bad, found; } AadCheck;     /* bad: address of the first instruction that differs, found: what is there */
typedef struct { unsigned kind, change, attaches, detaches, ep_in, ep_out, rc_in, rc_out, ids, busy, registered; } AadState;       /* change: counts every attach and detach */
/* port: status (low half) and changes (high half) as USBware last saw them, live: the same asked now. pflags: 1 child asleep, 2 port suspended.
 * hub: running, asleep, active children (one byte each). bus: 1 = event thread may be woken, 2 = event waits for it. sleep: controller suspended.
 * child, driver, ctl: device on the port, its driver tree, its control requests under way */
typedef struct { unsigned known, number, port, live, live_rc, pflags, hub, bus, sleep, child, driver, ctl, hook, woken; } AadDiag;
/* state: 0 nothing is running, 1 the controller is at it, 2 it has finished and USBware does not know it yet. token: the controller's own word about it, bit 7 = still active,
 * bits 16 to 30 = bytes that are missing. saved: transfers that only ended because of AAD_KICK. [0] = out, [1] = in */
/* linked: transfers that USBware had handed over and the controller had lost, handed over again. queue: what the controller's queue said the last time that a write stood still for
 * three calls: transfer it works on, next one, its token (bit 7: it is trying, so the phone refuses; bit 6: stopped), address of the transfer that should run */
typedef struct { unsigned state[2], token[2], saved[2], linked[2], stood, queue[4]; } AadKick;
#define AAD_SEEN 24
typedef struct { unsigned ids, ifnum, cls, eps, score; } AadProbe;                /* ifnum -1: asked about the whole device, then cls and eps are 0 */
#endif
