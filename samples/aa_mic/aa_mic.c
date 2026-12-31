/* aa_mic: can a program of ours hear the car's microphone? No phone needed. It lists the sound inputs of Windows CE, records 4 seconds in every format that opens, shows the level
 * while somebody speaks, and writes what it heard as .wav files next to itself. It changes no setting and sends no message to the unit. A tap on the screen ends it.
 * The recording functions are looked up by name while it runs, so nothing depends on their numbers */
#include "wince.h"
#include "report.h"
#include "lang.h"

#define SLICES 16                                                             /* of 250 ms */
#define MOST 6                                                                /* recordings */
static HWND wnd; static int W, H, over, ended, heard; static u32 level; static WCHAR dir[MAX_PATH]; static const WCHAR *what = L"";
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
    if (m == WM_LBUTTONDOWN) { over = 1; return 0; }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HANDLE dc = BeginPaint(h, &ps); int k = level > 16000 ? 700 : level * 700 / 16000;
        box(dc, 0, 0, W, H, RGB(24, 27, 34));
        if (ended) text(dc, heard ? TR(L"Qualcosa si sente", L"There is some sound") : TR(L"Il microfono non si sente", L"The microphone is not heard"), 150, 70, 44, heard ? RGB(90, 200, 130) : RGB(230, 150, 70));
        else {
            text(dc, TR(L"Parla forte e senza fermarti", L"Speak up and do not stop"), 50, 60, 40, RGB(255, 255, 255)); text(dc, what, 130, 40, 26, RGB(180, 186, 198));
            box(dc, 48, 218, 752, 282, RGB(60, 66, 78)); box(dc, 50, 220, 50 + k, 280, RGB(90, 200, 130));
        }
        text(dc, TR(L"Tocca lo schermo per uscire", L"Tap the screen to leave"), 410, 40, 22, RGB(130, 136, 148)); EndPaint(h, &ps); return 0;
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
static int record(u32 dev, const WAVEFORMATEX *f, int n) {
    static WAVEHDR h[SLICES]; u32 one = f->nAvgBytesPerSec / 4 & ~3u, i, k, r, t, got = 0, full = 0, peak = 0, sum = 0; HANDLE w = NULL; u8 *p;
    r = in_open(&w, dev, f, 0, 0, 0); num(TR("  apertura ", "  open "), r); if (r) { rpt_nl(); return 0; }
    p = VirtualAlloc(NULL, one * SLICES, MEM_COMMIT, PAGE_READWRITE); if (!p) { in_close(w); rpt_nl(); return 0; }
    memset(h, 0, sizeof h);
    for (i = 0; i < SLICES; i++) { h[i].lpData = (char *)p + i * one; h[i].dwBufferLength = one; r = in_prepare(w, h + i, sizeof *h); if (!r) r = in_add(w, h + i, sizeof *h); if (r) break; }
    num(TR(", blocchi ", ", blocks "), i); if (r) num(TR(" errore ", " error "), r);
    rpt_nl(); r = in_start(w); num(TR("  avvio ", "  start "), r); rpt_nl(); t = GetTickCount();
    for (k = 0; k < i && !over && GetTickCount() - t < 7000;) {
        if (!(*(volatile u32 *)&h[k].dwFlags & WHDR_DONE)) { wait(20); continue; }
        { const i16 *v = (const i16 *)h[k].lpData; u32 q, c = h[k].dwBytesRecorded / 2, top = 0; if (c > one / 2) c = one / 2;
          for (q = 0; q < c; q++) { u32 y = v[q] < 0 ? -v[q] : v[q]; sum += y >> 4; if (y > top) top = y; if (y > 32000) full++; }
          got += c * 2; if (top > peak) peak = top;
          num(k ? " " : TR("  livello ogni 250 ms: ", "  level every 250 ms: "), top); level = top; InvalidateRect(wnd, NULL, FALSE); }
        k++;
    }
    rpt_nl(); num("  ms ", GetTickCount() - t); num(TR(", byte ", ", bytes "), got); num(TR(", massimo ", ", highest "), peak); num(TR(", medio ", ", average "), got > 64 ? sum / (got / 32) : 0); num(TR(", saturi ", ", clipped "), full); rpt_nl(); rpt_flush();
    in_reset(w); for (k = 0; k < i; k++) in_unprepare(w, h + k, sizeof *h);
    in_close(w); if (got) save(n, f, p, got);
    VirtualFree(p, 0, MEM_RELEASE); level = 0; if (peak > 300) heard = 1; return got != 0;
}
int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    static const struct { u32 rate; u16 ch; const WCHAR *s; } F[4] = { {16000, 1, L"16000 Hz, mono"}, {8000, 1, L"8000 Hz, mono"}, {44100, 2, L"44100 Hz, stereo"}, {48000, 2, L"48000 Hz, stereo"} };
    static const struct { const WCHAR *n; void *to; } N[9] = { {L"waveInGetNumDevs", &in_count}, {L"waveInGetDevCaps", &in_caps}, {L"waveInOpen", &in_open}, {L"waveInPrepareHeader", &in_prepare},
        {L"waveInUnprepareHeader", &in_unprepare}, {L"waveInAddBuffer", &in_add}, {L"waveInStart", &in_start}, {L"waveInReset", &in_reset}, {L"waveInClose", &in_close} };
    WNDCLASSW wc; HMODULE core; u32 i, k, devs = 0, miss = 0; int done = 0;
    dir[0] = 0; GetModuleFileNameW(NULL, dir, MAX_PATH); rpt_open("aa_mic", dir, L"aa_mic_report.txt");
    for (i = k = 0; dir[i]; i++) if (dir[i] == '\\') k = i + 1;
    dir[k < MAX_PATH - 14 ? k : 0] = 0;
    rpt_s(TR("aa_mic, versione 1", "aa_mic, version 1")); rpt_nl();
    W = GetSystemMetrics(SM_CXSCREEN); H = GetSystemMetrics(SM_CYSCREEN); memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"StarterMic"; RegisterClassW(&wc);
    wnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"aa_mic", WS_POPUP | WS_VISIBLE, 0, 0, W, H, NULL, NULL, inst, NULL);
    if (!wnd) { rpt_close(); TerminateProcess(CE_CURPROC, 1); }
    core = LoadLibraryW(L"coredll.dll");
    for (i = 0; i < 9; i++) { void *f = core ? GetProcAddressW(core, N[i].n) : NULL; *(void **)N[i].to = f; if (!f) { miss++; rpt_s(TR("funzione assente: ", "function not there: ")); rpt_w(N[i].n); rpt_nl(); } }
    if (!miss) { devs = in_count(); num(TR("ingressi audio ", "sound inputs "), devs); rpt_nl(); }
    wait(1500);
    for (i = 0; i < devs && i < 3 && !over; i++) {
        WAVEOUTCAPS c; memset(&c, 0, sizeof c); k = in_caps(i, &c, sizeof c - 4);       /* the same as for an output, without the last field */
        num(TR("ingresso ", "input "), i + 1); rpt_s(": "); if (!k) { rpt_w(c.szPname); rpt_s(TR(", formati ", ", formats ")); rpt_x(c.dwFormats); num(TR(", canali ", ", channels "), c.wChannels); } else num(TR("errore ", "error "), k); rpt_nl();
        for (k = 0; k < 4 && done < MOST && !over; k++) {
            WAVEFORMATEX f; memset(&f, 0, sizeof f); f.wFormatTag = 1; f.nChannels = F[k].ch; f.nSamplesPerSec = F[k].rate; f.wBitsPerSample = 16; f.nBlockAlign = (u16)(2 * F[k].ch); f.nAvgBytesPerSec = F[k].rate * f.nBlockAlign;
            what = F[k].s; InvalidateRect(wnd, NULL, FALSE); UpdateWindow(wnd); rpt_s(" "); rpt_w(what); rpt_nl();
            if (record(i, &f, done + 1)) done++;
            wait(300);
        }
    }
    ended = 1; num(TR("registrazioni ", "recordings "), done); num(TR(", si sente qualcosa ", ", some sound "), heard); rpt_nl(); rpt_flush();
    InvalidateRect(wnd, NULL, FALSE); if (!over) wait(8000);
    rpt_close(); DestroyWindow(wnd); TerminateProcess(CE_CURPROC, 0); return 0;
}
