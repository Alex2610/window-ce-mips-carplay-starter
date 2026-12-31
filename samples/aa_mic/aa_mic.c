/* aa_mic: can a program of ours hear the car's microphone? Version 1: two sound inputs, both only zeros. Version 2 had both open during a call: input 2 delivered the other person, and
 * the other person no longer heard the car. So one of the two touches the way of the microphone. Version 3 opens one at a time during a call and lists the mixer's lines and controls.
 * It only reads: it changes no setting and sends no message to the unit. While an input is open the other person may not hear the car; that ends when the program ends.
 * The first tap says that the call is on, X at the top right ends it.
 * The recording functions are looked up by name while it runs, so nothing depends on their numbers */
#include "wince.h"
#include "report.h"
#include "source.h"
#include "lang.h"

#define SECONDS 25                                                            /* for each step */
#define STEPS 3
static const struct { u32 dev, rate; u16 ch; } S[STEPS] = { {0, 8000, 1}, {0, 44100, 2}, {1, 8000, 1} };
static HWND wnd; static int W, H, over, ended, heard; static u32 level, left, born; static int step = -1, called; static WCHAR dir[MAX_PATH];
static u32 (*in_count)(void); static u32 (*in_caps)(u32, void *, u32); static u32 (*in_open)(HANDLE *, u32, const WAVEFORMATEX *, u32, u32, u32);
static u32 (*in_prepare)(HANDLE, WAVEHDR *, u32), (*in_unprepare)(HANDLE, WAVEHDR *, u32), (*in_add)(HANDLE, WAVEHDR *, u32), (*in_start)(HANDLE), (*in_reset)(HANDLE), (*in_close)(HANDLE);

static void text(HANDLE dc, const WCHAR *s, int y, int h, int size, u32 rgb) {
    LOGFONTW f; HANDLE n, old; RECT r = {20, y, W - 20, y + h}; memset(&f, 0, sizeof f); f.lfHeight = -size; f.lfWeight = 600; f.lfCharSet = 1;
    n = CreateFontIndirectW(&f); old = SelectObject(dc, n); SetTextColor(dc, rgb); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(dc, old); DeleteObject(n);
}
static void box(HANDLE dc, int x, int y, int x1, int y1, u32 rgb) { RECT r = {x, y, x1, y1}; HANDLE b = CreateSolidBrush(rgb); FillRect(dc, &r, b); DeleteObject(b); }
static i32 proc(HWND h, u32 m, u32 wp, i32 lp) {
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_LBUTTONDOWN) {                                                   /* the tap that started the program must not count */
        int x = (i16)lp, y = lp >> 16; if (GetTickCount() - born < 3000) return 0;
        if (ended || (x > W - 110 && y < 80)) over = 1; else called = 1;
        return 0;
    }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HANDLE dc = BeginPaint(h, &ps); WCHAR n[4] = {(WCHAR)('0' + left / 100), (WCHAR)('0' + left / 10 % 10), (WCHAR)('0' + left % 10), 0};
        box(dc, 0, 0, W, H, RGB(24, 27, 34));
        if (ended) text(dc, heard ? TR(L"Qualcosa si sente", L"There is some sound") : TR(L"Il microfono non si sente", L"The microphone is not heard"), 150, 70, 44, heard ? RGB(90, 200, 130) : RGB(230, 150, 70));
        else {
            WCHAR t[] = TR(L"Passo 1 di 3: parla. Ti sentono?", L"Step 1 of 3: speak. Do they hear you?"); int k = level > 16000 ? 700 : level * 700 / 16000; if (level && k < 6) k = 6;
            box(dc, W - 100, 10, W - 10, 70, RGB(120, 50, 45)); { RECT q = {W - 100, 10, W - 10, 70}; SetTextColor(dc, RGB(255, 255, 255)); SetBkMode(dc, TRANSPARENT); DrawTextW(dc, L"X", -1, &q, DT_CENTER | DT_VCENTER | DT_SINGLELINE); }
            if (step < 0) { text(dc, TR(L"Chiama. Quando rispondono, tocca lo schermo", L"Make a call. When they answer, tap the screen"), 150, 70, 32, RGB(255, 255, 255)); text(dc, n, 320, 60, 44, RGB(180, 186, 198)); EndPaint(h, &ps); return 0; }
            t[TR(6, 5)] = (WCHAR)('1' + step); text(dc, t, 90, 60, 36, RGB(255, 255, 255)); text(dc, TR(L"Chiedi all'altra persona di stare zitta", L"Ask the other person to be silent"), 150, 40, 24, RGB(180, 186, 198));
            box(dc, 48, 218, 752, 282, RGB(60, 66, 78)); box(dc, 50, 220, 50 + k, 280, step == 2 ? RGB(90, 160, 230) : RGB(90, 200, 130));
            text(dc, n, 320, 60, 44, RGB(180, 186, 198));
        }
        text(dc, ended ? TR(L"Tocca lo schermo per uscire", L"Tap the screen to leave") : L"", 410, 40, 22, RGB(130, 136, 148)); EndPaint(h, &ps); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}
static void wait(u32 ms) {
    MSG m; u32 t = GetTickCount();
    do { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(10); } while (!over && GetTickCount() - t < ms);
}
static void num(const char *s, u32 v) { rpt_s(s); rpt_u(v); }
static void save(int n, const WAVEFORMATEX *f, const void *d, u32 len) {
    WCHAR p[MAX_PATH]; static const WCHAR name[] = L"aa_mic_1.wav"; u32 i = 0, k, h[11], w; HANDLE o;
    while (dir[i]) { p[i] = dir[i]; i++; }
    for (k = 0; k < 13; k++) p[i + k] = name[k];
    p[i + 7] = (WCHAR)('0' + n);
    h[0] = 0x46464952; h[1] = 36 + len; h[2] = 0x45564157; h[3] = 0x20746d66; h[4] = 16; h[5] = (u32)f->nChannels << 16 | 1; h[6] = f->nSamplesPerSec; h[7] = f->nAvgBytesPerSec;
    h[8] = 16u << 16 | f->nBlockAlign; h[9] = 0x61746164; h[10] = len;
    o = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (o == INVALID_HANDLE_VALUE) { rpt_s(TR("  file non scritto", "  file not written")); rpt_nl(); return; }
    WriteFile(o, h, 44, &w, NULL); WriteFile(o, d, len, &w, NULL); CloseHandle(o); num("  file aa_mic_", n); rpt_s(".wav"); rpt_nl();
}
/* one input. Of each step the first 20 seconds with sound are kept */
#define PARTS 8                                                               /* of 250 ms, in turn */
#define KEEP 20
typedef struct { HANDLE w; WAVEFORMATEX f; WAVEHDR h[PARTS]; u8 *mem, *keep; u32 one, next, kept, room, top, high, blocks; } In;
static In in;
static int listen(In *a, u32 dev, u32 rate, u32 ch) {
    u32 i, r; memset(a, 0, sizeof *a); a->f.wFormatTag = 1; a->f.nChannels = (u16)ch; a->f.nSamplesPerSec = rate; a->f.wBitsPerSample = 16; a->f.nBlockAlign = (u16)(2 * ch); a->f.nAvgBytesPerSec = rate * 2 * ch; a->one = rate * ch / 2 & ~3u;
    r = in_open(&a->w, dev, &a->f, 0, 0, 0); num(TR("ingresso ", "input "), dev + 1); num(", Hz ", rate); num(TR(", canali ", ", channels "), ch); num(TR(", apertura ", ", open "), r); if (r) { a->w = NULL; rpt_nl(); return 0; }
    a->room = a->one * 4 * KEEP; a->mem = VirtualAlloc(NULL, a->one * PARTS, MEM_COMMIT, PAGE_READWRITE); a->keep = VirtualAlloc(NULL, a->room, MEM_COMMIT, PAGE_READWRITE);
    if (!a->mem || !a->keep) { in_close(a->w); a->w = NULL; rpt_nl(); return 0; }
    for (i = 0; i < PARTS; i++) { a->h[i].lpData = (char *)a->mem + i * a->one; a->h[i].dwBufferLength = a->one; r = in_prepare(a->w, a->h + i, sizeof(WAVEHDR)); if (!r) r = in_add(a->w, a->h + i, sizeof(WAVEHDR)); if (r) break; }
    num(TR(", blocchi ", ", blocks "), i); num(TR(", avvio ", ", start "), in_start(a->w)); rpt_nl(); return 1;
}
static void hear(In *a) {
    int go;
    for (go = 0; a->w && go < PARTS; go++) {
        WAVEHDR *h = a->h + a->next; const i16 *v = (const i16 *)h->lpData; u32 q, c;
        if (!(*(volatile u32 *)&h->dwFlags & WHDR_DONE)) return;
        c = h->dwBytesRecorded / 2; if (c > a->one / 2) c = a->one / 2;
        for (q = 0; q < c; q++) { u32 y = v[q] < 0 ? -v[q] : v[q]; if (y > a->top) a->top = y; }
        if (a->top > a->high) a->high = a->top;
        if ((a->kept || a->top) && a->kept + c * 2 <= a->room) { memcpy(a->keep + a->kept, v, c * 2); a->kept += c * 2; }
        a->blocks++; h->dwBytesRecorded = 0; h->dwFlags &= ~WHDR_DONE; in_add(a->w, h, sizeof(WAVEHDR)); a->next = (a->next + 1) % PARTS;
    }
}
/* what the sound driver says about its lines: names, kinds and present values. Nothing is set */
typedef struct { u32 cb, dst, src, id, flags, user, kind, channels, connections, controls; WCHAR shorts[16], name[64]; u32 t_type, t_dev; u16 t_mid, t_pid; u32 t_ver; WCHAR t_name[32]; } MixLine;      /* 280 */
typedef struct { u32 cb, id, type, flags, multiple; WCHAR shorts[16], name[64]; u32 bounds[6], metrics[6]; } MixControl;                                                                               /* 228 */
static u32 (*mx_count)(void), (*mx_caps)(u32, void *, u32), (*mx_line)(HANDLE, MixLine *, u32), (*mx_controls)(HANDLE, void *, u32), (*mx_value)(HANDLE, void *, u32);
static void mixer_line(u32 m, u32 dst, u32 src, u32 how) {
    static MixLine l; static MixControl c[12]; u32 q[6], i, r, v[8];
    memset(&l, 0, sizeof l); l.cb = sizeof l; l.dst = dst; l.src = src; r = mx_line((HANDLE)m, &l, how);
    rpt_s(how ? TR("    sorgente ", "    source ") : TR("  linea ", "  line ")); rpt_u(how ? src : dst); if (r) { num(TR(" errore ", " error "), r); rpt_nl(); return; }
    rpt_s(": "); rpt_w(l.name); rpt_s(TR(", tipo ", ", kind ")); rpt_x(l.kind); rpt_s(TR(", stato ", ", state ")); rpt_x(l.flags); num(TR(", canali ", ", channels "), l.channels); num(TR(", comandi ", ", controls "), l.controls); rpt_nl();
    if (l.controls && l.controls <= 12) {
        memset(c, 0, sizeof c); q[0] = 24; q[1] = l.id; q[2] = 0; q[3] = l.controls; q[4] = sizeof c[0]; q[5] = (u32)c; r = mx_controls((HANDLE)m, q, 0); if (r) { num(TR("      comandi: errore ", "      controls: error "), r); rpt_nl(); }
        for (i = 0; !r && i < l.controls; i++) {
            u32 e; rpt_s("      "); rpt_w(c[i].name); rpt_s(TR(", tipo ", ", type ")); rpt_x(c[i].type); rpt_s(TR(", limiti ", ", limits ")); rpt_x(c[i].bounds[0]); rpt_s(" "); rpt_x(c[i].bounds[1]);
            if (!(c[i].flags & 2)) { memset(v, 0, sizeof v); q[0] = 24; q[1] = c[i].id; q[2] = 1; q[3] = 0; q[4] = 4; q[5] = (u32)v; e = mx_value((HANDLE)m, q, 0); if (e) num(TR(", valore: errore ", ", value: error "), e); else { rpt_s(TR(", valore ", ", value ")); rpt_x(v[0]); } }
            rpt_nl();
        }
    }
    if (!how) { u32 k, n = l.connections; for (k = 0; k < n && k < 12; k++) mixer_line(m, dst, k, 1); }
}
static void mixer(HMODULE core) {
    static const struct { const WCHAR *n; void *to; } N[5] = { {L"mixerGetNumDevs", &mx_count}, {L"mixerGetDevCaps", &mx_caps}, {L"mixerGetLineInfo", &mx_line}, {L"mixerGetLineControls", &mx_controls}, {L"mixerGetControlDetails", &mx_value} };
    u32 i, k, n, r, d; WAVEOUTCAPS c;
    for (i = 0; i < 5; i++) { void *f = core ? GetProcAddressW(core, N[i].n) : NULL; *(void **)N[i].to = f; if (!f) { rpt_s(TR("mixer: funzione assente: ", "mixer: function not there: ")); rpt_w(N[i].n); rpt_nl(); return; } }
    n = mx_count(); num("mixer ", n); rpt_nl(); rpt_flush();
    for (i = 0; i < n && i < 4; i++) {
        memset(&c, 0, sizeof c); r = mx_caps(i, &c, 80); d = *(u32 *)((u8 *)&c + 76); num(" mixer ", i + 1); rpt_s(": "); rpt_w(c.szPname); num(TR(", linee ", ", lines "), d); if (r) num(TR(", errore ", ", error "), r); rpt_nl();
        for (k = 0; !r && k < d && k < 6; k++) { mixer_line(i, k, 0, 0); rpt_flush(); }
    }
}
int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    static const struct { const WCHAR *n; void *to; } N[9] = { {L"waveInGetNumDevs", &in_count}, {L"waveInGetDevCaps", &in_caps}, {L"waveInOpen", &in_open}, {L"waveInPrepareHeader", &in_prepare},
        {L"waveInUnprepareHeader", &in_unprepare}, {L"waveInAddBuffer", &in_add}, {L"waveInStart", &in_start}, {L"waveInReset", &in_reset}, {L"waveInClose", &in_close} };
    WNDCLASSW wc; HMODULE core; u32 i, k, devs = 0, miss = 0; int done = 0;
    dir[0] = 0; GetModuleFileNameW(NULL, dir, MAX_PATH); rpt_open("aa_mic", dir, L"aa_mic_report.txt");
    for (i = k = 0; dir[i]; i++) if (dir[i] == '\\') k = i + 1;
    dir[k < MAX_PATH - 14 ? k : 0] = 0;
    rpt_s(TR("aa_mic, versione 3", "aa_mic, version 3")); rpt_nl();
    born = GetTickCount(); W = GetSystemMetrics(SM_CXSCREEN); H = GetSystemMetrics(SM_CYSCREEN); memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"StarterMic"; RegisterClassW(&wc);
    wnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"aa_mic", WS_POPUP | WS_VISIBLE, 0, 0, W, H, NULL, NULL, inst, NULL);
    if (!wnd) { rpt_close(); TerminateProcess(CE_CURPROC, 1); }
    core = LoadLibraryW(L"coredll.dll");
    for (i = 0; i < 9; i++) { void *f = core ? GetProcAddressW(core, N[i].n) : NULL; *(void **)N[i].to = f; if (!f) { miss++; rpt_s(TR("funzione assente: ", "function not there: ")); rpt_w(N[i].n); rpt_nl(); } }
    if (!miss) { devs = in_count(); num(TR("ingressi audio ", "sound inputs "), devs); rpt_nl(); }
    mixer(core); rpt_flush();
    { u32 t = GetTickCount(), n; while (devs && !over && !called && (n = GetTickCount() - t) < 180000) { left = 180 - n / 1000; InvalidateRect(wnd, NULL, FALSE); wait(250); } if (!called) over = 1; }
    for (step = 0; step < STEPS && !over; step++) {
        u32 t, line, n; level = 0; InvalidateRect(wnd, NULL, FALSE); num(TR("passo ", "step "), step + 1); num(TR(", sorgente ", ", source "), source_now()); rpt_nl();
        if (S[step].dev >= devs || !listen(&in, S[step].dev, S[step].rate, S[step].ch)) { wait(1500); continue; }
        rpt_flush(); t = line = GetTickCount(); rpt_s(TR("  livelli:", "  levels:"));
        while (!over && (n = GetTickCount() - t) < SECONDS * 1000) {
            wait(20); hear(&in); left = SECONDS - n / 1000;
            if (GetTickCount() - line >= 500) { line = GetTickCount(); num(" ", in.top); level = in.top; in.top = 0; InvalidateRect(wnd, NULL, FALSE); }
        }
        rpt_nl(); in_reset(in.w); for (k = 0; k < PARTS; k++) in_unprepare(in.w, in.h + k, sizeof(WAVEHDR));
        in_close(in.w); num(TR("  blocchi ", "  blocks "), in.blocks); num(TR(", massimo ", ", highest "), in.high); rpt_nl();
        if (in.high > 300) heard = 1;
        if (in.kept) { save(step + 1, &in.f, in.keep, in.kept); done++; }
        VirtualFree(in.mem, 0, MEM_RELEASE); VirtualFree(in.keep, 0, MEM_RELEASE); rpt_flush(); wait(2500);
    }
    ended = 1; num(TR("registrazioni ", "recordings "), done); num(TR(", si sente qualcosa ", ", some sound "), heard); rpt_nl(); rpt_flush();
    InvalidateRect(wnd, NULL, FALSE); if (!over) wait(15000);
    rpt_close(); DestroyWindow(wnd); TerminateProcess(CE_CURPROC, 0); return 0;
}
