/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* see aap.h. Written from the behaviour that open head unit projects describe (aasdk, OpenAuto, openauto-prodigy), no code of theirs is in here.
 *
 * A frame: channel, flags, length of what follows (16 bit), only in the first one of several: length of the whole message (32 bit). Big endian.
 * flags: 1 = first, 2 = last (3 = the only one), 4 = control message on another channel, 8 = encrypted. A message: number (16 bit), then protobuf or data */
#include <string.h>
#include "aap.h"
#include "lang.h"
#include "aa_tls.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
void *aa_calloc(size_t n, size_t size);
void aa_free(void *p);
#define MOST (4u << 20)                                 /* no message is longer */
typedef struct { u8 *d; u32 n, cap; int open; u32 session; } Chan;
struct Aap {
    AapConfig c; AaTls *tls; int state, up, broken, asked; u32 frames; Chan ch[AAP_CHANNELS]; u32 pictures;
    u32 have; u8 in[8 + 65536]; u8 msg[20480]; u8 frame[8 + 20480];
};

/* ---------------------------------------------------------------- protobuf */
typedef struct { u8 *p, *e; } W;
static void wb(W *w, u32 v) { if (w->p < w->e) *w->p = (u8)v; w->p++; }
static void wv(W *w, u64 v) { while (v > 127) { wb(w, (u32)v & 127 | 128); v >>= 7; } wb(w, (u32)v); }
static void wi(W *w, int f, u64 v) { wv(w, (u32)f << 3); wv(w, v); }
static void wd(W *w, int f, const void *d, u32 n) { const u8 *q = d; wv(w, (u32)f << 3 | 2); wv(w, n); while (n--) wb(w, *q++); }
static void ws(W *w, int f, const char *s) { wd(w, f, s, strlen(s)); }
static void wsub(W *w, int f, const W *s, const u8 *start) { wd(w, f, start, s->p - start); }
/* value of number field f, or def */
static u64 rv(const u8 **p, const u8 *e) { u64 v = 0; int s = 0; while (*p < e && s < 64) { u32 b = *(*p)++; v |= (u64)(b & 127) << s; if (!(b & 128)) break; s += 7; } return v; }
static u64 field(const u8 *p, u32 n, int f, u64 def) {
    const u8 *e = p + n;
    while (p < e) {
        u32 t = (u32)rv(&p, e), l;
        switch (t & 7) {
        case 0: { u64 v = rv(&p, e); if ((int)(t >> 3) == f) def = v; break; }
        case 1: l = 8; goto skip;
        case 2: l = (u32)rv(&p, e); goto skip;
        case 5: l = 4;
        skip: if (l > (u32)(e - p)) return def; p += l; break;
        default: return def;
        }
    }
    return def;
}

/* ---------------------------------------------------------------- sending */
static void say(Aap *a, const char *s) { a->c.log(a->c.user, s, 0, 0); }
static void sayv(Aap *a, const char *s, int v) { a->c.log(a->c.user, s, v, 1); }
static int fail(Aap *a, const char *s, int v) { sayv(a, s, v); a->state = AAP_ENDED; return -1; }
static int put(Aap *a, int ch, int id, const u8 *d, u32 n) {
    const u8 *o = a->msg; u32 on = n + 2; int enc, r = 0; u8 *f = a->frame;
    if (on > 16000) return fail(a, TR("messaggio troppo lungo, canale", "message too long, channel"), ch);
    a->c.lock(a->c.user, 1);
    enc = a->up && !(ch == 0 && (id <= 4 || id == 11 || id == 12));
    a->msg[0] = (u8)(id >> 8); a->msg[1] = (u8)id; memmove(a->msg + 2, d, n);
    /* The MediaNav's USB sometimes spoils the first byte of an unfinished last word (seen five times out of five in what arrives). The phone cannot repair that: it ends the TLS
     * connection and takes nothing any more. So whatever is sent fills its last word: a protobuf field number that nobody knows (2047, a number written with 1 to 4 bytes, value 0),
     * which every protobuf reader has to skip. 29 = what TLS adds, 4 = our header */
    if (enc || (ch == 0 && (id == 4 || id == 11 || id == 12))) {
        u32 pad = (0u - (on + 4 + (enc ? 29 : 0))) & 3;
        if (pad) { if (pad < 3) pad += 4; a->msg[on++] = 0xf8; a->msg[on++] = 0x7f; for (pad -= 3; pad; pad--) a->msg[on++] = 0x80; a->msg[on++] = 0; }
    }
    if (enc && (r = aa_tls_encrypt(a->tls, a->msg, on, &o, &on)) < 0) { a->c.lock(a->c.user, 0); return fail(a, TR("TLS, scrittura", "TLS, writing"), r); }
    f[0] = (u8)ch; f[1] = (u8)(3 | (ch && id == 8 ? 4 : 0) | (enc ? 8 : 0)); f[2] = (u8)(on >> 8); f[3] = (u8)on;
    memcpy(f + 4, o, on);
    r = a->c.send(a->c.user, f, on + 4);
    a->c.lock(a->c.user, 0);
    return r ? fail(a, TR("invio USB non riuscito", "USB sending failed"), r) : 0;
}
static int puti(Aap *a, int ch, int id, u64 v) { u8 b[16]; W w = {b, b + 16}; wi(&w, 1, v); return put(a, ch, id, b, w.p - b); }

/* ---------------------------------------------------------------- what this head unit can do */
void aap_audio_rate(int ch, int *rate, int *channels) { *rate = ch == AAP_MEDIA ? 48000 : 16000; *channels = ch == AAP_MEDIA ? 2 : 1; }
static void audiocfg(W *w, int f, int ch) { u8 b[24]; W s = {b, b + 24}; int r, c; aap_audio_rate(ch, &r, &c); wi(&s, 1, r); wi(&s, 2, 16); wi(&s, 3, c); wsub(w, f, &s, b); }
static void service(W *w, int id, int f, const W *s, const u8 *start) { u8 b[128]; W o = {b, b + 128}; wi(&o, 1, id); wsub(&o, f, s, start); wsub(w, 1, &o, b); }
static int discovery(Aap *a) {
    static const u8 kind[3] = {3, 1, 2};               /* media, guidance, system */
    u8 b[1024], t[96], q[48]; W w = {b, b + sizeof b}, s, v; int i;
    s.p = t; s.e = t + 96; v.p = q; v.e = q + 48;                               /* video: 800x480, 30 pictures a second, H.264 Baseline */
    wi(&v, 1, 1); wi(&v, 2, 2); wi(&v, 3, 0); wi(&v, 4, 0); wi(&v, 5, AAP_DPI); wi(&v, 10, 3);
    wi(&s, 1, 3); wsub(&s, 4, &v, q); service(&w, AAP_VIDEO, 3, &s, t);
    for (i = 0; i < 3; i++) { s.p = t; wi(&s, 1, 1); wi(&s, 2, kind[i]); audiocfg(&s, 3, AAP_MEDIA + i); service(&w, AAP_MEDIA + i, 3, &s, t); }
    s.p = t; v.p = q; wi(&v, 1, 800); wi(&v, 2, 480); wsub(&s, 2, &v, q); service(&w, AAP_INPUT, 4, &s, t);
    s.p = t; v.p = q; wi(&v, 1, 13); wsub(&s, 1, &v, q); v.p = q; wi(&v, 1, 10); wsub(&s, 1, &v, q); service(&w, AAP_SENSOR, 2, &s, t);      /* driving status, night */
    s.p = t; wi(&s, 1, 1); audiocfg(&s, 2, AAP_MIC); service(&w, AAP_MIC, 5, &s, t);
    ws(&w, 2, "MediaNav"); ws(&w, 3, "Clio"); ws(&w, 4, "2016"); ws(&w, 5, "medianav-aa-1"); wi(&w, 6, 0);
    ws(&w, 7, "homebrew"); ws(&w, 8, "window-ce-mips"); ws(&w, 9, "1"); ws(&w, 10, "1"); wi(&w, 11, 0);
    return put(a, 0, 6, b, w.p - b);
}

/* ---------------------------------------------------------------- receiving */
static int hello(Aap *a, const u8 *d, u32 n) {
    const u8 *o; u32 on; int r;
    a->c.lock(a->c.user, 1); r = aa_tls_handshake(a->tls, d, n, &o, &on); a->c.lock(a->c.user, 0);
    if (on && put(a, 0, 3, o, on) < 0) return -1;
    if (r < 0) return fail(a, TR("TLS, accordo fallito", "TLS, handshake failed"), r);
    if (r == 1) {
        say(a, TR("TLS pronto", "TLS ready")); say(a, aa_tls_suite(a->tls));
        if (puti(a, 0, 4, 0) < 0) return -1;                                  /* not encrypted, but everything after it */
        a->up = 1; a->state = AAP_DISCOVERY;
    }
    return 0;
}
static int control(Aap *a, int id, const u8 *d, u32 n) {
    u8 b[32]; W w = {b, b + 32}; int r;
    switch (id) {
    case 2:
        if (n < 6) return fail(a, TR("risposta di versione corta", "version answer too short"), n);
        sayv(a, TR("versione del telefono, maggiore", "version of the phone, major"), d[0] << 8 | d[1]); sayv(a, TR("versione del telefono, minore", "version of the phone, minor"), d[2] << 8 | d[3]);
        r = d[4] << 8 | d[5]; if (r) return fail(a, TR("versione rifiutata", "version refused"), r);
        if (!a->c.cert) { say(a, TR("prova del cavo riuscita (nessun certificato)", "cable test passed (no certificate)")); a->state = AAP_ENDED; return 0; }
        if (a->tls) return 0;
        if (!(a->tls = aa_tls_open(a->c.cert, a->c.certlen, a->c.key, a->c.keylen, a->c.seed, sizeof a->c.seed, &r))) return fail(a, TR("certificato o chiave non validi", "certificate or key not valid"), r);
        a->state = AAP_TLS; return hello(a, 0, 0);
    case 3: return a->tls && !a->up ? hello(a, d, n) : 0;
    case 4: sayv(a, TR("autenticazione, stato dal telefono", "authentication, state from the phone"), (int)field(d, n, 1, 0)); return 0;
    case 5: say(a, TR("il telefono chiede i servizi", "the phone asks for the services")); if (discovery(a) < 0) return -1; a->state = AAP_RUNNING; return 0;
    case 11: return puti(a, 0, 12, field(d, n, 1, 0));
    case 13: return puti(a, 0, 14, 2);                                         /* navigation belongs to the phone */
    case 15: sayv(a, TR("il telefono chiude, motivo", "the phone closes, reason"), (int)field(d, n, 1, 0)); put(a, 0, 16, b, 0); a->state = AAP_ENDED; return -1;
    case 16: say(a, TR("chiusura confermata", "closing confirmed")); a->state = AAP_ENDED; return -1;
    case 18: { static const u8 to[5] = {0, 1, 2, 7, 3}; r = (int)field(d, n, 1, 0); if (r == 1) a->asked++; sayv(a, TR("audio chiesto dal telefono, tipo", "sound asked for by the phone, type"), r); wi(&w, 1, r > 0 && r < 5 ? to[r] : 0); wi(&w, 2, 0); return put(a, 0, 19, b, w.p - b); }
    case 255: return fail(a, TR("messaggio non capito dal telefono", "message that the phone did not understand"), n);
    }
    return 0;
}
static int service_in(Aap *a, int ch, int id, const u8 *d, u32 n) {
    Chan *c = a->ch + ch; u8 b[32], t[16]; W w = {b, b + 32}, s = {t, t + 16};
    if (id == 7) { c->open = 1; sayv(a, TR("canale aperto", "channel open"), ch); return puti(a, ch, 8, 0); }
    if (id == 9) { c->open = 0; return 0; }
    if (ch == AAP_INPUT) return id == 0x8002 ? puti(a, ch, 0x8003, 0) : 0;
    if (ch == AAP_SENSOR) {
        int k = (int)field(d, n, 1, 0); if (id != 0x8001) return 0;
        if (puti(a, ch, 0x8002, 0) < 0) return -1;
        if (k != 13 && k != 10) return 0;
        wi(&s, 1, 0); wsub(&w, k, &s, t); return put(a, ch, 0x8003, b, w.p - b);       /* car stands, day. Tests happen in a parked car (docs/SAFETY.md) */
    }
    if (id == 0x8000) {
        wi(&w, 1, 2); wi(&w, 2, ch == AAP_VIDEO ? AAP_VIDEO_UNACKED : 4); wi(&w, 3, 0);
        if (put(a, ch, 0x8003, b, w.p - b) < 0) return -1;
        if (ch != AAP_VIDEO) return 0;
        w.p = b; wi(&w, 1, 1); wi(&w, 2, 0); return put(a, ch, 0x8008, b, w.p - b);
    }
    if (ch == AAP_MIC) {
        int on; if (id != 0x8005) return 0;
        on = field(d, n, 1, 0) != 0; sayv(a, TR("il telefono vuole il microfono", "the phone wants the microphone"), on);
        wi(&w, 1, 0); wi(&w, 2, 0); if (put(a, ch, 0x8006, b, w.p - b) < 0) return -1;
        if (a->c.mic) a->c.mic(a->c.user, on);
        return 0;
    }
    if (id == 0x8001) { c->session = (u32)field(d, n, 1, 0); sayv(a, TR("flusso avviato, canale", "stream started, channel"), ch); if (ch != AAP_VIDEO) a->c.audio(a->c.user, ch, 0, 0); return 0; }
    if (id == 0x8007) {
        int mode = (int)field(d, n, 2, 1); sayv(a, TR("schermo richiesto, modo", "screen asked for, mode"), mode); wi(&w, 1, mode); wi(&w, 2, 0);
        if (put(a, ch, 0x8008, b, w.p - b) < 0) return -1;
        if (mode == 2 && a->pictures > 1) { say(a, TR("uscita scelta sul telefono", "exit chosen on the phone")); aap_bye(a); }
        return 0;
    }
    if (id > 1) return 0;
    if (id == 0) { if (n < 8) return 0; d += 8; n -= 8; }                       /* time stamp */
    if (ch == AAP_VIDEO) { a->pictures++; a->c.video(a->c.user, d, n); return 0; }
    if (n) a->c.audio(a->c.user, ch, d, n);
    wi(&w, 1, c->session); wi(&w, 2, 1); return put(a, ch, 0x8004, b, w.p - b);
}
static int room(Chan *c, u32 more) {
    u32 cap; u8 *q; if (c->n + more <= c->cap) return 0;
    cap = (c->n + more + 65535) & ~65535u; if (cap > MOST || !(q = aa_calloc(1, cap))) return -1;
    if (c->n) memcpy(q, c->d, c->n);
    aa_free(c->d); c->d = q; c->cap = cap; return 0;
}
static int frame(Aap *a, int ch, int fl, const u8 *d, u32 n) {
    Chan *c; int r, id;
    if (ch >= AAP_CHANNELS) { sayv(a, TR("canale sconosciuto", "unknown channel"), ch); if (fl & 8 && a->up) { a->c.lock(a->c.user, 1); r = aa_tls_decrypt(a->tls, d, n, a->frame, sizeof a->frame); a->c.lock(a->c.user, 0); if (r < 0) return fail(a, TR("TLS, lettura", "TLS, reading"), r); } return 0; }
    a->frames++; c = a->ch + ch;  if (fl & 1) c->n = 0;
    if (room(c, n + 16384)) return fail(a, TR("messaggio troppo grande, canale", "message too big, channel"), ch);
    if (fl & 8) {
        if (!a->up) return fail(a, TR("dati cifrati prima dell'accordo", "encrypted data before the handshake"), ch);
        a->c.lock(a->c.user, 1); aa_tls_lenient = ch >= AAP_VIDEO && ch <= AAP_SYSTEM; r = aa_tls_decrypt(a->tls, d, n, c->d + c->n, c->cap - c->n); aa_tls_lenient = 0; a->c.lock(a->c.user, 0);
        if (r < 0) { a->broken = 1; sayv(a, TR("blocco numero", "block number"), a->frames); sayv(a, TR("canale", "channel"), ch); sayv(a, TR("lunghezza", "length"), n); sayv(a, TR("tipo", "type"), fl); return fail(a, TR("TLS, lettura", "TLS, reading"), r); }
        { static unsigned seen; if (aa_tls_repair.count != seen) { seen = aa_tls_repair.count; if (a->c.damage) a->c.damage(a->c.user, a->frames, ch); } }
        c->n += r;
    } else { memcpy(c->d + c->n, d, n); c->n += n; }
    if (!(fl & 2)) return 0;
    n = c->n; c->n = 0; if (n < 2) return 0;
    id = c->d[0] << 8 | c->d[1];
    return ch ? service_in(a, ch, id, c->d + 2, n - 2) : control(a, id, c->d + 2, n - 2);
}
int aap_feed(Aap *a, const u8 *d, u32 n) {
    while (n && a->state != AAP_ENDED) {
        u32 head = a->have >= 2 && (a->in[1] & 3) == 1 ? 8 : 4, want = a->have < 4 ? 4 : head + (a->in[2] << 8 | a->in[3]), k;
        if (a->have < 4) head = 4;
        k = want - a->have; if (k > n) k = n;
        memcpy(a->in + a->have, d, k); a->have += k; d += k; n -= k;
        if (a->have < 4) continue;
        head = (a->in[1] & 3) == 1 ? 8 : 4; want = head + (a->in[2] << 8 | a->in[3]);
        if (a->have < want) continue;
        a->have = 0; if (frame(a, a->in[0], a->in[1], a->in + head, want - head) < 0) return -1;
    }
    return a->state == AAP_ENDED ? -1 : 0;
}

/* ---------------------------------------------------------------- from outside */
Aap *aap_open(const AapConfig *c) { Aap *a = aa_calloc(1, sizeof *a); if (a) a->c = *c; return a; }
void aap_close(Aap *a) { int i; if (!a) return; for (i = 0; i < AAP_CHANNELS; i++) aa_free(a->ch[i].d); aa_tls_close(a->tls); aa_free(a); }
int aap_start(Aap *a) { static const u8 v[4] = {AAP_MAJOR >> 8, AAP_MAJOR & 255, AAP_MINOR >> 8, AAP_MINOR & 255}; a->state = AAP_VERSION; return put(a, 0, 1, v, 4); }
int aap_broken(const Aap *a) { return a->broken; }
int aap_state(const Aap *a) { return a->state; }
void aap_touch(Aap *a, int x, int y, int action) {
    u8 b[64], t[32], q[24]; W w = {b, b + 64}, s = {t, t + 32}, p = {q, q + 24};
    if (a->state != AAP_RUNNING || !a->ch[AAP_INPUT].open) return;
    x = x < 0 ? 0 : x > 799 ? 799 : x; y = y < 0 ? 0 : y > 479 ? 479 : y;
    wi(&p, 1, x); wi(&p, 2, y); wi(&p, 3, 0); wsub(&s, 1, &p, q); wi(&s, 2, 0); wi(&s, 3, action);
    wi(&w, 1, (u64)a->c.ms(a->c.user) * 1000); wsub(&w, 3, &s, t); put(a, AAP_INPUT, 0x8001, b, w.p - b);
}
void aap_shown(Aap *a) { u8 b[16]; W w = {b, b + 16}; if (a->state != AAP_RUNNING) return; wi(&w, 1, a->ch[AAP_VIDEO].session); wi(&w, 2, 1); put(a, AAP_VIDEO, 0x8004, b, w.p - b); }
void aap_ping(Aap *a) { if (a->state == AAP_RUNNING) puti(a, 0, 11, (u64)a->c.ms(a->c.user) * 1000); }
/* Sound has no room for the filling that put() adds: the phone would play it. In two pieces the length comes out right by itself: 8 + 29 + 4 + 29 + 10 + samples. Both go in one transfer */
void aap_mic(Aap *a, const void *samples, u32 n) {
    u32 len = n + 10, half = len / 2 & ~3u, i, at = 0, on; const u8 *o; u64 t; int r = 0;
    if (a->state != AAP_RUNNING || !a->up || !a->ch[AAP_MIC].open || !n || n > 4096 - 80 || n & 3) return;
    a->c.lock(a->c.user, 1);
    t = (u64)a->c.ms(a->c.user) * 1000; a->msg[0] = a->msg[1] = 0; for (i = 0; i < 8; i++) a->msg[2 + i] = (u8)(t >> (56 - 8 * i)); memcpy(a->msg + 10, samples, n);
    for (i = 0; i < 2 && !r; i++) {
        u8 *f = a->frame + at; u32 k = i ? len - half : half, h = i ? 4 : 8;
        if ((r = aa_tls_encrypt(a->tls, a->msg + (i ? half : 0), k, &o, &on)) < 0) break;
        f[0] = AAP_MIC; f[1] = (u8)(8 | (i ? 2 : 1)); f[2] = (u8)(on >> 8); f[3] = (u8)on; if (!i) { f[4] = f[5] = 0; f[6] = (u8)(len >> 8); f[7] = (u8)len; }
        memcpy(f + h, o, on); at += h + on;
    }
    if (r >= 0) r = a->c.send(a->c.user, a->frame, at);
    a->c.lock(a->c.user, 0);
    if (r) fail(a, TR("microfono, invio non riuscito", "microphone, sending failed"), r);
}
int aap_music_asked(const Aap *a) { return a->asked; }
void aap_music_lost(Aap *a) { u8 b[16]; W w = {b, b + 16}; if (a->state != AAP_RUNNING) return; wi(&w, 1, 3); wi(&w, 2, 1); put(a, 0, 19, b, w.p - b); }
void aap_bye(Aap *a) { if (a->state == AAP_RUNNING) puti(a, 0, 15, 1); }
