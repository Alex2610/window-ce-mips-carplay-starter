/* app.c: the program for the MediaNav around aap.c (protocol), aadrv.dll (USB) and the H.264 decoder. samples/aa_usb and samples/aa_run include it.
 *
 * There is only one USB port, so it first copies itself and its files to \Temp (memory, gone after switching off) and goes on from there.
 * Two threads: "work" talks to the phone, the main one shows pictures and takes touches. */
#include "wince.h"
#include "report.h"
#include "aadrv.h"
#include "aap.h"
#include "aa_tls.h"
#include "source.h"
#include "h264sw.h"
#include "yuv565.h"
#define PW 800
#define PH 480
#ifndef AA_MINUTES
#define AA_MINUTES 30                                       /* ends by itself after this time (docs/SAFETY.md) */
#endif
#ifdef AA_CABLE_ONLY
#define EXE L"aa_usb.exe"
#else
#define EXE L"aa_run.exe"
#endif
#define WM_MOUSEMOVE 0x0200

void *aa_calloc(u32 n, u32 size) { return LocalAlloc(0x40, n * size); }
void aa_free(void *p) { if (p) LocalFree(p); }

static HWND wnd; static HANDLE dc, mdc, usb = INVALID_HANDLE_VALUE, ev; static u8 *bits;
static CRITICAL_SECTION cs_send, cs_log, cs_q;
static volatile int phase, quit, over, bye_at; enum { P_TEXT, P_VIDEO, P_END };
/* The picture of the rear camera is the window "RVC WND" of MicomManager. While it is there nothing of ours may lie above it, whatever else happens */
static volatile int cam;
static int camera(void) { HWND w = FindWindowW(L"RVC WND", NULL); return w && IsWindowVisible(w); }
static int home;                              /* started from the unit's own memory: no stick to take out, no photo, ends by itself when the phone goes */
#define HOME L"\\Storage Card4\\"
static Aap *volatile aa; static WCHAR from[MAX_PATH]; static u32 t_begin;
static u32 now(void) { return GetTickCount(); }

/* ---------------------------------------------------------------- log: file in \Temp, and the last lines on the screen, to take a photo of */
#define LINES 22
static WCHAR line[LINES][96]; static u32 nline;
static void out(const char *s, int v, int how) {                               /* how: 0 text, 1 number, 2 hex */
    WCHAR *w; int i, k = 0; char t[14];
    EnterCriticalSection(&cs_log);
    w = line[nline++ % LINES]; rpt_u((now() - t_begin) / 100); rpt_s(" "); rpt_s(s); for (i = 0; s[i] && k < 94; i++) w[k++] = (u8)s[i];
    if (how) {
        u32 u = v; int n = 0; rpt_s(": "); w[k++] = ':'; w[k++] = ' ';
        if (how == 1 && v < 0) { w[k++] = '-'; rpt_c('-'); u = -u; }
        do { u32 d = how == 2 ? u & 15 : u % 10; t[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); u = how == 2 ? u >> 4 : u / 10; } while (u);
        while (n) { rpt_c(t[n - 1]); w[k++] = t[--n]; }
    }
    w[k] = 0; rpt_nl(); rpt_flush();
    LeaveCriticalSection(&cs_log);
    if (wnd && phase != P_VIDEO) InvalidateRect(wnd, NULL, FALSE);
}
static void say(const char *s) { out(s, 0, 0); }
static void sayn(const char *s, int v) { out(s, v, 1); }
static void sayx(const char *s, u32 v) { out(s, (int)v, 2); }
static const WCHAR *volatile big = L"";
static void tell(const WCHAR *s) { big = s; if (wnd) InvalidateRect(wnd, NULL, FALSE); }

/* ---------------------------------------------------------------- files */
static void join(WCHAR *o, const WCHAR *a, const WCHAR *b) { int n = 0; while (*a && n < MAX_PATH - 1) o[n++] = *a++; while (*b && n < MAX_PATH - 1) o[n++] = *b++; o[n] = 0; }
static u8 *load(const WCHAR *p, u32 *n) {                                      /* the whole file and a zero behind it */
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); u8 *d; DWORD got = 0, size;
    if (f == INVALID_HANDLE_VALUE) return NULL;
    size = GetFileSize(f, NULL); d = size < 8u << 20 ? VirtualAlloc(NULL, size + 1, MEM_COMMIT, PAGE_READWRITE) : NULL;
    if (d && (!ReadFile(f, d, size, &got, NULL) || got != size)) { VirtualFree(d, 0, MEM_RELEASE); d = NULL; }
    CloseHandle(f); *n = size; return d;
}
static int copy(const WCHAR *a, const WCHAR *b) {
    u32 n; DWORD wr = 0; HANDLE f; u8 *d = load(a, &n); int ok;
    if (!d) return 0;
    f = CreateFileW(b, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); if (f == INVALID_HANDLE_VALUE) { VirtualFree(d, 0, MEM_RELEASE); return 0; }
    ok = WriteFile(f, d, n, &wr, NULL) && wr == n && FlushFileBuffers(f); CloseHandle(f); VirtualFree(d, 0, MEM_RELEASE); return ok && n;
}
static int starts(const WCHAR *s, const WCHAR *w) { for (; *w; s++, w++) if ((*s >= 'A' && *s <= 'Z' ? *s + 32 : *s) != (*w >= 'A' && *w <= 'Z' ? *w + 32 : *w)) return 0; return 1; }
static int bring(const WCHAR *name, const WCHAR *what) {
    WCHAR a[MAX_PATH], b[MAX_PATH], m[160]; join(a, from, name); join(b, L"\\Temp\\", name);
    if (copy(a, b)) return 1;
    join(m, L"Manca o non si copia: ", name); join(m, m, what); MessageBoxW(NULL, m, L"Android Auto", MB_OK | MB_TOPMOST | MB_SETFOREGROUND); return 0;
}

/* ---------------------------------------------------------------- driver */
static int io(u32 code, const void *in, u32 n, void *o, u32 on, u32 *got) { DWORD g = 0; BOOL r = DeviceIoControl(usb, code, (void *)in, n, o, on, &g, NULL); if (got) *got = g; return r; }
/* the driver stays in memory until the unit is switched off, and its file cannot be replaced meanwhile */
static int loaded(void) {
    u32 v = 0; int r = 0; usb = CreateFileW(L"AAD1:", GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL); if (usb == INVALID_HANDLE_VALUE) return 0;
    r = io(AAD_VERSION, NULL, 0, &v, 4, NULL) && v == AAD_THIS; CloseHandle(usb); usb = INVALID_HANDLE_VALUE; return r;
}
static int state(AadState *s) { memset(s, 0, sizeof *s); return io(AAD_STATE, NULL, 0, s, sizeof *s, NULL); }
static int driver(void) {
    AadCheck c; u32 r = 0, v = 0;
    usb = CreateFileW(L"AAD1:", GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL);
    if (usb == INVALID_HANDLE_VALUE) {
        if (!RegisterDevice(L"AAD", 1, L"\\Temp\\aadrv.dll", 0)) { sayn("driver non caricato, errore", GetLastError()); return 0; }
        usb = CreateFileW(L"AAD1:", GENERIC_READ | GENERIC_WRITE, 3, NULL, OPEN_EXISTING, 0, NULL);
        if (usb == INVALID_HANDLE_VALUE) { sayn("AAD1: non si apre, errore", GetLastError()); return 0; }
    }
    if (!io(AAD_VERSION, NULL, 0, &v, 4, NULL) || v != AAD_THIS) { sayx("driver in memoria, versione", v); sayx("serve", AAD_THIS); say("e' quello di una prova precedente: SPEGNI E RIACCENDI l'auto, poi rilancia"); return 0; }
    sayx("driver, versione", v);
    if (!io(AAD_CHECK, NULL, 0, &c, sizeof c, NULL)) { say("controllo di USBware non riuscito"); return 0; }
    sayn("USBware riconosciuto", c.ok);
    if (!c.ok) { sayx("probe umass", c.ops[0]); sayx("attach umass", c.ops[1]); sayx("detach umass", c.ops[2]); sayx("differenza a", c.bad); sayx("trovato", c.found); say("non e' il software che conosco: mi fermo, nulla e' stato toccato"); return 0; }
    if (!io(AAD_REGISTER, NULL, 0, &r, 4, NULL) || r) { sayx("registrazione della classe", r); return 0; }
    say("driver pronto"); return 1;
}
static u32 ctl(int type, int req, int index, const void *d, u32 n, u8 *back, u32 backlen) {
    static u8 o[8 + 256], a[4 + 64]; u32 i, len = back ? backlen : n;
    o[0] = (u8)type; o[1] = (u8)req; o[2] = o[3] = 0; o[4] = (u8)index; o[5] = 0; o[6] = (u8)len; o[7] = (u8)(len >> 8);
    for (i = 0; i < n; i++) o[8 + i] = ((const u8 *)d)[i];
    if (!io(AAD_CONTROL, o, 8 + n, a, 4 + (back ? backlen : 0), NULL)) return 0xffffffffu;
    if (back) memcpy(back, a + 4, backlen);
    return *(u32 *)a;
}
/* one line about the port: see AadDiag */
static void hexto(char *o, int *k, const char *name, u32 v) { int sh = 28; while (*name) o[(*k)++] = *name++; while (sh && !(v >> sh)) sh -= 4; for (; sh >= 0; sh -= 4) o[(*k)++] = "0123456789abcdef"[v >> sh & 15]; o[*k] = 0; }
static void diag(const char *when, u32 what) {
    AadDiag g; char t[140]; int k = 0;
    if (!io(AAD_DIAG, &what, 4, &g, sizeof g, NULL)) { say("diagnosi rifiutata"); return; }
    if (!g.known) { say("diagnosi: hub sconosciuto"); return; }
    hexto(t, &k, when, g.number); hexto(t, &k, " vista=", g.port); hexto(t, &k, " ora=", g.live); hexto(t, &k, "/", g.live_rc); hexto(t, &k, " pf=", g.pflags); hexto(t, &k, " hub=", g.hub); hexto(t, &k, " bus=", g.bus); hexto(t, &k, " dorme=", g.sleep); hexto(t, &k, " ctl=", g.ctl); hexto(t, &k, " drv=", g.driver ? 1 : 0); hexto(t, &k, " disp=", g.child ? 1 : 0);
    say(t); rpt_s("hook "); rpt_x(g.hook); rpt_nl();
}
/* asks the phone to come back as an Android Auto accessory */
static int accessory(void) {
    static const char *const s[6] = {"Android", "Android Auto", "Android Auto", "1.0", "https://www.android.com/auto/", "MEDIANAV0001"};
    u8 v[2] = {0, 0}; u32 r = ctl(0xc0, 51, 0, NULL, 0, v, 2), n; int i;
    if (r) { sayx("AOA, richiesta 51", r); return 0; }
    sayn("AOA, versione", v[0] | v[1] << 8); if (!(v[0] | v[1] << 8)) return 0;
    for (i = 0; i < 6; i++) { for (n = 0; s[i][n]; n++) ; if ((r = ctl(0x40, 52, i, s[i], n + 1, NULL, 0)) != 0) { sayn("AOA, testo", i); sayx("AOA, errore", r); return 0; } }
    r = ctl(0x40, 53, 0, NULL, 0, NULL, 0); sayx("AOA, avvio", r);                /* the phone may be gone before it answers: not an error */
    return 1;
}
static u32 longest_out, written, wait_max, t_wait, w10, freq, vbytes;
/* counter ticks -> hundredths of a millisecond. Sums of raw ticks overflow after a few minutes */
static u32 cms(u32 d) { return freq < 1000 ? 0 : d > 40000000u ? d / (freq / 1000) * 100 : d * 100 / (freq / 1000); }
static u32 uneven; static volatile u32 out_since; static volatile int out_dead; static AadKick kk; static u32 stuck;
static int send1(const u8 *d, u32 n) {
    u32 r[2] = {0, 0};
    u32 t = now(); BOOL ok; out_since = t | 1; ok = io(AAD_OUT, d, n, r, 8, NULL); out_since = 0; t = now() - t; if (t > longest_out) longest_out = t;
    written++; if (n & 3) uneven++; if (!ok) return -1;
    if (r[0] || r[1] != n) { out_dead = 1; sayx("scrittura USB, esito", r[0]); sayn("byte scritti", r[1]); sayn("su", n); return -1; }
    return 0;
}
/* Sending has a thread of its own. A transfer takes milliseconds, and whoever sends holds the lock that decrypting needs too: music and pictures stood still meanwhile.
 * Every piece stays a transfer of its own, in the same order */
#define OUTS 64
typedef struct { u32 n; u8 d[AAD_BLOCK]; } Out;
static Out *outq; static volatile u32 o_in, o_out; static volatile int stop_write; static HANDLE o_ev; static u32 o_most;
static DWORD writer(void *arg) {
    for (;;) {
        if (o_out == o_in) { if (stop_write) return 0; WaitForSingleObject(o_ev, 100); continue; }
        if (!out_dead) send1(outq[o_out % OUTS].d, outq[o_out % OUTS].n);
        o_out++;                                                                /* only this thread writes o_out, only the holder of the lock writes o_in */
    }
}
static int queue_out(const u8 *d, u32 n) {
    u32 t = now(); Out *o = outq + o_in % OUTS;
    while (o_in - o_out >= OUTS) { if (out_dead || now() - t > 3000) return -1; Sleep(1); }
    if (out_dead) return -1;
    memcpy(o->d, d, n); o->n = n; o_in++; if (o_in - o_out > o_most) o_most = o_in - o_out; SetEvent(o_ev); return 0;
}
static int on_send(void *u, const void *p, u32 n) {
    const u8 *d = p;
    while (n) {                                              /* a transfer that ends with a full packet of 512 has no visible end: never send such a last piece */
        u32 k = n > AAD_BLOCK ? AAD_BLOCK : n; if (k == n && !(k & 511)) k -= 4;
        if (queue_out(d, k)) return -1;
        d += k; n -= k;
    }
    return 0;
}

/* ---------------------------------------------------------------- pictures: from "work" to the main thread */
#define SLOTS 16
static struct { u8 *d; u32 cap, n, t, ms; } slot[SLOTS]; static volatile u32 q_in, q_out; static u32 lost;
static HANDLE ev_pic;
static u32 clk(void) { LARGE c; QueryPerformanceCounter(&c); return c.lo >> 4 | c.hi << 28; }
/* The phone may send a picture for every "shown" it got. In the car it had 16 on the way although we allow one, and the delay grew the longer it ran: it seems to send messages
 * that it does not count while we answered all of them, and every such answer is one more picture that waits here. So: count what came and what was answered. More on the way than
 * allowed = that many answers too many, and the next ones are kept back. A phone that counts like us never notices */
static u32 v_got, v_done, v_debt, v_held, v_ms; static volatile int v_owe;
static void got_one(void) { u32 k; EnterCriticalSection(&cs_q); v_got++; k = v_got - v_done; if (k > AAP_VIDEO_UNACKED && k - AAP_VIDEO_UNACKED > v_debt) v_debt = k - AAP_VIDEO_UNACKED; v_ms = now(); LeaveCriticalSection(&cs_q); }
static void answer_one(void) {
    int hold; EnterCriticalSection(&cs_q); v_done++; hold = v_debt > 0; if (hold) { v_debt--; v_held++; v_owe = 1; } LeaveCriticalSection(&cs_q);
    if (!hold && aa && !over) aap_shown(aa);
}
/* and if that was one too many, the picture would stand: nothing came for a while and nothing is left to draw, so give one back */
static void answer_owed(void) { if (v_owe && v_done == v_got && now() - v_ms > 300) { v_owe = 0; if (aa && !over) aap_shown(aa); } }
static void on_video(void *u, const u8 *d, u32 n) {
    u32 i = q_in % SLOTS; got_one();
    if (q_in - q_out >= SLOTS) { lost++; answer_one(); return; }
    if (slot[i].cap < n) { if (slot[i].d) VirtualFree(slot[i].d, 0, MEM_RELEASE); slot[i].cap = (n + 65535) & ~65535u; slot[i].d = VirtualAlloc(NULL, slot[i].cap + 8192, MEM_COMMIT, PAGE_READWRITE); if (!slot[i].d) { slot[i].cap = 0; lost++; answer_one(); return; } }
    vbytes += n; memcpy(slot[i].d, d, n); slot[i].n = n; slot[i].t = clk(); slot[i].ms = now();
    EnterCriticalSection(&cs_q); q_in++; LeaveCriticalSection(&cs_q); SetEvent(ev_pic);
}
static H264 *dec; static u32 shown, last_shown, pics, errs, t_dec, t_show, shown_id[(PW / 16) * (PH / 16) * 4];
static void show(const H264Pic *p) {
    const u32 *id = h264_ids(dec); u32 *o = shown_id; int x, y, w = p->w / 16, h = p->h / 16, bx0 = 0, bx1 = -1, by0 = 0;
    for (y = 0; y <= h; y++) {                                                  /* same number = same pixels: only the rest is converted */
        int x0 = 999, x1 = -1;
        if (y < h) for (x = 0; x < w; x++, id += 4, o += 4)
            if (id[0] != o[0] || id[1] != o[1] || id[2] != o[2]) { o[0] = id[0]; o[1] = id[1]; o[2] = id[2]; y2r_block(p, x, y, bits, PW * 2); if (x < x0) x0 = x; x1 = x; }
        if (bx1 >= 0) {                                                         /* rows with much the same extent go to the screen in one piece */
            int n0 = x0 < bx0 ? x0 : bx0, n1 = x1 > bx1 ? x1 : bx1;
            if (x1 >= 0 && (n1 - n0 + 1) * (y - by0 + 1) <= (bx1 - bx0 + 1) * (y - by0) + (x1 - x0 + 1) + 16) { bx0 = n0; bx1 = n1; continue; }
            if (!cam) BitBlt(dc, bx0 * 16, by0 * 16, (bx1 - bx0 + 1) * 16, (y - by0) * 16, mdc, bx0 * 16, by0 * 16, SRCCOPY); bx1 = -1;
        }
        if (x1 >= 0) { bx0 = x0; bx1 = x1; by0 = y; }
    }
}
/* When may the phone send the next picture? Told before decoding, it comes while we work: no time is lost, but it may lie and wait. Told after decoding, nothing waits, but we
 * may. So it depends on what happened to the last one: a queue is delay */
static u32 late, t_touch, touch_sum, touch_n, touch_max; static volatile int stop_draw;
static void pictures(void) {
    while (q_out != q_in) {
        u32 i = q_out % SLOTS, n = slot[i].n, k, s = 0; const u8 *d = slot[i].d; int ready = 0, behind = q_in - q_out > 1, told = 0, waited = cms(clk() - slot[i].t) > 800;
        if (stop_draw) return;
        if (waited) late++; else { told = 1; answer_one(); }
        for (k = 0; k <= n; k++) {
            if (k < n && !(k + 3 <= n && !d[k] && !d[k + 1] && d[k + 2] == 1)) continue;
            if (s) {
                u32 e = k, a = clk(); int r; while (e > s && !d[e - 1]) e--;
                r = e > s ? h264_nal(dec, d + s, (int)(e - s)) : 0; t_dec += cms(clk() - a);
                if (r < 0 && errs++ < 5) sayn("decoder, errore", r);
                if (r == 1) { static int colour; pics++; ready = 1; if (h264_colour(dec) != colour) { colour = h264_colour(dec); y2r_init_colour(colour); memset(shown_id, 0, sizeof shown_id); } }
            }
            s = k + 3; k += 2;
        }
        if (!told) answer_one();
        if (ready && phase != P_VIDEO && phase != P_END) { RECT all = {0, 0, PW, PH}; HANDLE b = CreateSolidBrush(0); phase = P_VIDEO; say("prima immagine"); sayn("colori (1 = gamma piena, 2 = BT.709)", h264_colour(dec)); if (!cam) FillRect(dc, &all, b); DeleteObject(b); }
        /* A phone that is faster than the decoder keeps the queue full for as long as the picture moves. "Skip while behind" alone then shows nothing at all, so: never skip for long */
#ifdef AA_OLD_SKIP
        if (ready && !behind && phase == P_VIDEO) {
#else
        if (ready && phase == P_VIDEO && (!behind || now() - last_shown > 70)) {
#endif
            u32 a = clk(); show(h264_pic(dec)); t_show += cms(clk() - a); shown++; last_shown = now();
            if (t_touch && (int)(slot[i].ms - t_touch) > 0) { u32 g = last_shown - t_touch; t_touch = 0; if (g < 3000) { touch_sum += g; touch_n++; if (g > touch_max) touch_max = g; } } }
        { u32 w = cms(clk() - slot[i].t); t_wait += w; if (w / 100 > wait_max) wait_max = w / 100; if (w / 100 > w10) w10 = w / 100; }
        EnterCriticalSection(&cs_q); q_out++; LeaveCriticalSection(&cs_q);
    }
}
/* The pictures have a thread of their own, below the one with the window: a finger must not wait for a picture */
static DWORD drawer(void *arg) { while (!stop_draw) { pictures(); WaitForSingleObject(ev_pic, 50); } return 0; }

/* ---------------------------------------------------------------- sound */
#define ABUF 24
#ifndef AA_CUSHION
#define AA_CUSHION 250                          /* ms of sound to collect before it starts. It comes in pieces of 43 ms and not evenly: without a reserve every late piece is a gap */
#endif
#define AA_TOO_MUCH 700                         /* ms that wait: more is dropped, or the sound would stay behind for good */
#define ASIZE 16384
typedef struct { HANDLE h; int tried; WAVEHDR hdr[ABUF]; u8 *mem; int next, paused; u32 dropped, bytes, wrote, bad, peak, gaps, ms, per_ms; } Snd;
static Snd snd[3]; static volatile int snd_started;                         /* the phone began to play */
static u32 waiting(Snd *s) { u32 n = 0; int i; for (i = 0; i < ABUF; i++) if (!(*(volatile u32 *)&s->hdr[i].dwFlags & WHDR_DONE)) n += s->hdr[i].dwBufferLength; return n; }
/* a short sound that ends before the reserve is full has to be heard too */
static void sound_tick(void) { int i; for (i = 0; i < 3; i++) if (snd[i].h && snd[i].paused && now() - snd[i].ms > 300 && waiting(snd + i)) { snd[i].paused = 0; waveOutRestart(snd[i].h); } }
static void on_audio(void *u, int ch, const u8 *d, u32 n) {
#ifndef AA_NO_SOUND
    Snd *s = snd + (ch - AAP_MEDIA); int i; if (!n) snd_started = 1;
    if (!s->tried) {
        WAVEFORMATEX f; int rate, c; u32 r; s->tried = 1; aap_audio_rate(ch, &rate, &c); memset(&f, 0, sizeof f);
        f.wFormatTag = 1; f.nChannels = (u16)c; f.nSamplesPerSec = rate; f.wBitsPerSample = 16; f.nBlockAlign = (u16)(2 * c); f.nAvgBytesPerSec = rate * 2 * c; s->per_ms = rate * 2 * c / 1000;
        s->mem = VirtualAlloc(NULL, ABUF * ASIZE, MEM_COMMIT, PAGE_READWRITE); r = s->mem ? waveOutOpen(&s->h, WAVE_MAPPER, &f, 0, 0, 0) : 7;
        if (r) { s->h = NULL; sayn("audio non disponibile, canale", ch); sayn("esito di waveOutOpen", r); }
        else for (i = 0; i < ABUF; i++) { s->hdr[i].lpData = (char *)s->mem + i * ASIZE; s->hdr[i].dwBufferLength = ASIZE; waveOutPrepareHeader(s->h, s->hdr + i, sizeof(WAVEHDR)); s->hdr[i].dwFlags |= WHDR_DONE; }
    }
    if (n) { const i16 *v = (const i16 *)d; u32 q; s->bytes += n; if (!((u32)d & 1)) for (q = 0; q < n / 2; q += 16) { u32 y = v[q] < 0 ? -v[q] : v[q]; if (y > s->peak) s->peak = y; } }
    if (s->h && n) {
        u32 left = waiting(s);
        if (!left && !s->paused) { if (s->wrote && now() - s->ms < 1000) s->gaps++; s->paused = 1; waveOutPause(s->h); }
        s->ms = now(); if (left > s->per_ms * AA_TOO_MUCH) { s->dropped++; return; }
    }
    while (s->h && n) {
        WAVEHDR *h = s->hdr + s->next; u32 k = n > ASIZE ? ASIZE : n;
        if (!(*(volatile u32 *)&h->dwFlags & WHDR_DONE)) { s->dropped++; break; }                /* never wait here: the pictures come through this thread too */
        memcpy(h->lpData, d, k); h->dwBufferLength = k; h->dwFlags &= ~WHDR_DONE; if (waveOutWrite(s->h, h, sizeof(WAVEHDR))) { s->bad++; h->dwFlags |= WHDR_DONE; } else s->wrote++;
        s->next = (s->next + 1) % ABUF; d += k; n -= k;
    }
    if (s->h && s->paused && waiting(s) >= s->per_ms * AA_CUSHION) { s->paused = 0; waveOutRestart(s->h); }
#endif
}
/* ---------------------------------------------------------------- the unit's sound source, see source.h */
#ifndef AA_SOURCE
#define AA_SOURCE 5                             /* 0 radio, 1 AUX, 2 USB, 3 iPod, 4 DAB, 5 Bluetooth. -1: leave it alone */
#endif
static int src_old = -1, src_set;
static int src_ready; static u32 src_at;
/* With the source alone nothing is heard: the unit keeps media silent after a player has paused, and its menu lifts that when it starts one. So do we, once the change of source is
 * over, and again whenever the phone starts to play */
static void media_on(void) { if (src_ready && source_now() == AA_SOURCE) { static int told; int r = unit_tell(UNIT_MEDIA_MUTE, 0); if (told++ < 3) sayn("audio multimediale riattivato", r); } }
static void source_on(void) {
    if (AA_SOURCE < 0) return;
    src_old = source_now(); sayn("sorgente audio di prima", src_old); src_ready = 1; if (src_old < 0) return;
    if (src_old == AA_SOURCE) { media_on(); return; }
    src_set = unit_tell(UNIT_SOURCE, AA_SOURCE); src_at = now(); say(src_set ? "sorgente audio: chiesto il Bluetooth" : "sorgente audio: non cambiata (finestra o versione di MicomManager diversa)");
}
static void source_back(void) {                                                 /* only if it is still the one we chose: the driver may have picked another */
    int n = source_now(); if (!src_set) return; src_set = 0; sayn("sorgente audio alla fine", n);
    if (n == AA_SOURCE && src_old <= 5 && unit_tell(UNIT_SOURCE, src_old)) sayn("sorgente audio rimessa", src_old);
}
static void sound_off(void) { int i, k; for (i = 0; i < 3; i++) if (snd[i].h) { waveOutReset(snd[i].h); for (k = 0; k < ABUF; k++) waveOutUnprepareHeader(snd[i].h, snd[i].hdr + k, sizeof(WAVEHDR)); waveOutClose(snd[i].h); snd[i].h = NULL; } }

/* ---------------------------------------------------------------- the conversation with the phone */
static void on_lock(void *u, int on) { if (on) EnterCriticalSection(&cs_send); else LeaveCriticalSection(&cs_send); }
static u32 on_ms(void *u) { return now(); }
static void on_log(void *u, const char *s, int v, int has) { out(s, v, has); }
/* what came from the phone, for the case that it does not decrypt: the last 256 KB as they came, and the last transfers */
#define RING (256u << 10)
static u8 *ring; static u32 ring_n, reads, odd, touches; static struct { u32 rc, n, t; } last_rd[16];
static void keep(const u8 *d, u32 n) { while (ring && n) { u32 at = ring_n % RING, k = RING - at; if (k > n) k = n; memcpy(ring + at, d, k); ring_n += k; d += k; n -= k; } }
static void dump(u32 failed_at) {
    HANDLE f; DWORD w; u32 head[4], at = ring_n % RING, i;
    sayn("dati ricevuti, KB", failed_at >> 10); sayn("letture USB", reads); sayn("letture con esito strano", odd); sayn("tocchi inviati", touches);
    for (i = 0; i < 16; i++) { u32 k = (reads + i) % 16; rpt_s("lettura esito "); rpt_x(last_rd[k].rc); rpt_s(" byte "); rpt_u(last_rd[k].n); rpt_s(" ms "); rpt_u(last_rd[k].t); rpt_nl(); }
    if (!ring || (f = CreateFileW(L"\\Temp\\aa_dump.bin", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)) == INVALID_HANDLE_VALUE) return;
    head[0] = 0x31504d44; head[1] = ring_n; head[2] = failed_at; head[3] = RING; WriteFile(f, head, 16, &w, NULL);
    if (ring_n > RING) WriteFile(f, ring + at, RING - at, &w, NULL);
    WriteFile(f, ring, at, &w, NULL); CloseHandle(f); say("registrazione salvata (aa_dump.bin)");
}
static void on_damage(void *u, int frame, int ch) {
    AaRepair *r = &aa_tls_repair; int i; if (r->count > 40) return;
    rpt_s("rovinato: blocco "); rpt_u(frame); rpt_s(" canale "); rpt_u(ch); rpt_s(" lungo "); rpt_u(r->len); rpt_s(" ricevuti "); rpt_u(ring_n);
    if (r->at < 0) { rpt_s(" posizione ignota h"); for (i = 0; i < 4; i++) { rpt_s(" "); rpt_x(r->h[i]); } rpt_s(" d"); for (i = 0; i < 4; i++) { rpt_s(" "); rpt_x(r->d[i]); } }
    else { rpt_s(" RIPARATO al byte "); rpt_u(r->at); rpt_s(" bit"); for (i = 0; i < 4; i++) { rpt_s(" "); rpt_x(r->x[i]); } }
    rpt_nl();
}
/* One thread only reads, always. The phone may stop taking our data until we have taken its data, so whoever writes must never be the one who should read */
#define BLOCKS 256
typedef struct { u32 rc, n, t; u8 d[AAD_BLOCK]; } Block;
static Block *blk; static volatile u32 b_in, b_out; static volatile int stop_read; static HANDLE b_ev; static u32 b_most, full;
static DWORD reader(void *arg) {
    static u32 in[2 + AAD_BLOCK / 4]; u32 ask[2] = {AAD_BLOCK, 10000};
    while (!stop_read) {
        Block *b; int ok = io(AAD_IN, ask, 8, in, sizeof in, NULL);
        while (b_in - b_out >= BLOCKS && !stop_read) { full++; Sleep(2); }
        if (stop_read) break;
        b = blk + b_in % BLOCKS; b->rc = ok ? in[0] : AAD_REFUSED; b->n = ok ? in[1] : 0; b->t = now(); if (b->n) memcpy(b->d, in + 2, b->n);
        EnterCriticalSection(&cs_q); b_in++; if (b_in - b_out > b_most) b_most = b_in - b_out; LeaveCriticalSection(&cs_q); SetEvent(b_ev);
        if (b->rc && !b->n) Sleep(50);
    }
    return 0;
}
static void queue_say(void) { int i; rpt_s("coda del controller"); for (i = 0; i < 4; i++) { rpt_s(" "); rpt_x(kk.queue[i]); } rpt_nl(); sayx("coda del controller, stato", kk.queue[2]); }
/* looks every 20 ms whether a transfer hangs, and why */
static DWORD watcher(void *arg) {
    u32 told = 0;
    while (!stop_read) {
        u32 t = out_since; Sleep(20); if (stop_read) break;
        io(AAD_KICK, NULL, 0, &kk, sizeof kk, NULL);
        if (t && t == out_since && t != told && now() - t > 300) { told = t; if (stuck++ < 5) { sayn("scrittura ferma da ms", now() - t); sayx("stato del controller", kk.token[0]); sayn("blocchi letti che aspettano", b_in - b_out); queue_say(); } }
    }
    return 0;
}
static int session(void) {
    static AapConfig c; u32 i, quiet = 0, bad = 0; AadState s; int reached; HANDLE tr, tw, to; DWORD tid;
    c.send = on_send; c.lock = on_lock; c.ms = on_ms; c.log = on_log; c.video = on_video; c.audio = on_audio; c.damage = on_damage;
#ifndef AA_CABLE_ONLY
    { u32 n; c.cert = (const char *)load(L"\\Temp\\aa_cert.pem", &n); c.certlen = n + 1; c.key = (const char *)load(L"\\Temp\\aa_key.pem", &n); c.keylen = n + 1; if (!c.cert || !c.key) { say("certificato o chiave illeggibili"); return 0; } }
#endif
    for (i = 0; i < 16; i++) { LARGE t; MEMORYSTATUS m; QueryPerformanceCounter(&t); GlobalMemoryStatus(&m); ((u32 *)c.seed)[i] = t.lo ^ now() << 7 ^ m.dwAvailPhys << 3 ^ i << 28; Sleep(1 + (t.lo & 1)); }
    aa = aap_open(&c); if (!aa) { say("memoria finita"); return 0; }
    ring = VirtualAlloc(NULL, RING, MEM_COMMIT, PAGE_READWRITE);
    say("invio la versione"); tell(L"Guarda il telefono e conferma, se chiede qualcosa");
    blk = VirtualAlloc(NULL, BLOCKS * sizeof(Block), MEM_COMMIT, PAGE_READWRITE); b_ev = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!blk || !b_ev) { say("memoria finita"); return 0; }
    outq = VirtualAlloc(NULL, OUTS * sizeof(Out), MEM_COMMIT, PAGE_READWRITE); o_ev = CreateEventW(NULL, FALSE, FALSE, NULL); if (!outq || !o_ev || !(to = CreateThread(NULL, 0, writer, NULL, 0, &tid))) { say("memoria finita"); return 0; }
    CeSetThreadPriority(to, 249);
    tr = CreateThread(NULL, 0, reader, NULL, 0, &tid); tw = CreateThread(NULL, 0, watcher, NULL, 0, &tid);
    if (!tr) { say("il thread di lettura non parte"); return 0; }
    CeSetThreadPriority(tr, 248); if (tw) CeSetThreadPriority(tw, 249);
    if (aap_start(aa) == 0) while (!(quit && bye_at && now() - bye_at > 2000)) {                             /* the goodbye still needs somebody who reads */
        Block *b; u32 n;
        if (out_dead) break;
        if (b_out == b_in) { WaitForSingleObject(b_ev, 100); continue; }
        b = blk + b_out % BLOCKS; n = b->n;
        last_rd[reads % 16].rc = b->rc; last_rd[reads % 16].n = n; last_rd[reads % 16].t = b->t - t_begin; reads++;
        if (b->rc && b->rc != AAD_LATE && odd++ < 4) { sayx("lettura USB con esito", b->rc); sayn("byte arrivati", n); }
        keep(b->d, n);
        if (n) { quiet = bad = 0; if (aap_feed(aa, b->d, n) < 0) break; }
        if (b->rc) {
            if (!state(&s) || s.kind != AAD_ACCESSORY) { say("il telefono non c'e' piu'"); break; }
            if (!n) { sayx("lettura USB, esito", b->rc); if (++quiet >= 6) { say("un minuto senza risposta: mi fermo"); break; } if (b->rc != AAD_LATE && ++bad > 6) { say("troppi errori di lettura"); break; } }
        }
        EnterCriticalSection(&cs_q); b_out++; LeaveCriticalSection(&cs_q);
    }
#ifndef AA_CABLE_ONLY
    if (!quit && !bye_at && state(&s) && s.kind == AAD_ACCESSORY) {                                          /* it ended by itself: is the phone still talking? */
        u32 at = ring_n, had = b_in - b_out, k; Sleep(1500);
        sayn("blocchi letti in attesa", had); sayn("arrivati dopo la caduta", b_in - b_out - had);
        for (k = b_out + (aap_broken(aa) != 0); k != b_in; k++) keep(blk[k % BLOCKS].d, blk[k % BLOCKS].n);
        diag("H porta ", 1); dump(at);
    }
#endif
    over = 1; stop_write = 1; SetEvent(o_ev); WaitForSingleObject(to, 1500); stop_read = 1;
    reached = aap_state(aa); return reached;
}
static DWORD work(void *arg) {
    AadState s; u32 seen = 0, since = now(), tries = 0, last = 99, asked = 0, seen_at = 0, step = 0, hint = 0;
    if (!driver()) { tell(L"Driver non adatto: leggi qui sotto"); goto end; }
    /* does the unit let go of the stick? In the old tests its folder was still there long after. Says whether that begins here, before any phone */
    if (from[0] && !home) {
        WCHAR a[MAX_PATH]; u32 t = now(); join(a, from, EXE); tell(L"Togli la chiavetta (NON collegare ancora il telefono)");
        while (!quit && GetFileAttributesW(a) != 0xffffffffu && now() - t < 60000) Sleep(200);
        if (GetFileAttributesW(a) == 0xffffffffu) sayn("chiavetta smontata, ms", now() - t); else say("ATTENZIONE: dopo 60 s la chiavetta risulta ancora montata");
    }
    tell(home ? L"Android Auto: collega il telefono (sbloccato)" : L"Ora collega il telefono (sbloccato)");
    if (home && state(&s) && s.kind == AAD_ACCESSORY) {                                         /* still there from the last time: its pipes were given back, only a new connection opens them again */
        u32 was = s.change; say("telefono rimasto dalla volta prima"); tell(L"Scollega il telefono e ricollegalo");
        while (!quit && state(&s) && s.change == was) Sleep(100);
        since = now();
    }
    while (!quit) {
        if (!state(&s)) { say("il driver non risponde"); break; }
        if (s.change != seen) { seen = s.change; since = now(); }
        if (s.kind != last) { last = s.kind; sayn(s.kind == AAD_ACCESSORY ? "telefono in modo accessorio" : s.kind == AAD_PHONE ? "telefono visto (ADB)" : "nessun telefono", s.attaches); if (s.kind) { sayx("identificativo", s.ids); } if (s.kind == AAD_ACCESSORY) { sayx("endpoint IN", s.ep_in); sayx("endpoint OUT", s.ep_out); } }
        if (home && !asked && !s.kind && !hint && now() - since > 15000) { hint = 1; tell(L"Collega il telefono. Se lo e' gia', scollega e ricollega"); }
        if (s.kind == AAD_ACCESSORY && now() - since > 500) { session(); break; }
        if (s.kind == AAD_PHONE && !asked && now() - since > 4000) {                             /* it settles first: a Samsung comes and goes when its mode changes */
            if (tries++ == 3) { say("AOA non riuscito"); break; }
            tell(L"Chiedo al telefono Android Auto..."); diag("A porta ", 1);
            if (accessory()) { asked = now(); seen_at = s.change; } else since = now();
        }
        if (asked && s.kind == AAD_PHONE && s.change == seen_at) {                               /* it went away, and USBware has not noticed */
            if (!step && now() - asked > 8000) { step = 1; say("il distacco non arriva"); diag("B porta ", 1); diag("sveglia ", 2); }
            if (step == 1 && now() - asked > 14000) { step = 2; diag("C porta ", 1); }
            if (step == 2 && now() - asked > 20000) { say("il distacco non e' arrivato nemmeno dopo la sveglia"); break; }
        }
        if (asked && s.kind == AAD_NOTHING && now() - since > 20000) { say("staccato, ma non torna come accessorio"); diag("D porta ", 1); break; }
        if (asked && s.kind == AAD_PHONE && s.change != seen_at && now() - since > 4000) { say("tornato come telefono, riprovo"); asked = 0; step = 0; }
        Sleep(100);
    }
end:
    over = 1; SetEvent(ev); return 0;
}

/* ---------------------------------------------------------------- window */
static void box(HANDLE d, const RECT *r, u32 bg, const WCHAR *s, u32 fg, HANDLE font, u32 fmt) { HANDLE b = CreateSolidBrush(bg), o; RECT q = *r; FillRect(d, r, b); DeleteObject(b); o = SelectObject(d, font); SetBkMode(d, TRANSPARENT); SetTextColor(d, fg); DrawTextW(d, s, -1, &q, fmt); SelectObject(d, o); }
static const RECT button = {600, 410, 790, 470};
static void paint(HWND h) {
    static HANDLE f1, f2; PAINTSTRUCT ps; HANDLE d = BeginPaint(h, &ps); int i;
    if (phase == P_VIDEO) BitBlt(d, 0, 0, PW, PH, mdc, 0, 0, SRCCOPY);
    else {
        RECT r = {0, 0, PW, 60}; u32 n;
        if (!f1) { LOGFONTW f; memset(&f, 0, sizeof f); f.lfHeight = -26; f.lfWeight = 700; f1 = CreateFontIndirectW(&f); f.lfHeight = -14; f.lfWeight = 400; f2 = CreateFontIndirectW(&f); }
        box(d, &r, RGB(20, 60, 110), big, RGB(255, 255, 255), f1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        r.top = 60; r.bottom = 410; { HANDLE b = CreateSolidBrush(0); RECT z = {0, 60, PW, PH}; FillRect(d, &z, b); DeleteObject(b); }
        EnterCriticalSection(&cs_log); n = nline;
        for (i = 0; i < LINES; i++) if (n + i >= LINES) { RECT l = {10, 62 + 16 * i, PW - 10, 78 + 16 * i}; box(d, &l, 0, line[(n + i) % LINES], RGB(210, 210, 210), f2, DT_SINGLELINE); }
        LeaveCriticalSection(&cs_log);
        box(d, &button, RGB(150, 40, 30), phase == P_END ? L"ESCI" : L"FINE", RGB(255, 255, 255), f1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    EndPaint(h, &ps);
}
static u32 corner, moved; static int down, lx, ly, leave, cancelled; static u32 cam_at;
static i32 proc(HWND h, u32 m, u32 wp, i32 lp) {
    int x = (i16)lp, y = lp >> 16;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_PAINT) { paint(h); return 0; }
    if (m == WM_LBUTTONDOWN) {
        if (phase != P_VIDEO) { if (x >= button.left - 20 && y >= button.top - 20) { if (phase == P_END) leave = 1; else quit = cancelled = 1; } return 0; }
        down = 1; lx = x; ly = y; corner = x < 60 && y < 60 ? now() | 1 : 0; touches++; if (!t_touch) t_touch = now() | 1; aap_touch(aa, x, y, AAP_TOUCH_DOWN); return 0;
    }
    if (m == WM_MOUSEMOVE && down) { if (x >= 60 || y >= 60) corner = 0; if (now() - moved >= 25 && (x != lx || y != ly)) { moved = now(); lx = x; ly = y; if (!t_touch) t_touch = now() | 1; aap_touch(aa, x, y, AAP_TOUCH_MOVE); } return 0; }
    if (m == WM_LBUTTONUP && down) { down = 0; corner = 0; aap_touch(aa, x, y, AAP_TOUCH_UP); return 0; }
    return DefWindowProcW(h, m, wp, lp);
}
static void average(const char *s, u32 t, u32 n) { if (n) sayn(s, t / n); }
/* one line in the report for every 10 seconds: only there it shows whether the phone sends little or we are slow */
static void every10(void) {
    static u32 t0, p, s, b, d, sh, a; u32 t = now(); if (!t0) t0 = t; if (t - t0 < 10000) return;
    rpt_u((t - t_begin) / 1000); rpt_s(" s: arrivate "); rpt_u(pics - p); rpt_s(" mostrate "); rpt_u(shown - s); rpt_s(" video KB "); rpt_u((vbytes - b) >> 10); rpt_s(" tutto KB "); rpt_u((ring_n - a) >> 10);
    rpt_s(" decodifica ms "); rpt_u((t_dec - d) / 100); rpt_s(" schermo ms "); rpt_u((t_show - sh) / 100); rpt_s(" attesa max ms "); rpt_u(w10); rpt_s(" trattenuti "); rpt_u(v_held); rpt_s(" perse "); rpt_u(lost); rpt_s(" coda lettura "); rpt_u(b_in - b_out); rpt_s(" audio interrotto "); rpt_u(snd[0].gaps); rpt_nl();
    t0 = t; p = pics; s = shown; b = vbytes; d = t_dec; sh = t_show; a = ring_n; w10 = 0;
}

int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show_) {
    WCHAR me[MAX_PATH]; WNDCLASSW wc; BITMAPINFO565 bi; HANDLE bmp, th, td; LARGE q; MSG m; void *mem; int i, last = -1, gone = 0, saved = 0, away = 0; u32 ping = 0, ended = 0, look = 0, det = 0; DWORD tid;
    me[0] = 0; GetModuleFileNameW(NULL, me, MAX_PATH);
    if (!(me[0] == '\\' && (me[1] | 32) == 't' && (me[2] | 32) == 'e' && (me[3] | 32) == 'm' && (me[4] | 32) == 'p' && me[5] == '\\')) {     /* first life: on the stick */
        PROCESS_INFORMATION pi; for (i = 0; me[i]; i++) if (me[i] == '\\') last = i;
        for (i = 0; i <= last; i++) from[i] = me[i];
        from[i] = 0;
        if (!loaded() && !bring(L"aadrv.dll", L" (vedi LEGGIMI)")) TerminateProcess(CE_CURPROC, 1);
#ifndef AA_CABLE_ONLY
        if (!bring(L"aa_cert.pem", L" (vedi LEGGIMI)") || !bring(L"aa_key.pem", L" (vedi LEGGIMI)")) TerminateProcess(CE_CURPROC, 1);
#endif
        if (!bring(EXE, L"")) TerminateProcess(CE_CURPROC, 1);
        join(me, L"\\Temp\\", EXE);
        if (!CreateProcessW(me, from, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi)) MessageBoxW(NULL, L"Il programma in \\Temp non parte", L"Android Auto", MB_OK | MB_TOPMOST);
        TerminateProcess(CE_CURPROC, 0);
    }
    for (i = 0; cmd && cmd[i] && i < MAX_PATH - 20; i++) from[i] = cmd[i];
    from[i] = 0; home = starts(from, HOME); t_begin = now();
    InitializeCriticalSection(&cs_send); InitializeCriticalSection(&cs_log); InitializeCriticalSection(&cs_q); ev = CreateEventW(NULL, FALSE, FALSE, NULL); ev_pic = CreateEventW(NULL, FALSE, FALSE, NULL);
    rpt_open("aa", me, L"aa_report.txt"); say("Android Auto per MediaNav, versione 18 (" __DATE__ ")");
    mem = VirtualAlloc(NULL, h264_need(PW, PH) + 64, MEM_COMMIT, PAGE_READWRITE);
    if (!mem) { say("memoria finita"); rpt_close(); TerminateProcess(CE_CURPROC, 2); }
    dec = h264_open((void *)(((u32)mem + 31) & ~31u), PW, PH); y2r_init_colour(0);
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"StarterAA"; RegisterClassW(&wc);
    wnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"aa", WS_POPUP | WS_VISIBLE, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, inst, NULL);
    dc = GetDC(wnd); mdc = CreateCompatibleDC(dc);
    memset(&bi, 0, sizeof bi); bi.biSize = 40; bi.biWidth = PW; bi.biHeight = -PH; bi.biPlanes = 1; bi.biBitCount = 16; bi.biCompression = BI_BITFIELDS; bi.mask[0] = 0xf800; bi.mask[1] = 0x07e0; bi.mask[2] = 0x001f;
    bmp = CreateDIBSection(mdc, &bi, 0, (void **)&bits, NULL, 0);
    if (!wnd || !bmp || !bits) { say("niente finestra o bitmap"); rpt_close(); TerminateProcess(CE_CURPROC, 3); }
    SelectObject(mdc, bmp); QueryPerformanceFrequency(&q); freq = q.lo >> 4 | q.hi << 28;
    tell(L"Preparo il driver...");
    td = CreateThread(NULL, 0x20000, drawer, NULL, 0x10000, &tid); CeSetThreadPriority(CE_CURTHREAD, 250);
    th = CreateThread(NULL, 0x20000, work, NULL, 0x10000, &tid);
    if (!th) { say("il thread non parte"); over = 1; }
    else CeSetThreadPriority(th, 250);                                          /* normal is 251. The one that reads goes before the pictures: it waited 20 ms for every 4 KB */
    while (!leave) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (now() - cam_at >= 50) {
            int v = camera(); cam_at = now();
            if (v && !cam) { cam = 1; ShowWindow(wnd, SW_HIDE); if (down) { down = 0; corner = 0; aap_touch(aa, lx, ly, AAP_TOUCH_UP); } say("retrocamera: ci togliamo"); }
            else if (!v && cam) { ShowWindow(wnd, 8); cam = 0; InvalidateRect(wnd, NULL, FALSE); say("retrocamera finita"); }          /* 8: show, without the focus */
        }
        if (phase != P_END) {
            if (phase == P_VIDEO) { static int src_done; if (!src_done) { src_done = 1; source_on(); } if (src_at && now() - src_at > 1500) { src_at = 0; media_on(); } if (snd_started) { snd_started = 0; if (!src_at) media_on(); } sound_tick(); answer_owed(); every10(); }
            if (aa && !over && now() - ping > 1500) { ping = now(); aap_ping(aa); }
            if (corner && now() - corner > 3000) { corner = 0; quit = 1; }
            if (now() - t_begin > AA_MINUTES * 60000u && !home) quit = 1;
            if (home && phase != P_VIDEO && now() - t_begin > 600000) quit = cancelled = 1;         /* nobody came for ten minutes */
            if (quit && !bye_at) { bye_at = now() | 1; say("chiusura richiesta"); if (aa && !over) aap_bye(aa); }
            if (over || (bye_at && now() - bye_at > 2500)) {                       /* the end: pipes back while the phone is still there */
                u32 r = 0; stop_draw = 1; SetEvent(ev_pic); if (td) WaitForSingleObject(td, 3000); phase = P_END; if (usb != INVALID_HANDLE_VALUE) { io(AAD_RELEASE, NULL, 0, &r, 4, NULL); sayn("pipe rilasciate, trasferimenti rimasti", r); }
                quit = 1; if (th) WaitForSingleObject(th, 5000);
                sound_off(); source_back();
                if (written) { sayn("immagini", pics); sayn("immagini mostrate", shown); sayn("errori del decoder", errs); sayn("immagini perse", lost); sayn("blocchi ricalcolati e giusti", aa_tls_second_ok); sayn("blocchi rovinati e RIPARATI", aa_tls_mended); sayn("scritture USB", written); sayn("scritture non multiple di 4", uneven); sayn("scritture sbloccate da noi", kk.saved[0]); sayn("letture sbloccate da noi", kk.saved[1]); sayn("scritture perse e riagganciate", kk.linked[0]); sayn("letture perse e riagganciate", kk.linked[1]); sayn("scritture ferme oltre 60 ms", kk.stood); if (kk.stood) queue_say(); sayn("scritture ferme oltre 300 ms", stuck); sayn("coda di scrittura, massimo", o_most); sayn("permessi in eccesso trattenuti", v_held); sayn("coda di lettura, massimo", b_most); sayn("scrittura piu' lunga, ms", longest_out); sayn("attesa massima di un'immagine, ms", wait_max); if (touch_n) { sayn("dal tocco all'immagine, media ms", touch_sum / touch_n); sayn("dal tocco all'immagine, massimo ms", touch_max); } sayn("immagini che hanno fatto coda", late); average("attesa media di un'immagine, centesimi di ms", t_wait, pics); sayn("blocchi rovinati, usati lo stesso", aa_tls_damaged); sayn("blocchi ricevuti, KB", ring_n >> 10); average("decodifica, centesimi di ms", t_dec, pics); average("schermo, centesimi di ms", t_show, shown); for (i = 0; i < 3; i++) { sayn("audio, canale", AAP_MEDIA + i); sayn("  arrivati KB", snd[i].bytes >> 10); sayn("  volume massimo nei dati (0-32768)", snd[i].peak); sayn("  pezzi suonati", snd[i].wrote); sayn("  pezzi saltati", snd[i].dropped); sayn("  interruzioni", snd[i].gaps); sayn("  pezzi rifiutati da waveOut", snd[i].bad); } }
                if (usb != INVALID_HANDLE_VALUE) {
                    static u32 g[1 + 24 * 5]; if (io(AAD_LOG, NULL, 0, g, sizeof g, NULL)) { u32 k, z = g[0] < 24 ? g[0] : 24; EnterCriticalSection(&cs_log); for (k = 0; k < z; k++) { AadProbe *p = (AadProbe *)(g + 1) + k; rpt_s("probe "); rpt_x(p->ids); rpt_s(" if "); rpt_u(p->ifnum); rpt_s(" classe "); rpt_x(p->cls); rpt_s(" ep "); rpt_u(p->eps); rpt_s(" punti "); rpt_u(p->score); rpt_nl(); } LeaveCriticalSection(&cs_log); }
                }
                ended = now(); { AadState z; if (usb != INVALID_HANDLE_VALUE && state(&z) && z.kind) { away = 1; det = z.detaches; say("ora scollega il telefono"); tell(home ? L"Fine. Scollega il telefono" : L"SCOLLEGA il telefono e aspetta 40 secondi"); } else away = 4; }
            }
        } else if (away && away < 5) {                                              /* does the unplugging arrive? */
            AadState z; if (now() - look < 250) goto wait;
            look = now(); if (away < 4 && state(&z) && z.detaches != det) { say("distacco ricevuto"); diag("E porta ", 1); away = 4; }
            if (home && away < 4 && now() - ended > 3000) away = 4;                       /* it may stay plugged in, to charge */
            if (away == 1 && now() - ended > 25000) { away = 2; say("distacco non ricevuto dopo 25 s"); diag("F porta ", 1); diag("sveglia ", 2); }
            if (away == 2 && now() - ended > 33000) { away = 4; diag("G porta ", 1); }
            if (away == 4) { away = 5; say("fine"); rpt_close(); if (home) { WCHAR b[MAX_PATH]; join(b, from, L"aa_report.txt"); copy(L"\\Temp\\aa_report.txt", b); if (written || cancelled) leave = 1; else { saved = 1; tell(L"Non riuscito. Premi ESCI e riprova"); } } else tell(L"FINE. Fotografa ORA, poi spegni e riaccendi l'auto"); }
        } else if (!saved && from[0] && now() - look > 1000) {                     /* the stick must have been away first: an old, dead entry must not count */
            WCHAR a[MAX_PATH], b[MAX_PATH]; look = now(); join(a, from, EXE);
            if (GetFileAttributesW(a) == 0xffffffffu) gone = 1;
            else if (gone) { join(b, from, L"aa_report.txt"); saved = 1; join(a, from, L"aa_dump.bin"); copy(L"\\Temp\\aa_dump.bin", a); tell(copy(L"\\Temp\\aa_report.txt", b) ? L"Rapporto copiato sulla chiavetta" : L"Rapporto non copiato: usa la foto"); }
        }
        if (phase == P_END && now() - ended > 600000) break;
    wait:
        WaitForSingleObject(ev, phase == P_VIDEO ? 5 : 15);
    }
    DestroyWindow(wnd); TerminateProcess(CE_CURPROC, 0);
    return 0;
}
