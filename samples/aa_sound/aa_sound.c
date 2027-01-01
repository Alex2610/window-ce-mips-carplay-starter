/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aa_sound: through which way does sound of ours reach the speakers? No phone, no cable. Four tests, and test n plays n beeps, twice.
 * 1 and 2: source Bluetooth, media not muted, first and second sound device. 3 and 4: the source of before, announced as spoken directions, second and first device.
 * At the end, or after a tap on the screen, everything is put back. The program ends by itself after about 30 seconds. */
#include "wince.h"
#include "report.h"
#include "source.h"
#include "lang.h"

#define RATE 48000
#define LEVEL 9000                                                           /* of 32767 */
static HWND wnd; static int W, H, test, over; static u32 devs;
static const struct { u16 voice, dev; const WCHAR *what; } T[4] = {
    {0, 0, TR(L"Bluetooth, uscita 1", L"Bluetooth, output 1")}, {0, 1, TR(L"Bluetooth, uscita 2", L"Bluetooth, output 2")}, {1, 1, TR(L"Voce sopra la radio, uscita 2", L"Voice over the radio, output 2")}, {1, 0, TR(L"Voce sopra la radio, uscita 1", L"Voice over the radio, output 1")}};

static void text(HANDLE dc, const WCHAR *s, int y, int h, int size, u32 rgb) {
    LOGFONTW f; HANDLE n, old; RECT r = {20, y, W - 20, y + h}; memset(&f, 0, sizeof f); f.lfHeight = -size; f.lfWeight = 600; f.lfCharSet = 1;
    n = CreateFontIndirectW(&f); old = SelectObject(dc, n); SetTextColor(dc, rgb); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(dc, old); DeleteObject(n);
}
static i32 proc(HWND h, u32 m, u32 wp, i32 lp) {
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_LBUTTONDOWN) { over = 1; return 0; }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HANDLE dc = BeginPaint(h, &ps), b = CreateSolidBrush(RGB(24, 27, 34)); RECT all = {0, 0, W, H}; WCHAR n[2] = {(WCHAR)('0' + test), 0};
        FillRect(dc, &all, b); DeleteObject(b);
        text(dc, TR(L"Conta i bip: quali numeri senti?", L"Count the beeps: which numbers do you hear?"), 20, 50, 30, RGB(255, 255, 255));
        if (test) { text(dc, n, 90, 230, 200, RGB(90, 200, 130)); text(dc, T[test - 1].what, 330, 50, 30, RGB(180, 186, 198)); }
        text(dc, TR(L"Tocca lo schermo per uscire", L"Tap the screen to leave"), 410, 40, 22, RGB(130, 136, 148)); EndPaint(h, &ps); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}
static void wait(u32 ms) {
    MSG m; u32 t = GetTickCount();
    do { while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } Sleep(10); } while (!over && GetTickCount() - t < ms);
}
static void play(int n, u32 dev) {                                              /* n beeps of 0.15 s every 0.3 s, a pause, and once more */
    u32 beep = RATE * 3 / 10, len = 2 * (n * beep + RATE * 6 / 10), i, r, half = RATE / 800 / 2; i16 *p = VirtualAlloc(NULL, len * 4, MEM_COMMIT, PAGE_READWRITE);
    WAVEFORMATEX f; WAVEHDR h; HANDLE w = NULL;
    if (!p) { rpt_s(TR("  memoria finita", "  out of memory")); rpt_nl(); return; }
    for (i = 0; i < len; i++) {
        u32 at = i % (len / 2), in = at % beep; i32 v = 0;
        if (at < n * beep && in < beep / 2) { i32 x = in % (2 * half); v = x < (i32)half ? x : 2 * (i32)half - x; v = (2 * v - (i32)half) * LEVEL / (i32)half; }   /* triangle, 800 Hz */
        p[2 * i] = p[2 * i + 1] = (i16)v;
    }
    memset(&f, 0, sizeof f); f.wFormatTag = 1; f.nChannels = 2; f.nSamplesPerSec = RATE; f.wBitsPerSample = 16; f.nBlockAlign = 4; f.nAvgBytesPerSec = RATE * 4;
    r = waveOutOpen(&w, dev, &f, 0, 0, 0); rpt_s(TR("  apertura ", "  open ")); rpt_u(r);
    if (!r) {
        u32 t = GetTickCount(); memset(&h, 0, sizeof h); h.lpData = (char *)p; h.dwBufferLength = len * 4;
        rpt_s(TR(", preparazione ", ", prepare ")); rpt_u(waveOutPrepareHeader(w, &h, sizeof h)); r = waveOutWrite(w, &h, sizeof h); rpt_s(TR(", scrittura ", ", write ")); rpt_u(r);
        while (!r && !over && !(*(volatile u32 *)&h.dwFlags & WHDR_DONE) && GetTickCount() - t < 9000) wait(20);
        rpt_s(TR(", finito ", ", finished ")); rpt_u(*(volatile u32 *)&h.dwFlags & WHDR_DONE); rpt_s(", ms "); rpt_u(GetTickCount() - t);
        waveOutReset(w); waveOutUnprepareHeader(w, &h, sizeof h); waveOutClose(w);
    }
    rpt_nl(); VirtualFree(p, 0, MEM_RELEASE);
}
static void back(int old) { int r = source_now() == 5 ? unit_tell(UNIT_SOURCE, old) : 0; rpt_s(TR("  sorgente rimessa ", "  source put back ")); rpt_u(r); rpt_nl(); }
int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    WCHAR me[MAX_PATH]; WNDCLASSW wc; u32 i; int old = source_now(), changed = 0;
    me[0] = 0; GetModuleFileNameW(NULL, me, MAX_PATH); rpt_open("aa_sound", me, L"aa_sound_report.txt");
    rpt_s(TR("aa_sound, versione 2. Sorgente di prima ", "aa_sound, version 2. Source before ")); rpt_u(old); rpt_nl();
    devs = waveOutGetNumDevs(); rpt_s(TR("uscite audio ", "sound outputs ")); rpt_u(devs); rpt_nl();
    for (i = 0; i < devs && i < 4; i++) {
        WAVEOUTCAPS c; u32 v = 0; memset(&c, 0, sizeof c); waveOutGetDevCaps(i, &c, sizeof c); waveOutGetVolume(i, &v);
        rpt_s(TR("uscita ", "output ")); rpt_u(i + 1); rpt_s(": "); rpt_w(c.szPname); rpt_s(", volume "); rpt_x(v); rpt_nlm();
    }
    W = GetSystemMetrics(SM_CXSCREEN); H = GetSystemMetrics(SM_CYSCREEN); memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"StarterSound"; RegisterClassW(&wc);
    wnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"aa_sound", WS_POPUP | WS_VISIBLE, 0, 0, W, H, NULL, NULL, inst, NULL);
    if (!wnd) { rpt_close(); TerminateProcess(CE_CURPROC, 1); }
    wait(1500);
    for (test = 1; test <= 4 && !over; test++) {
        int voice = T[test - 1].voice;
        InvalidateRect(wnd, NULL, FALSE); UpdateWindow(wnd); rpt_s(TR("prova ", "test ")); rpt_u(test); rpt_nl();
        if (test == 1) {
            if (old < 0 || old > 5) { rpt_s(TR("  sorgente di prima sconosciuta, salto", "  source before unknown, skipping")); rpt_nl(); test = 2; continue; }                 /* it could not come back */
            if (old != 5) { changed = unit_tell(UNIT_SOURCE, 5); rpt_s(TR("  chiesto il Bluetooth ", "  asked for Bluetooth ")); rpt_u(changed); rpt_nl(); wait(2000); }
            rpt_s(TR("  audio multimediale riattivato ", "  media sound switched on again ")); rpt_u(unit_tell(UNIT_MEDIA_MUTE, 0)); rpt_nl(); wait(700);
        }
        if (test == 3 && changed) { back(old); changed = 0; wait(2500); }
        if (T[test - 1].dev >= devs) { rpt_s(TR("  uscita assente", "  no such output")); rpt_nl(); wait(700); continue; }
        rpt_s(TR("  sorgente nel registro ", "  source in the registry ")); rpt_u(source_now()); rpt_nl();
        if (voice) { rpt_s(TR("  annuncio voce ", "  voice announced ")); rpt_u(unit_tell(UNIT_VOICE, 1)); rpt_nl(); wait(700); }
        play(test, T[test - 1].dev);
        if (voice) unit_tell(UNIT_VOICE, 0);
        rpt_flush(); wait(700);
    }
    if (changed) back(old);
    rpt_close(); DestroyWindow(wnd); TerminateProcess(CE_CURPROC, 0); return 0;
}
