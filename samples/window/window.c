/* window: a full screen page with text and a button, the skeleton for an app of your own. Ends when the button is tapped, or after a minute. */
#include "wince.h"

static HWND wnd;
static int W, H, taps, over;
static RECT button;

static HANDLE font(int size) {
    LOGFONTW f; memset(&f, 0, sizeof f);
    f.lfHeight = -size; f.lfWeight = 600; f.lfCharSet = 1;
    return CreateFontIndirectW(&f);
}
static void fill(HANDLE dc, const RECT *r, u32 rgb) { HANDLE b = CreateSolidBrush(rgb); FillRect(dc, r, b); DeleteObject(b); }
static void text(HANDLE dc, const WCHAR *s, RECT *r, int size, u32 rgb, u32 how) {
    HANDLE f = font(size), old = SelectObject(dc, f);
    SetTextColor(dc, rgb); SetBkMode(dc, TRANSPARENT); DrawTextW(dc, s, -1, r, how);
    SelectObject(dc, old); DeleteObject(f);
}
static void paint(HANDLE dc) {
    RECT all = { 0, 0, W, H }, top = { 40, 60, W - 40, 130 }, mid = { 40, 150, W - 40, 250 };
    fill(dc, &all, RGB(24, 27, 34));
    text(dc, L"Hello from your own window", &top, 40, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    text(dc, taps ? L"The touch screen works. Tap the button to leave." : L"Tap anywhere to see if the touch screen reaches us.", &mid, 26, RGB(180, 186, 198), DT_CENTER | DT_WORDBREAK);
    fill(dc, &button, RGB(30, 130, 76));
    text(dc, L"Exit", &button, 30, RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
static i32 proc(HWND h, u32 m, u32 wp, i32 lp) {
    i32 x = (i16)(lp & 0xffff), y = (i16)((u32)lp >> 16);
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HANDLE dc = BeginPaint(h, &ps); paint(dc); EndPaint(h, &ps); return 0; }
    case WM_LBUTTONDOWN:
        if (x >= button.left && x < button.right && y >= button.top && y < button.bottom) over = 1;
        else { taps++; InvalidateRect(h, NULL, FALSE); }
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    WNDCLASSW wc; MSG m; u32 t0 = GetTickCount();
    W = GetSystemMetrics(SM_CXSCREEN); H = GetSystemMetrics(SM_CYSCREEN);
    button.left = W / 2 - 110; button.right = W / 2 + 110; button.top = H - 140; button.bottom = H - 60;
    memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"StarterWindow";
    RegisterClassW(&wc);
    wnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"window", WS_POPUP | WS_VISIBLE, 0, 0, W, H, NULL, NULL, inst, NULL);
    if (!wnd) TerminateProcess(CE_CURPROC, 1);
    UpdateWindow(wnd);
    while (!over && GetTickCount() - t0 < 60000) {          /* a program that cannot be closed is a bad guest: always have a way out */
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
        Sleep(10);
    }
    DestroyWindow(wnd);
    TerminateProcess(CE_CURPROC, 0);
    return 0;
}
