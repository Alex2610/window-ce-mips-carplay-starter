/* aa_button: a small button that floats above everything and starts Android Auto (aa_run.exe in the same folder). Drag it where you like, hold it for 3 seconds to close it.
 * Started from a stick it offers to copy Android Auto into the unit's own memory (\Storage Card4\AndroidAuto), to update what is there, or to remove it.
 * It writes only in that folder. One exception, after a question of its own: \Storage Card\iTaskMgr.exe (samples/aa_boot), which shows the button when the unit is switched on. If a
 * file of that name is there and is not ours, it stays as it is.
 * The unit's own ULC_launcher.exe runs \MD\ULC2_recovery.exe whenever a stick appears. A copy of this program with that name on the stick shows the button without a question when the
 * folder has the same files as the stick; only when they differ, or nothing is installed yet, it asks. */
#include "wince.h"

#define DISK L"\\Storage Card4"
#define HOME DISK L"\\AndroidAuto"
#define CLASS L"StarterAAButton"
#define SIZE 76
#define WM_MOUSEMOVE 0x0200
static const WCHAR *const files[] = {L"aadrv.dll", L"aa_run.exe", L"aa_button.exe", L"aa_cert.pem", L"aa_key.pem"};
#define FILES 5
#define BOOT L"\\Storage Card\\iTaskMgr.exe"
#define ALLOWED HOME L"\\avvio.on"
#define TRUST 5
#define TRIES HOME L"\\avvio.cnt"
static WCHAR dir[MAX_PATH]; static HWND wnd; static int W, H, down, moved, gx, gy, closing, over; static u32 t_down, t_start; static struct { i32 magic, x, y; } pos = {0x32424141, 0, 0};

static void join(WCHAR *o, const WCHAR *a, const WCHAR *b) { int n = 0; while (*a && n < MAX_PATH - 1) o[n++] = *a++; while (*b && n < MAX_PATH - 1) o[n++] = *b++; o[n] = 0; }
static int same(const WCHAR *a, const WCHAR *b) { for (;; a++, b++) { int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b; if (x != y) return 0; if (!x) return 1; } }
static int there(const WCHAR *p) { return GetFileAttributesW(p) != 0xffffffffu; }
static int ask(const WCHAR *s, u32 how) { return MessageBoxW(NULL, s, L"Android Auto", how | MB_TOPMOST | MB_SETFOREGROUND); }
static u8 *load(const WCHAR *p, u32 *n) {
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); u8 *d; DWORD got = 0, size;
    if (f == INVALID_HANDLE_VALUE) return NULL;
    size = GetFileSize(f, NULL); d = size && size < 8u << 20 ? VirtualAlloc(NULL, size, MEM_COMMIT, PAGE_READWRITE) : NULL;
    if (d && (!ReadFile(f, d, size, &got, NULL) || got != size)) { VirtualFree(d, 0, MEM_RELEASE); d = NULL; }
    CloseHandle(f); *n = size; return d;
}
static int save(const WCHAR *p, const void *d, u32 n) {
    DWORD w = 0; HANDLE f = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL); int ok; if (f == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(f, d, n, &w, NULL) && w == n && FlushFileBuffers(f); CloseHandle(f); return ok;
}
static int copy(const WCHAR *a, const WCHAR *b) {                               /* and read again: what is there has to be what was meant */
    u32 n = 0, m = 0, i; u8 *d = load(a, &n), *e; int ok; if (!d) return 0;
    ok = save(b, d, n); e = ok ? load(b, &m) : NULL; ok = e && m == n; for (i = 0; ok && i < n; i++) if (d[i] != e[i]) ok = 0;
    if (e) VirtualFree(e, 0, MEM_RELEASE);
    VirtualFree(d, 0, MEM_RELEASE); return ok;
}
static int camera(void);
static int start(const WCHAR *p) { PROCESS_INFORMATION pi; if (!CreateProcessW(p, NULL, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi)) return 0; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 1; }
static int close_old(void) { HWND w; int i; for (i = 0; i < 40 && (w = FindWindowW(CLASS, NULL)) != NULL; i++) { if (!(i % 10)) PostMessageW(w, WM_CLOSE, 0, 0); Sleep(100); } Sleep(300); return i < 40; }

/* 0 no such file, 1 ours, 2 somebody else's */
static int boot_file(void) {
    static const char mark[] = "MN2-AA-BOOT"; u32 n = 0, i, k; u8 *d; int r = 2;
    if (!there(BOOT)) return 0;
    d = load(BOOT, &n); if (!d) return 2;
    for (i = 0; r == 2 && i + sizeof mark <= n; i++) { for (k = 0; k < sizeof mark && d[i + k] == (u8)mark[k]; k++) { } if (k == sizeof mark) r = 1; }
    VirtualFree(d, 0, MEM_RELEASE); return r;
}
static int boot_off(void) { DeleteFileW(ALLOWED); DeleteFileW(TRIES); return boot_file() != 1 || DeleteFileW(BOOT); }
static void boot_on(void) {
    WCHAR a[MAX_PATH]; int f = boot_file(); join(a, dir, L"aa_boot.exe");
    if (!there(a)) return;
    if (f == 2) { ask(L"Avvio automatico non possibile: " BOOT L" esiste gia' e non e' nostro. Non lo tocco.", MB_OK); return; }
    if (ask(L"Mostrare il pulsante AA da solo all'accensione?\nScrive un solo file: " BOOT L"\nPer toglierlo: chiavetta, poi No = rimuovi.", MB_YESNO) != 6) { if (!boot_off()) ask(L"L'avvio automatico non si cancella, ma ora non fa piu' niente.", MB_OK); return; }
    if (!copy(a, BOOT)) { boot_off(); ask(L"Quella memoria non si lascia scrivere: niente avvio automatico. Il resto funziona.", MB_OK); return; }
    if (!save(ALLOWED, "1", 1)) { boot_off(); ask(L"Avvio automatico non riuscito, l'ho tolto.", MB_OK); return; }
    DeleteFileW(TRIES);
}
/* Started at power on. Five starts in a row that did not last: something is wrong, stay away until somebody installs it again */
static int boot_try(void) { u32 n = 0; u8 *d = load(TRIES, &n), t = 1; if (d) { t = (u8)(d[0] + 1); VirtualFree(d, 0, MEM_RELEASE); } return t <= TRUST && save(TRIES, &t, 1); }

static void remove_all(void) {
    WCHAR p[MAX_PATH]; int i, left = !boot_off();
    for (i = 0; i < FILES; i++) { join(p, HOME L"\\", files[i]); if (there(p) && !DeleteFileW(p)) left++; }
    DeleteFileW(HOME L"\\aa_report.txt"); DeleteFileW(HOME L"\\aa_button.pos"); RemoveDirectoryW(HOME);
    ask(left ? L"Qualche file non si cancella. Spegni e riaccendi l'autoradio, poi riprova." : L"Android Auto rimosso dalla memoria dell'autoradio.", MB_OK);
}
static int camera(void) { HWND w = FindWindowW(L"RVC WND", NULL); return w && IsWindowVisible(w); }
static int equal(const WCHAR *a, const WCHAR *b) {
    u32 n = 0, m = 0, i; u8 *d = load(a, &n), *e = load(b, &m); int r = d && e && n == m; for (i = 0; r && i < n; i++) if (d[i] != e[i]) r = 0;
    if (d) VirtualFree(d, 0, MEM_RELEASE);
    if (e) VirtualFree(e, 0, MEM_RELEASE);
    return r;
}
/* 1: done, 0: there is something to ask */
static int by_itself(void) {
    WCHAR a[MAX_PATH], b[MAX_PATH]; int i, here;
    for (i = 0; i < 120 && !there(DISK L"\\NNG"); i++) Sleep(500);                 /* at power on the stick may be there before the unit's own memory */
    here = there(HOME L"\\aa_button.exe") && there(HOME L"\\aa_run.exe");
    for (i = 0; here && i < FILES; i++) { join(a, dir, files[i]); join(b, HOME L"\\", files[i]); if (there(a) && !equal(a, b)) here = 0; }
    { u32 n = 0; u8 *d = load(TRIES, &n); if (d) { if (d[0] >= TRUST) here = 0; VirtualFree(d, 0, MEM_RELEASE); } }     /* it gave up starting at power on: ask, installing again resets that */
    if (here) { start(HOME L"\\aa_button.exe"); return 1; }                       /* already running? Then the new one ends at once */
    while (camera()) Sleep(200);                                                 /* no question above the picture of the rear camera */
    return 0;
}
static void install(void) {
    WCHAR a[MAX_PATH], b[MAX_PATH]; ULARGE fr, to, al; int i, here = there(HOME L"\\aa_run.exe");
    if (!there(DISK L"\\NNG")) { ask(L"Non trovo " DISK L"\\NNG: non e' la memoria che conosco. Non ho scritto niente.", MB_OK); return; }
    for (i = 0; i < FILES; i++) { join(a, dir, files[i]); if (!there(a)) { join(b, L"Manca sulla chiavetta: ", files[i]); ask(b, MB_OK); return; } }
    if (here) {
        int r = ask(L"Android Auto e' gia' nell'autoradio.\nSi' = aggiorna   No = rimuovi", 3);                /* 3: yes, no, cancel */
        if (r != 6 && r != 7) return;
        if (r == 7 && ask(L"Lo rimuovo davvero?", MB_YESNO) != 6) return;
        if (FindWindowW(L"StarterAA", NULL)) { ask(L"Android Auto e' aperto: chiudilo e riprova.", MB_OK); return; }
        if (!close_old()) { ask(L"Il pulsante non si chiude. Spegni e riaccendi l'autoradio, poi riprova.", MB_OK); return; }
        if (r == 7) { remove_all(); return; }
    } else if (ask(L"Copio Android Auto nella memoria dell'autoradio?\n" HOME, MB_YESNO) != 6) return;
    memset(&fr, 0, sizeof fr); if (!GetDiskFreeSpaceExW(DISK, &fr, &to, &al) || (!fr.hi && fr.lo < 8u << 20)) { ask(L"Poco spazio sulla memoria 4 (servono 8 MB). Non ho scritto niente.", MB_OK); return; }
    CreateDirectoryW(HOME, NULL);
    for (i = 0; i < FILES; i++) {
        join(a, dir, files[i]); join(b, HOME L"\\", files[i]);
        if (!copy(a, b)) { join(a, L"Copia non riuscita: ", files[i]); ask(a, MB_OK); if (!here) remove_all(); return; }
    }
    boot_on();
    if (!start(HOME L"\\aa_button.exe")) { ask(L"Copiato, ma il pulsante non parte.", MB_OK); return; }
    ask(L"Fatto. Togli la chiavetta e premi il pulsante AA.", MB_OK);
}

static void text(HANDLE dc, const WCHAR *s, int y, int h, int size, u32 rgb) {
    LOGFONTW f; HANDLE n, old; RECT r = {0, y, SIZE, y + h}; memset(&f, 0, sizeof f); f.lfHeight = -size; f.lfWeight = 700; f.lfCharSet = 1;
    n = CreateFontIndirectW(&f); old = SelectObject(dc, n); SetTextColor(dc, rgb); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(dc, old); DeleteObject(n);
}
static void fill(HANDLE dc, int m, u32 rgb) { RECT r = {m, m, SIZE - m, SIZE - m}; HANDLE b = CreateSolidBrush(rgb); FillRect(dc, &r, b); DeleteObject(b); }
static void go(void) {
    WCHAR p[MAX_PATH]; if (FindWindowW(L"StarterAA", NULL)) return;
    join(p, dir, L"aa_run.exe"); t_start = GetTickCount() | 1; InvalidateRect(wnd, NULL, FALSE); UpdateWindow(wnd);
    if (!start(p)) { t_start = 0; ask(L"aa_run.exe non parte.", MB_OK); InvalidateRect(wnd, NULL, FALSE); }
}
static i32 proc(HWND h, u32 m, u32 wp, i32 lp) {
    int x = (i16)lp, y = lp >> 16;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_CLOSE) { over = 1; return 0; }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HANDLE dc = BeginPaint(h, &ps); fill(dc, 0, RGB(235, 238, 242)); fill(dc, 2, closing ? RGB(170, 40, 30) : t_start ? RGB(90, 96, 106) : RGB(28, 92, 160));
        text(dc, closing ? L"X" : t_start ? L"..." : L"AA", 6, 42, 34, RGB(255, 255, 255)); text(dc, closing ? L"chiudi" : L"auto", 46, 22, 15, RGB(215, 222, 232)); EndPaint(h, &ps); return 0;
    }
    if (m == WM_LBUTTONDOWN) { down = 1; moved = closing = 0; gx = x; gy = y; t_down = GetTickCount(); SetCapture(h); return 0; }
    if (m == WM_MOUSEMOVE && down) {
        int dx = x - gx, dy = y - gy;
        if (moved || dx > 12 || dx < -12 || dy > 12 || dy < -12) {
            moved = 1; if (closing) { closing = 0; InvalidateRect(h, NULL, FALSE); }
            pos.x += dx; pos.y += dy; if (pos.x < 0) pos.x = 0; if (pos.y < 0) pos.y = 0; if (pos.x > W - SIZE) pos.x = W - SIZE; if (pos.y > H - SIZE) pos.y = H - SIZE;
            SetWindowPos(h, NULL, pos.x, pos.y, 0, 0, 0x15);                    /* no size, no order, no activation */
        }
        return 0;
    }
    if (m == WM_LBUTTONUP && down) {
        down = 0; ReleaseCapture();
        if (moved) { WCHAR p[MAX_PATH]; join(p, dir, L"aa_button.pos"); save(p, &pos, sizeof pos); }
        else if (closing) over = 1;
        else if (!t_start) go();
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}
int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    WNDCLASSW wc; MSG m; int i, last = 0, hidden = 0, cam = 0, boot = cmd && same(cmd, L"boot"); u32 n = 0, look = 0, front = 0, t_boot = 0; WCHAR p[MAX_PATH]; void *d;
    p[0] = 0; GetModuleFileNameW(NULL, p, MAX_PATH); for (i = 0; p[i]; i++) if (p[i] == '\\') last = i;
    for (i = 0; i <= last; i++) dir[i] = p[i];
    dir[i] = 0;
    if (!same(dir, HOME L"\\")) { if (!same(p + last + 1, L"ULC2_recovery.exe") || !by_itself()) install(); TerminateProcess(CE_CURPROC, 0); }
    if (FindWindowW(CLASS, NULL)) TerminateProcess(CE_CURPROC, 0);               /* one is enough */
    if (boot) {
        if (!boot_try()) TerminateProcess(CE_CURPROC, 0);
        for (i = 0; i < 90 && !FindWindowW(L"AppMain", NULL); i++) Sleep(1000);     /* the unit first */
        Sleep(15000); while (camera()) Sleep(200);
        if (FindWindowW(CLASS, NULL)) TerminateProcess(CE_CURPROC, 0);           /* somebody was faster, with the stick */
        t_boot = GetTickCount();
    }
    W = GetSystemMetrics(SM_CXSCREEN); H = GetSystemMetrics(SM_CYSCREEN); pos.x = W - SIZE - 8; pos.y = H / 2 - SIZE / 2;
    join(p, dir, L"aa_button.pos"); d = load(p, &n);
    if (d) { const i32 *v = d; if (n == sizeof pos && v[0] == pos.magic && v[1] >= 0 && v[1] <= W - SIZE && v[2] >= 0 && v[2] <= H - SIZE) { pos.x = v[1]; pos.y = v[2]; } VirtualFree(d, 0, MEM_RELEASE); }
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = CLASS; RegisterClassW(&wc);
    wnd = CreateWindowExW(WS_EX_TOPMOST | 0x80 | 0x08000000, CLASS, L"aa_button", WS_POPUP | WS_VISIBLE, pos.x, pos.y, SIZE, SIZE, NULL, NULL, inst, NULL);   /* tool window, never takes the focus */
    if (!wnd) TerminateProcess(CE_CURPROC, 1);
    while (!over) {
        u32 t = GetTickCount();
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        if (boot && t - t_boot > 20000) { boot = 0; DeleteFileW(TRIES); }           /* a good start */
        if (down && !moved && !closing && t - t_down > 3000) { closing = 1; InvalidateRect(wnd, NULL, FALSE); }
        {                                                                       /* "RVC WND" is the picture of the rear camera: nothing may lie above it */
            HWND r = FindWindowW(L"RVC WND", NULL); int c = r && IsWindowVisible(r);
            if (c != cam) { cam = c; look = t - 1000; if (c) { ShowWindow(wnd, SW_HIDE); hidden = 1; down = closing = 0; } }
        }
        if (t - look > 500) {
            int run = cam || FindWindowW(L"StarterAA", NULL) != NULL; look = t;
            if (run != hidden) { hidden = run; ShowWindow(wnd, run ? SW_HIDE : 8); }                          /* 8: show without the focus */
            if (t_start && (run || t - t_start > 15000)) { t_start = 0; InvalidateRect(wnd, NULL, FALSE); }
            if (!run && !down && t - front > 2000) { front = t; SetWindowPos(wnd, (HWND)-1, 0, 0, 0, 0, 0x13); }     /* to the front again, some page may have come above */
        }
        Sleep(down ? 15 : 60);
    }
    DestroyWindow(wnd); TerminateProcess(CE_CURPROC, 0); return 0;
}
