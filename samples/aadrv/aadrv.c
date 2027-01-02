/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aadrv: USB driver for Android Auto on a MediaNav Evolution (software 9.1.3) with the Jungo USBware stack. Stream driver AAD1: and class driver "aad".
 *
 * It claims two things: one interface of a phone in its normal mode (MTP or ADB, see aa/aa_kind.h), only to be able to send the three AOA requests that turn it into an
 * accessory, and then the accessory's own interface with one bulk pipe in each direction. USB debugging is not needed. Everything else is left to the unit's own drivers.
 *
 * THE ADDRESSES BELOW BELONG TO ONE SOFTWARE VERSION. AAD_CHECK compares things that are known about it, and nothing is touched before that was good.
 * USBware's code is never written to and no hardware register is touched. Of its data only kick() writes: one flag (as USBware does itself) and the queue head of a transfer
 * that the controller has lost, both in ordinary memory. Where they come from: docs/ANDROID_AUTO.md */
#include "wince.h"
#include "aadrv.h"
#include "../../aa/aa_kind.h"
#ifndef USBW_MOVE
#define USBW_MOVE 0                                     /* only for the test on a computer */
#endif
#define AT(a) ((a) - 0xC09B0000u + (USBW_MOVE ? USBW_MOVE : 0xC09B0000u))
#define KERNEL(p) (USBW_MOVE || ((p) >= 0x80000000u && (p) < 0xE0000000u))       /* can this be an address of the kernel? */
#define R32(p) (*(volatile u32 *)(p))
#define R16(p) (*(volatile u16 *)(p))
#define R8(p) (*(volatile u8 *)(p))

typedef u32 (*F1)(u32); typedef u32 (*F3)(u32, u32, u32); typedef u32 (*F4)(u32, u32, u32, u32); typedef u32 (*F5)(u32, u32, u32, u32, u32);
typedef void (*F8)(u32, u32, u32, u32, u32, u32, u32, u32);
#define usb_register   ((F5)AT(0xC09C0B9C))             /* (1, ops, name, context size, &handle), 0 = ok */
#define usb_open_pipe  ((F4)AT(0xC09C3B14))             /* (ifobj, endpoint, 1, &pipe), 0 = ok */
#define usb_abort      ((F1)AT(0xC09C4A30))
#define usb_release    ((F1)AT(0xC09C2E08))
#define usb_req_new    ((F1)AT(0xC09C334C))
#define usb_req_free   ((F1)AT(0xC09C342C))
#define usb_req_build  ((F8)AT(0xC09C34F8))
#define usb_req_run    ((F1)AT(0xC09C3DA8))
#define USB_CONTROL     AT(0xC09C462C)
/* (devobj, setup, buffer): waits up to 15 s, takes the length from the setup packet. The unit's own mass storage driver asks for the number of disks with it
 * (0xC09BD8C4, 0xC09BE28C). 0 = ok, 7 = no memory, 0x0C = timed out, 0x11 = refused by the phone, 0x13 = stopped */
#define usb_control    ((F3)USB_CONTROL)
/* THE LOCK. USBware lets one thread at a time work (semaphore at 0xC0AFBDD4). Whoever calls it from outside takes the lock first and gives it back afterwards, all
 * of the unit's own entry points do that. Its waiting functions (0xC09B782C, 0xC09B7768) give the lock back while they wait AND TAKE IT AGAIN: without the
 * first step it stays taken for ever after a transfer, the hub thread stops, and no device comes or goes any more until the unit is switched off.
 * probe, attach and detach are called with the lock already taken */
typedef void (*F0)(void);
#define usb_enter      ((F0)AT(0xC09BB31C))
#define usb_leave      ((F0)AT(0xC09BB33C))
#define usb_hub_stop   ((F0)AT(0xC09BB864))             /* the hub thread is between two jobs and waits; with the lock taken */
#define usb_hub_go     ((F0)AT(0xC09BB8AC))
#define usb_sleep      ((F1)AT(0xC09B7768))             /* ms: others may work meanwhile; with the lock taken */
#define usb_port_status ((F3)AT(0xC09EA858))            /* (hub, port, 4 bytes), 0 = ok */
#define usb_hub_event  ((F1)AT(0xC09EF374))             /* (hub): what USBware calls itself when a hub reports a change: the event thread looks at all ports */
#define usb_scan       ((F1)AT(0xC09F44F4))             /* (controller): work off what the interrupt noted at +0x24c, 0x40 = look at all transfers. 0xC09F463C calls it like this, with the lock taken */
#define HOOK            AT(0xC0AFBE0C)
#define UMASS_OPS       AT(0xC09FB648)

/* memory for transfers: whole cache lines, nothing else in them */
static u8 buf_in[AAD_BLOCK + 32] __attribute__((aligned(32))), buf_out[AAD_BLOCK + 32] __attribute__((aligned(32))), buf_ctl[256 + 32] __attribute__((aligned(32))), buf_get[64] __attribute__((aligned(32))), setup[32] __attribute__((aligned(32)));
static struct { volatile u32 dev; u32 devobj, pipe_in, pipe_out; volatile i32 busy, in_run, out_run, gone; u32 req[2]; } S;
static AadKick kicked; static u32 kick_req[2];
static AadState st;
static u32 checked, probes, handle, hub, port;
static AadProbe seen[AAD_SEEN];

/* ---------------------------------------------------------------- is it the USBware that we know? */
/* the first eight instructions of every function that is called here, from USBware.dll of software 9.1.3 */
static const struct { u32 at, code[8]; } known[] = {
    { 0xC09C0B9C, { 0x27bdffd8, 0xafbf0024, 0xafb40010, 0xafb30014, 0xafb20018, 0xafb1001c, 0xafb00020, 0x8fb00038 } },
    { 0xC09C3B14, { 0x27bdffe0, 0xafbf0018, 0x2408ffff, 0x0c270b33, 0xafa80010, 0x8fbf0018, 0x03e00008, 0x27bd0020 } },
    { 0xC09C4A30, { 0x27bdffe8, 0xafbf0010, 0x0c271264, 0x00000000, 0x8fbf0010, 0x03e00008, 0x27bd0018, 0x27bdffe8 } },
    { 0xC09C2E08, { 0x27bdffe8, 0xafbf0014, 0xafb00010, 0x00808025, 0x8e08000c, 0x2509ffff, 0x15200016, 0xae09000c } },
    { 0xC09C334C, { 0x27bdffe0, 0xafbf0018, 0xafb10010, 0xafb00014, 0x00808825, 0x8e240000, 0x8c880008, 0x8d08000c } },
    { 0xC09C342C, { 0x27bdffe8, 0xafbf0014, 0xafb00010, 0x00808025, 0x92080044, 0x31090002, 0x1120000a, 0x00000000 } },
    { 0xC09C34F8, { 0x97a90014, 0x8fa80010, 0xa4890018, 0x90890044, 0x240b0001, 0xac880010, 0x8faa0018, 0x8fa8001c } },
    { 0xC09C3DA8, { 0x27bdffe8, 0xafbf0010, 0x94880018, 0x35090002, 0x0c270f31, 0xa4890018, 0x8fbf0010, 0x03e00008 } },
    { 0xC09C462C, { 0x27bdffe0, 0xafbf0018, 0x24083a98, 0x24070000, 0xafa80014, 0x0c270f73, 0xafa00010, 0x8fbf0018 } },
    { 0xC09BB31C, { 0x27bdffe8, 0xafbf0010, 0x3c08c0b0, 0x0c26ddbc, 0x8d04bdd4, 0x8fbf0010, 0x03e00008, 0x27bd0018 } },
    { 0xC09BB33C, { 0x27bdffe8, 0xafbf0010, 0x3c08c0b0, 0x0c26ddc7, 0x8d04bdd4, 0x8fbf0010, 0x03e00008, 0x27bd0018 } },
    { 0xC09BB864, { 0x27bdffe0, 0xafbf0018, 0xafb10010, 0xafb00014, 0x3c08c0b0, 0x2511bdd0, 0x8e240004, 0x0c26ddc7 } },
    { 0xC09BB8AC, { 0x27bdffe8, 0xafbf0010, 0x3c08c0b0, 0x0c26ddc7, 0x8d04bdd0, 0x8fbf0010, 0x03e00008, 0x27bd0018 } },
    { 0xC09B7768, { 0x27bdffe8, 0xafbf0014, 0xafb00010, 0x0c26eccf, 0x00808025, 0x3c08c0a0, 0x8d08b08c, 0x0100f809 } },
    { 0xC09EA858, { 0x27bdffd8, 0xafbf0024, 0xafb00020, 0x3c08c0a0, 0x8d08bc3c, 0xafa80018, 0x240900a3, 0x24080004 } },
    { 0xC09EF374, { 0x27bdffe8, 0xafbf0010, 0x8c8c0000, 0x91880248, 0x31090001, 0x1120000b, 0x00000000, 0x01005025 } },
    { 0xC09C3DCC, { 0x27bdffa8, 0xafbf0050, 0xafb50038, 0xafb4003c, 0xafb30040, 0xafb20044, 0xafb10048, 0xafb0004c } },
    { 0xC09F44F4, { 0x27bdffe0, 0xafbf001c, 0xafb20010, 0xafb10014, 0xafb00018, 0x00808825, 0x822806d5, 0x15000044 } },
    { 0xC09F4330, { 0x27bdffe8, 0xafbf0010, 0x8cab006c, 0x15600008, 0x00000000, 0x3c08c09b, 0x0c26dd10, 0x25042f10 } },
    { 0xC09F25F0, { 0x27bdffe8, 0xafbf0014, 0xafb00010, 0x00808025, 0x8e080020, 0x24090013, 0x11090066, 0x8e190000 } },
};
static void check(AadCheck *c) {
    u32 i, k;
    memset(c, 0, sizeof *c); c->bad = 0xffffffffu;
    for (i = 0; i < 3; i++) c->ops[i] = R32(UMASS_OPS + 4 * i);
    c->ok = c->ops[0] == 0xC09BD804u && c->ops[1] == 0xC09BF46Cu && c->ops[2] == 0xC09BF2F0u;
    for (i = 0; i < sizeof known / sizeof known[0]; i++) for (k = 0; k < 8; k++)
        if (R32(AT(known[i].at) + 4 * k) != known[i].code[k] && c->ok) { c->ok = 0; c->bad = known[i].at + 4 * k; c->found = R32(AT(known[i].at) + 4 * k); }
    checked = c->ok;
}

/* ---------------------------------------------------------------- class driver: called by USBware */
typedef struct { u32 ids, ifnum, ifobj, devobj, desc; } Ifc;
static int look(u32 dev, Ifc *f) {
    u32 info = R32(dev + 0x24);
    if (!KERNEL(info)) return 0;
    f->ifnum = R32(info + 8); if (f->ifnum == 0xffffffffu) return 0;                                /* asked about the whole device */
    f->devobj = R32(info + 0x18); f->ifobj = R32(info + 0x1c); if (!KERNEL(f->devobj) || !KERNEL(f->ifobj)) return 0;
    f->desc = R32(f->ifobj + 8); if (!KERNEL(f->desc)) return 0;
    f->ids = (u32)R16(f->devobj + 0x48) << 16 | R16(f->devobj + 0x4a);
    return 1;
}
static u32 class_of(const Ifc *f) { return (u32)R8(f->desc + 5) << 16 | (u32)R8(f->desc + 6) << 8 | R8(f->desc + 7); }
static u32 kind(const Ifc *f) { return aa_kind(f->ids, class_of(f), R8(f->desc + 4)); }
/* Also notes what was not for us, for the report: a phone that offers neither MTP nor ADB can be recognised by that */
static u32 on_probe(u32 dev) {
    Ifc f; u32 k = 0, info = R32(dev + 0x24), d; AadProbe *p;
    if (!info || !KERNEL(info)) return 0;
    d = R32(info + 0x18); if (!d || !KERNEL(d)) return 0;
    p = seen + probes % AAD_SEEN; p->ids = (u32)R16(d + 0x48) << 16 | R16(d + 0x4a); p->ifnum = R32(info + 8); p->cls = p->eps = p->score = 0;
    if (look(dev, &f)) { k = kind(&f) && !S.dev; p->cls = class_of(&f); p->eps = R8(f.desc + 4); p->score = k ? 100 : 0; }
    probes++; return k ? 100 : 0;
}
/* endpoint descriptor i: ifobj + 0x14 points to a table with 8 bytes for each, the first four are the address (0xC09C367C does the same) */
static u32 endpoint(u32 ifobj, u32 i) {
    u32 p = R32(ifobj + 0x14), q;
    if (!KERNEL(p) || (p & 3)) return 0;
    q = R32(p + 8 * i); return KERNEL(q) && R8(q) == 7 && R8(q + 1) == 5 ? q : 0;
}
static u32 on_attach(u32 dev) {
    Ifc f; u32 k, i, q, in = 0, out = 0;
    if (S.dev || !look(dev, &f) || !(k = kind(&f))) return 1;
    S.pipe_in = S.pipe_out = 0; st.ep_in = st.ep_out = 0; st.rc_in = st.rc_out = 0;
    if (k == AAD_ACCESSORY) {
        for (i = 0; i < 2; i++) { q = endpoint(f.ifobj, i); if (!q || (R8(q + 3) & 3) != 2) continue; if (R8(q + 2) & 0x80) in = R8(q + 2); else out = R8(q + 2); }
        st.ep_in = in; st.ep_out = out;
        if (!in || !out) return 1;
        st.rc_in = usb_open_pipe(f.ifobj, in, 1, (u32)&S.pipe_in);
        st.rc_out = usb_open_pipe(f.ifobj, out, 1, (u32)&S.pipe_out);
        if (st.rc_in || st.rc_out) {
            if (!st.rc_in && S.pipe_in) usb_release(S.pipe_in);
            if (!st.rc_out && S.pipe_out) usb_release(S.pipe_out);
            S.pipe_in = S.pipe_out = 0; return 1;
        }
    }
    port = R32(f.devobj + 0x14); hub = KERNEL(port) ? R32(port + 0xc) : 0;                /* these two belong to the hub: they stay when the phone goes */
    S.devobj = f.devobj; S.gone = 0; st.ids = f.ids; st.kind = k; st.attaches++; st.change++; S.dev = dev;
    return 0;
}
/* With the lock taken. Stop what is running, wait for it, give the pipes back. Something that does not end in 3 s is left alone: a lost pipe is better than a used one that is gone */
static void quit(void) {
    u32 in = (u32)InterlockedExchange((i32 *)&S.pipe_in, 0), out = (u32)InterlockedExchange((i32 *)&S.pipe_out, 0), i;
    S.gone = 1;
    if (in) usb_abort(in);
    if (out) usb_abort(out);
    for (i = 0; i < 300 && S.busy; i++) usb_sleep(10);
    if (S.busy) return;
    if (in) usb_release(in);
    if (out) usb_release(out);
}
static u32 on_detach(u32 dev) {
    if (dev != S.dev) return 0;
    st.kind = AAD_NOTHING; st.change++; quit(); S.dev = 0; st.detaches++;
    return 0;
}
static u32 on_other(u32 dev) { return 0; }
static u32 ops[8];

/* ---------------------------------------------------------------- transfers */
static u32 bulk(int in, u32 len, u32 ms, u32 *actual) {
    u32 pipe, req, rc; static u32 iov[2][8] __attribute__((aligned(32))); volatile i32 *run = in ? &S.in_run : &S.out_run; u32 *v = iov[in];
    *actual = 0;
    if (InterlockedExchange((i32 *)run, 1)) return AAD_BUSY;
    usb_enter();
    InterlockedIncrement((i32 *)&S.busy);
    pipe = in ? S.pipe_in : S.pipe_out;
    if (S.gone || !pipe || !S.dev) rc = AAD_GONE;
    else if (!(req = usb_req_new(S.devobj))) rc = AAD_NOREQ;
    else {
        v[0] = (u32)(in ? buf_in : buf_out); v[1] = v[2] = 0;
        usb_req_build(req, pipe, 0, (u32)v, len, in ? 4 : 0, ms, 0);            /* 4: fewer bytes than asked for are fine (0xC09C454C), otherwise that is "error" 0x14 */
        { u32 q = R32(pipe + 0x48), k; if (q && KERNEL(q) && !(q & 3)) for (k = 0; k < 2 * 17; k++) (void)R32(q + 4 * (k % 17)); }       /* what the controller still holds back must arrive before a new transfer is written there */
        S.req[in] = req; rc = usb_req_run(req); S.req[in] = 0;                  /* the lock is free while this waits, and taken again when it returns */
        *actual = R32(req + 0x14);
        if (rc && !S.gone) usb_abort(pipe);                                     /* timed out: end it before the request goes away */
        if (*actual > len) *actual = 0;
        usb_req_free(req);
    }
    InterlockedDecrement((i32 *)&S.busy);
    usb_leave();
    InterlockedExchange((i32 *)run, 0);
    return rc;
}
static u32 control(const u8 *in, u32 n, u8 *out, u32 outlen) {
    u32 rc, len = in[6] | (u32)in[7] << 8, get = in[0] == 0xc0 && in[1] == 51, i;
    if (!checked || (!get && !(in[0] == 0x40 && (in[1] == 52 || in[1] == 53))) || len > 256 || (get ? len > outlen || len > 32 : len != n)) return AAD_REFUSED;
    if (InterlockedExchange((i32 *)&S.out_run, 1)) return AAD_BUSY;
    usb_enter();
    if (S.gone || !S.dev || st.kind != AAD_PHONE) rc = AAD_GONE;
    else {
        for (i = 0; i < 8; i++) setup[i] = in[i];
        if (!get) for (i = 0; i < n; i++) buf_ctl[i] = in[8 + i];
        rc = usb_control(S.devobj, (u32)setup, (u32)(get ? buf_get : buf_ctl));    /* buf_get is never written from here: it must not have waiting cache lines */
        if (get && !rc) for (i = 0; i < len; i++) out[i] = buf_get[i];
    }
    usb_leave();
    InterlockedExchange((i32 *)&S.out_run, 0);                                  /* not counted in S.busy: USBware waits for control requests itself (devobj + 0x6c) */
    return rc;
}

/* ---------------------------------------------------------------- why does a disconnection not arrive? Reads what the hub code of USBware (0xC09D672C) keeps */
static void diag(u32 what, AadDiag *g) {
    u32 data, soft, bus, dev, hc; static u8 now[32] __attribute__((aligned(32)));
    memset(g, 0, sizeof *g);
    if (!hub || !port || !KERNEL(hub) || !KERNEL(port)) return;
    data = R32(hub + 0x60); bus = R32(hub); if (!data || !bus || !KERNEL(data) || !KERNEL(bus)) return;
    soft = R32(data + 4); if (!soft || !KERNEL(soft)) return;
    g->known = 1; g->number = (port - data - 0x1c) / 20; g->port = R32(port); g->pflags = R8(port + 0x10);
    g->hub = (u32)R8(soft + 0x19) << 16 | (u32)R8(soft + 0x1a) << 8 | R8(soft + 0x1b); g->bus = R8(bus + 0x248);
    hc = R32(bus + 4); g->hook = R32(HOOK); if (hc && KERNEL(hc)) g->sleep = R32(hc + 0x20);
    dev = R32(port + 8); g->child = dev; if (KERNEL(dev) && dev) { g->driver = R32(dev + 0x64); g->ctl = R32(dev + 0x6c); }
    if ((what & 1) && g->number >= 1 && g->number <= 15) { g->live_rc = usb_port_status(hub, g->number, (u32)now); g->live = *(volatile u32 *)now; }
    if (what & 2) { usb_hub_event(hub); g->woken = 1; }
}

/* A transfer is over when the controller has cleared bit 7 in its descriptor. USBware learns that from an interrupt, and only looks when one comes. Two calls in a row that
 * find the same transfer finished mean that nobody looked: then do what USBware itself does when it stops a transfer */
static u32 finished(u32 req, u32 *token) {
    u32 a = R32(req + 0x6c), b = R32(req + 0x70), t;
    if (R32(req + 0x20) != 2 || !a || !b || !KERNEL(a) || !KERNEL(b) || ((a | b) & 3)) return 0;
    t = R32(b + 8); if (!(t & 0x80)) { *token = t; return 2; }
    t = R32(a + 8); *token = t; return !(t & 0x80) && ((t & 0x40) || (a != b && (t & 0x7fff0000))) ? 2 : 1;
}
/* The controller works from a queue head per pipe (pipe + 0x48): +0xc current transfer, +0x10 next, +0x18 token. A transfer that is still to be done while the queue head is not
 * active was lost on the way. relink does the same writes as the end of 0xC09F3B4C, which starts every bulk transfer */
static u32 still_req[2], still_n[2];
static void look_queue(u32 i) {
    u32 r = S.req[i], q, first, phys, t, k;
    if (!r || kicked.state[i] != 1 || !(kicked.token[i] & 0x80)) { still_n[i] = 0; return; }
    if (still_req[i] != r) { still_req[i] = r; still_n[i] = 0; }
    if (++still_n[i] < 3) return;
    q = R32(r); if (!q || !KERNEL(q)) return;
    q = R32(q + 0x48); first = R32(r + 0x6c); if (!q || !KERNEL(q) || (q & 3)) return;
    phys = R32(first + 0x38); t = R32(q + 0x18); t = R32(q + 0x18);
    if (!i && still_n[i] == 3) { kicked.stood++; kicked.queue[0] = R32(q + 0xc); kicked.queue[1] = R32(q + 0x10); kicked.queue[2] = t; kicked.queue[3] = phys; }
    if ((t & 0x80) || R32(first + 0x34) != R32(R32(r + 0x70) + 0x34) || R32(first + 0x34) == 0) return;    /* it is trying; or more than one descriptor: hands off */
    if (!(R32(first + 8) & 0x80) || still_n[i] % 3) return;                                                 /* finished in the meantime; or tried a moment ago */
    R32(q + 0x18) = 0x40; R32(q + 0xc) = 1; R32(q + 0x10) = phys; R32(q + 0x14) = 1;
    for (k = 0x1c; k <= 0x40; k += 4) R32(q + k) = 0;
    (void)R32(q + 0x10); (void)R32(q + 0x40);                                                                /* all of it has arrived in memory */
    R32(q + 0x18) = t & 0x80000001; (void)R32(q + 0x18);
    kicked.linked[i]++;
}
static void kick(void) {
    u32 hc, i, again = 0;
    if (S.gone || !S.dev || !KERNEL(S.devobj) || R8(S.devobj + 0xb) != 3) return;                       /* 3: high speed, so it hangs on the EHCI controller */
    hc = R32(S.devobj); if (!hc || !KERNEL(hc)) return;
    for (i = 0; i < 2; i++) {
        u32 r = S.req[i]; kicked.state[i] = r ? finished(r, &kicked.token[i]) : 0;
        if (kicked.state[i] != 2) kick_req[i] = 0;
        else if (kick_req[i] == r) again |= 1 << i;
        else kick_req[i] = r;
    }
    look_queue(0); look_queue(1);
    if (!again) return;
    R32(hc + 0x24c) |= 0x40; usb_scan(hc);
    for (i = 0; i < 2; i++) if (again >> i & 1) { kick_req[i] = 0; if (S.req[i] && R32(S.req[i] + 0x20) != 2) kicked.saved[i]++; }
}

/* ---------------------------------------------------------------- stream driver */
BOOL AAD_IOControl(DWORD ctx, DWORD code, u8 *in, DWORD inlen, u8 *out, DWORD outlen, DWORD *got) {
    u32 *o = (u32 *)out, *i = (u32 *)in, n = 4;
    if (!out || outlen < 4) return FALSE;
    switch (code) {
    case AAD_VERSION: o[0] = AAD_THIS; break;
    case AAD_CHECK: if (outlen < sizeof(AadCheck)) return FALSE; check((AadCheck *)out); n = sizeof(AadCheck); break;
    case AAD_REGISTER:
        if (!checked) { o[0] = AAD_REFUSED; break; }
        if (st.registered) { o[0] = 0; break; }
        ops[0] = (u32)on_probe; ops[1] = (u32)on_attach; ops[2] = (u32)on_detach; ops[3] = ops[4] = ops[5] = (u32)on_other;
        usb_enter(); usb_hub_stop();
        o[0] = usb_register(1, (u32)ops, (u32)"aad", 64, (u32)&handle); st.registered = !o[0];
        usb_hub_go(); usb_leave(); break;
    case AAD_STATE: if (outlen < sizeof st) return FALSE; st.busy = S.busy; memcpy(out, &st, sizeof st); n = sizeof st; break;
    case AAD_CONTROL: if (!in || inlen < 8) return FALSE; o[0] = control(in, inlen - 8, out + 4, outlen - 4); n = outlen; break;
    case AAD_OUT:
        if (!in || !inlen || inlen > AAD_BLOCK || outlen < 8) return FALSE;
        if (S.out_run) { o[0] = AAD_BUSY; o[1] = 0; n = 8; break; }
        memcpy(buf_out, in, inlen); o[0] = bulk(0, inlen, AAD_TIMEOUT_OUT, o + 1); n = 8; break;
    case AAD_IN: {
        u32 len, rc, act; if (!in || inlen < 8 || outlen < 8) return FALSE;
        len = i[0]; if (!len || len > AAD_BLOCK || outlen < 8 + len) return FALSE;
        rc = bulk(1, len, i[1] > 60000 ? 60000 : i[1], &act); if (act) memcpy(out + 8, buf_in, act); o[0] = rc; o[1] = act; n = 8 + act; break;
    }
    case AAD_RELEASE: if (checked) { usb_enter(); quit(); usb_leave(); } o[0] = S.busy; break;
    case AAD_DIAG: { u32 what = in && inlen >= 4 ? i[0] : 0; if (outlen < sizeof(AadDiag) || !checked) return FALSE; usb_enter(); diag(what, (AadDiag *)out); usb_leave(); n = sizeof(AadDiag); break; }
    case AAD_KICK: if (outlen < sizeof kicked || !checked) return FALSE; usb_enter(); kick(); usb_leave(); memcpy(out, &kicked, sizeof kicked); n = sizeof kicked; break;
    case AAD_LOG: if (outlen < 4 + sizeof seen) return FALSE; o[0] = probes; memcpy(o + 1, seen, sizeof seen); n = 4 + sizeof seen; break;
    default: return FALSE;
    }
    if (got) *got = n;
    return TRUE;
}
DWORD AAD_Init(LPCWSTR active) { return 1; }
BOOL AAD_Deinit(DWORD c) { return FALSE; }                                       /* USBware keeps pointers to us: stays until the unit is switched off */
DWORD AAD_Open(DWORD c, DWORD access, DWORD share) { return 1; }
BOOL AAD_Close(DWORD c) { return TRUE; }
DWORD AAD_Read(DWORD c, void *b, DWORD n) { return 0xffffffffu; }
DWORD AAD_Write(DWORD c, const void *b, DWORD n) { return 0xffffffffu; }
DWORD AAD_Seek(DWORD c, i32 d, DWORD how) { return 0xffffffffu; }
void AAD_PowerUp(DWORD c) { }
void AAD_PowerDown(DWORD c) { }
BOOL DllEntry(HINSTANCE inst, DWORD reason, LPVOID reserved) { return TRUE; }
