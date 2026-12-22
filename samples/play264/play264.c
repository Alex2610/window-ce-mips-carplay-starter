/* play264: plays test.h264 from its own folder with the decoder in this repository, as fast as it can, through plain GDI.
 * Afterwards play264_report.txt says how long a picture took and whether every one was correct: the checksum must be the one that
 * build/host prints for the same file on your computer. A tap ends it early.
 * GDI is the slow way to the screen, but it works everywhere. If your unit has a video layer or a scaler, that is the next thing to look into. */
#include "wince.h"
#include "report.h"
#include "h264sw.h"
#include "yuv565.h"
#include "picsum.h"
#define PW 800
#define PH 480

static HWND wnd; static HANDLE dc, mdc; static void *bits;
static volatile int stop;
static u32 t_dec, t_show, freq;                                  /* time in counter steps / 16 */

static i32 proc(HWND h, u32 m, u32 wp, i32 lp) {
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_LBUTTONDOWN) { stop = 1; return 0; }
    if (m == WM_PAINT) { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps); return 0; }
    return DefWindowProcW(h, m, wp, lp);
}
static u32 now(void) { LARGE c; QueryPerformanceCounter(&c); return c.lo >> 4 | c.hi << 28; }
static u32 ms_x100(u32 t, u32 n) { return n && freq ? (t / n) * 100 / (freq / 1000 ? freq / 1000 : 1) : 0; }      /* hundredths of a millisecond per picture */
static void ms(const char *what, u32 t, u32 n) { u32 v = ms_x100(t, n); rpt_s(what); rpt_u(v / 100); rpt_c('.'); rpt_c((char)('0' + v / 10 % 10)); rpt_c((char)('0' + v % 10)); rpt_s(" ms per picture"); rpt_nl(); }

#define MOST (32u << 20)                                          /* the whole file is read into memory */
static u8 *load(const WCHAR *exe, u32 *n) {
    WCHAR p[MAX_PATH + 16]; int i, last = -1, j = 0; static const WCHAR name[] = L"test.h264"; HANDLE f; u8 *d; DWORD got = 0, size;
    for (i = 0; exe[i] && i < MAX_PATH; i++) { p[i] = exe[i]; if (exe[i] == '\\') last = i; }
    for (i = last + 1; (p[i] = name[j]) != 0; i++) j++;
    f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    *n = size = GetFileSize(f, NULL);
    d = size <= MOST ? VirtualAlloc(NULL, size + 8192, MEM_COMMIT, PAGE_READWRITE) : NULL;      /* the decoder may look a few KB past the end of a damaged stream */
    if (d && (!ReadFile(f, d, size, &got, NULL) || got != size)) d = NULL;
    CloseHandle(f);
    return d;
}
static void picture(const H264Pic *p) {
    int x, y; MSG m;
    for (y = 0; y < p->h / 16; y++) for (x = 0; x < p->w / 16; x++) y2r_block(p, x, y, bits, PW * 2);
    BitBlt(dc, 0, 0, p->w, p->h, mdc, 0, 0, SRCCOPY);
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
}

int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    WCHAR path[MAX_PATH]; WNDCLASSW wc; BITMAPINFO565 bi; HANDLE bmp; LARGE q; u8 *d, *mem; u32 n = 0, i, s = 0, pics = 0, errs = 0, sum = 2166136261u, t0; H264 *h;
    path[0] = 0; GetModuleFileNameW(NULL, path, MAX_PATH);
    rpt_open("play264", path, L"play264_report.txt");
    d = load(path, &n);
    if (!d) { rpt_s(!n ? "test.h264 is not next to the program" : n > MOST ? "test.h264 is too big, 32 MB is the most" : "test.h264 cannot be read, or there is not enough memory"); rpt_nlm(); rpt_close(); TerminateProcess(CE_CURPROC, 1); }
    mem = VirtualAlloc(NULL, h264_need(PW, PH) + 64, MEM_COMMIT, PAGE_READWRITE);
    if (!mem) { rpt_s("not enough memory for the decoder, bytes "); rpt_u(h264_need(PW, PH)); rpt_nlm(); rpt_close(); TerminateProcess(CE_CURPROC, 2); }
    h = h264_open((void *)(((u32)mem + 31) & ~31u), PW, PH); h264_single(h); y2r_init();
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"StarterVideo"; RegisterClassW(&wc);
    wnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"play264", WS_POPUP | WS_VISIBLE, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, inst, NULL);
    dc = GetDC(wnd); mdc = CreateCompatibleDC(dc);
    memset(&bi, 0, sizeof bi); bi.biSize = 40; bi.biWidth = PW; bi.biHeight = -PH; bi.biPlanes = 1; bi.biBitCount = 16; bi.biCompression = BI_BITFIELDS;
    bi.mask[0] = 0xf800; bi.mask[1] = 0x07e0; bi.mask[2] = 0x001f;
    bmp = CreateDIBSection(mdc, &bi, 0, &bits, NULL, 0);
    if (!wnd || !bmp || !bits) { rpt_s("no window or no bitmap, error "); rpt_u(GetLastError()); rpt_nlm(); rpt_close(); TerminateProcess(CE_CURPROC, 3); }
    SelectObject(mdc, bmp);
    QueryPerformanceFrequency(&q); freq = q.lo >> 4 | q.hi << 28; t0 = GetTickCount();
    for (i = 0; i <= n && !stop; i++) {
        if (i < n && !(i + 3 <= n && !d[i] && !d[i + 1] && d[i + 2] == 1)) continue;
        if (s) {
            u32 e = i, a = now(); int r;
            while (e > s && !d[e - 1]) e--;
            r = h264_nal(h, d + s, (int)(e - s)); t_dec += now() - a;
            if (r < 0) errs++;
            if (r == 1) { a = now(); picture(h264_pic(h)); t_show += now() - a; sum = picsum(sum, h264_pic(h)); pics++; }
        }
        s = i + 3; i += 2;
    }
    t0 = GetTickCount() - t0;
    rpt_u(pics); rpt_s(" pictures, "); rpt_u(errs); rpt_s(" errors, checksum "); rpt_x(sum); rpt_s(stop ? " (stopped early)" : ""); rpt_nlm();
    ms("decoding: ", t_dec, pics); ms("colours and screen: ", t_show, pics);
    rpt_s("whole run: "); rpt_u(t0); rpt_s(" ms, that is "); rpt_u(t0 ? pics * 1000 / t0 : 0); rpt_s(" pictures per second"); rpt_nl();
    rpt_close(); DestroyWindow(wnd);
    TerminateProcess(CE_CURPROC, 0);
    return 0;
}
