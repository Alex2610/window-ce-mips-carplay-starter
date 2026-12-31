/* wince.h: Windows CE 6 declarations for small programs without any SDK (clang, -ffreestanding -fshort-wchar).
 * Written from public documentation, nothing in here comes from a Microsoft SDK. Structures are only as complete as the samples need.
 *
 * A function works as soon as it is declared here AND its number stands in ordinals/<dll>.txt: tools/celd.py binds imports by number. */
#ifndef WINCE_H
#define WINCE_H

typedef unsigned char u8;
typedef signed char i8;
typedef unsigned short u16;
typedef short i16;
typedef unsigned int u32;
typedef int i32;

typedef u16 WCHAR;
typedef WCHAR *LPWSTR;
typedef const WCHAR *LPCWSTR;
typedef void *HANDLE;
typedef HANDLE HWND, HINSTANCE, HMODULE;
typedef u32 DWORD;
typedef int BOOL;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef DWORD *LPDWORD;

#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define MAX_PATH 260

#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_ATTRIBUTE_DIRECTORY 0x10

#define MB_OK 0
#define MB_SETFOREGROUND 0x10000
#define MB_TOPMOST 0x40000

/* CE: GetCurrentProcess() is a constant pseudo handle */
#define CE_CURPROC ((HANDLE)66)

typedef struct {
    DWORD dwOSVersionInfoSize, dwMajorVersion, dwMinorVersion, dwBuildNumber, dwPlatformId;
    WCHAR szCSDVersion[128];
} OSVERSIONINFOW;

typedef struct {
    u16 wProcessorArchitecture, wReserved;
    DWORD dwPageSize;
    void *lpMinimumApplicationAddress, *lpMaximumApplicationAddress;
    DWORD dwActiveProcessorMask, dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity;
    u16 wProcessorLevel, wProcessorRevision;
} SYSTEM_INFO;

typedef struct {
    DWORD dwLength, dwMemoryLoad, dwTotalPhys, dwAvailPhys, dwTotalPageFile, dwAvailPageFile, dwTotalVirtual, dwAvailVirtual;
} MEMORYSTATUS;

/* CE WIN32_FIND_DATAW: attrs, 3 FILETIMEs, sizeHigh, sizeLow, dwOID, cFileName[260]. The buffer is oversized on purpose. */
typedef struct {
    DWORD dwFileAttributes;
    DWORD ft[6];
    DWORD nFileSizeHigh, nFileSizeLow, dwOID;
    WCHAR cFileName[MAX_PATH];
    u8 pad[256];
} FINDDATA;

int MessageBoxW(HWND, LPCWSTR text, LPCWSTR caption, u32 type);
HANDLE CreateFileW(LPCWSTR name, DWORD access, DWORD share, void *sec, DWORD disp, DWORD flags, HANDLE tmpl);
BOOL WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD, void *ovl);
BOOL ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, void *ovl);
BOOL FlushFileBuffers(HANDLE);
BOOL CloseHandle(HANDLE);
DWORD GetModuleFileNameW(HMODULE, LPWSTR, DWORD);
BOOL GetVersionExW(OSVERSIONINFOW *);
void GetSystemInfo(SYSTEM_INFO *);
void GlobalMemoryStatus(MEMORYSTATUS *);
HANDLE FindFirstFileW(LPCWSTR, FINDDATA *);
BOOL FindNextFileW(HANDLE, FINDDATA *);
BOOL FindClose(HANDLE);
DWORD GetTickCount(void);
void Sleep(DWORD);
BOOL TerminateProcess(HANDLE, DWORD);
void OutputDebugStringW(LPCWSTR);
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);
HANDLE CreateThread(void *sec, DWORD stack, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD flags, LPDWORD tid);
DWORD WaitForSingleObject(HANDLE, DWORD ms);

/* ---- files, libraries, registry ---- */
#define MB_YESNO 4
#define IDYES 6
#define IDNO 7
#define ERROR_NO_MORE_ITEMS 259
#define ERROR_MORE_DATA 234

DWORD GetLastError(void);
void SetLastError(DWORD);
DWORD GetFileAttributesW(LPCWSTR);
BOOL CreateDirectoryW(LPCWSTR, void *sec);
BOOL DeleteFileW(LPCWSTR);
BOOL RemoveDirectoryW(LPCWSTR);

typedef struct { DWORD lo, hi; } ULARGE;
BOOL GetDiskFreeSpaceExW(LPCWSTR path, ULARGE *avail, ULARGE *total, ULARGE *freeb);

HMODULE LoadLibraryW(LPCWSTR);
void *GetProcAddressW(HMODULE, LPCWSTR);
BOOL FreeLibrary(HMODULE);

/* registry (read only use) */
typedef HANDLE HKEY;
#define HKCR ((HKEY)0x80000000u)
#define HKLM ((HKEY)0x80000002u)
#define KEY_READ 0x20019
i32 RegOpenKeyExW(HKEY, LPCWSTR sub, DWORD opt, DWORD sam, HKEY *out);
i32 RegCloseKey(HKEY);
i32 RegQueryValueExW(HKEY, LPCWSTR name, DWORD *zero, DWORD *type, void *data, DWORD *len);
i32 RegEnumKeyExW(HKEY, DWORD idx, LPWSTR name, LPDWORD cchName, LPDWORD rsv, LPWSTR cls, LPDWORD cchCls, void *ft);
i32 RegEnumValueW(HKEY, DWORD idx, LPWSTR name, LPDWORD cchName, LPDWORD rsv, LPDWORD type, u8 *data, LPDWORD cbData);

/* toolhelp.dll */
typedef struct {
    DWORD dwSize, cntUsage, th32ProcessID, th32DefaultHeapID, th32ModuleID, cntThreads, th32ParentProcessID;
    i32 pcPriClassBase;
    DWORD dwFlags;
    WCHAR szExeFile[MAX_PATH];
    DWORD th32MemoryBase, th32AccessKey;
} PROCESSENTRY32;
#define TH32CS_SNAPPROCESS 2
HANDLE CreateToolhelp32Snapshot(DWORD flags, DWORD pid);
BOOL Process32First(HANDLE, PROCESSENTRY32 *);
BOOL Process32Next(HANDLE, PROCESSENTRY32 *);
BOOL CloseToolhelp32Snapshot(HANDLE);

/* waveOut */
typedef struct { u16 wFormatTag, nChannels; u32 nSamplesPerSec, nAvgBytesPerSec; u16 nBlockAlign, wBitsPerSample, cbSize; } WAVEFORMATEX;
typedef struct { char *lpData; u32 dwBufferLength, dwBytesRecorded, dwUser, dwFlags, dwLoops; void *lpNext; u32 reserved; } WAVEHDR;
typedef struct { u16 wMid, wPid; u32 vDriverVersion; WCHAR szPname[32]; u32 dwFormats; u16 wChannels, wReserved1; u32 dwSupport; } WAVEOUTCAPS;
#define WAVE_MAPPER 0xFFFFFFFFu
#define WAVE_FORMAT_QUERY 1
#define WHDR_DONE 1
u32 waveOutGetNumDevs(void);
u32 waveOutGetDevCaps(u32 id, WAVEOUTCAPS *, u32 cb);
u32 waveOutGetVolume(u32 id, u32 *vol);
u32 waveOutOpen(HANDLE *out, u32 id, const WAVEFORMATEX *, u32 cb, u32 inst, u32 flags);
u32 waveOutPrepareHeader(HANDLE, WAVEHDR *, u32 cb);
u32 waveOutWrite(HANDLE, WAVEHDR *, u32 cb);
u32 waveOutUnprepareHeader(HANDLE, WAVEHDR *, u32 cb);
u32 waveOutPause(HANDLE);
u32 waveOutRestart(HANDLE);
u32 waveOutReset(HANDLE);
u32 waveOutClose(HANDLE);

/* ---- windows ---- */
typedef struct { i32 left, top, right, bottom; } RECT;
typedef struct { i32 x, y; } POINT;
typedef struct { HWND hwnd; u32 message; u32 wParam; i32 lParam; DWORD time; POINT pt; } MSG;
typedef i32 (*WNDPROC)(HWND, u32 msg, u32 wp, i32 lp);
typedef struct {
    u32 style; WNDPROC lpfnWndProc; i32 cbClsExtra, cbWndExtra; HINSTANCE hInstance;
    HANDLE hIcon, hCursor, hbrBackground; LPCWSTR lpszMenuName, lpszClassName;
} WNDCLASSW;
typedef struct { HANDLE hdc; BOOL fErase; RECT rcPaint; BOOL fRestore, fIncUpdate; u8 rgbReserved[32]; } PAINTSTRUCT;

#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
#define WS_CLIPCHILDREN 0x02000000u
#define WS_EX_TOPMOST 8
#define SW_HIDE 0
#define SW_SHOW 5
#define WM_CREATE 1
#define WM_DESTROY 2
#define WM_PAINT 0x000F
#define WM_CLOSE 0x0010
#define WM_ERASEBKGND 0x0014
#define WM_TIMER 0x0113
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define PM_REMOVE 1
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1

u16 RegisterClassW(const WNDCLASSW *);
HWND CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR name, DWORD style, i32 x, i32 y, i32 w, i32 h, HWND parent, HANDLE menu, HINSTANCE inst, void *param);
i32 DefWindowProcW(HWND, u32, u32, i32);
HWND FindWindowW(LPCWSTR cls, LPCWSTR title);
BOOL IsWindowVisible(HWND);
BOOL PostMessageW(HWND, u32, u32, i32);
BOOL DestroyWindow(HWND);
BOOL ShowWindow(HWND, i32);
BOOL SetWindowPos(HWND, HWND after, i32 x, i32 y, i32 w, i32 h, u32 flags);
BOOL GetWindowRect(HWND, RECT *);
HWND SetCapture(HWND);
BOOL ReleaseCapture(void);
BOOL UpdateWindow(HWND);
BOOL InvalidateRect(HWND, const RECT *, BOOL erase);
BOOL SetForegroundWindow(HWND);
BOOL GetClientRect(HWND, RECT *);
i32 GetSystemMetrics(i32);
BOOL PeekMessageW(MSG *, HWND, u32 lo, u32 hi, u32 remove);
BOOL TranslateMessage(const MSG *);
i32 DispatchMessageW(const MSG *);

/* ---- GDI ---- */
typedef struct {
    i32 lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight;
    u8 lfItalic, lfUnderline, lfStrikeOut, lfCharSet, lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily;
    WCHAR lfFaceName[32];
} LOGFONTW;
#define RGB(r, g, b) ((u32)((r) | ((g) << 8) | ((b) << 16)))
#define TRANSPARENT 1
#define DT_CENTER 1
#define DT_VCENTER 4
#define DT_WORDBREAK 0x10
#define DT_SINGLELINE 0x20
HANDLE BeginPaint(HWND, PAINTSTRUCT *);
BOOL EndPaint(HWND, const PAINTSTRUCT *);
HANDLE CreateFontIndirectW(const LOGFONTW *);
HANDLE CreateSolidBrush(u32 rgb);
HANDLE SelectObject(HANDLE dc, HANDLE obj);
BOOL DeleteObject(HANDLE);
i32 FillRect(HANDLE dc, const RECT *, HANDLE brush);
i32 DrawTextW(HANDLE dc, LPCWSTR text, i32 n, RECT *, u32 fmt);
u32 SetTextColor(HANDLE dc, u32 rgb);
i32 SetBkMode(HANDLE dc, i32 mode);

typedef struct { u32 biSize; i32 biWidth, biHeight; u16 biPlanes, biBitCount; u32 biCompression, biSizeImage; i32 biXPels, biYPels; u32 biClrUsed, biClrImportant; u32 mask[3]; } BITMAPINFO565;
#define BI_BITFIELDS 3
#define SRCCOPY 0x00CC0020u
HANDLE GetDC(HWND);
i32 ReleaseDC(HWND, HANDLE dc);
HANDLE CreateCompatibleDC(HANDLE dc);
BOOL DeleteDC(HANDLE dc);
HANDLE CreateDIBSection(HANDLE dc, const void *info, u32 usage, void **bits, HANDLE section, DWORD offset);
BOOL BitBlt(HANDLE dst, i32 x, i32 y, i32 w, i32 h, HANDLE src, i32 sx, i32 sy, u32 rop);
i32 ExtEscape(HANDLE dc, i32 code, i32 nin, const void *in, i32 nout, void *out);

/* ---- processes, threads, memory ---- */
typedef struct { HANDLE hProcess, hThread; DWORD dwProcessId, dwThreadId; } PROCESS_INFORMATION;
BOOL CreateProcessW(LPCWSTR app, LPCWSTR cmd, void *sa1, void *sa2, BOOL inherit, DWORD flags, void *env, LPCWSTR dir, void *si, PROCESS_INFORMATION *);
BOOL GetExitCodeProcess(HANDLE, DWORD *);
BOOL CeSetThreadPriority(HANDLE, i32);
#define CE_CURTHREAD ((HANDLE)65)
typedef struct { u32 lo, hi; } LARGE;
BOOL QueryPerformanceCounter(LARGE *);
BOOL QueryPerformanceFrequency(LARGE *);
#define MEM_COMMIT 0x1000
#define MEM_RELEASE 0x8000
#define PAGE_READWRITE 4
void *VirtualAlloc(void *, DWORD size, DWORD type, DWORD prot);
BOOL VirtualFree(void *, DWORD size, DWORD type);
void *LocalAlloc(u32 flags, u32 size);
void *LocalFree(void *);
DWORD GetFileSize(HANDLE, DWORD *hi);
BOOL KernelIoControl(DWORD code, void *in, DWORD inlen, void *out, DWORD outlen, DWORD *ret);

/* CE CRITICAL_SECTION is 20 bytes; the buffer is oversized on purpose */
typedef struct { u32 rsv[8]; } CRITICAL_SECTION;
void InitializeCriticalSection(CRITICAL_SECTION *);
void EnterCriticalSection(CRITICAL_SECTION *);
void LeaveCriticalSection(CRITICAL_SECTION *);
i32 InterlockedIncrement(i32 *);
i32 InterlockedDecrement(i32 *);
i32 InterlockedExchange(i32 *, i32);
HANDLE CreateEventW(void *sec, BOOL manual, BOOL initial, LPCWSTR name);
BOOL EventModify(HANDLE, DWORD what);              /* what is behind SetEvent and ResetEvent on Windows CE */
#define SetEvent(h) EventModify(h, 3)
#define INFINITE 0xffffffffu
BOOL DeviceIoControl(HANDLE, DWORD code, void *in, DWORD inlen, void *out, DWORD outlen, DWORD *got, void *ovl);

/* ---- loading a stream interface driver at run time (kernel code: a mistake in it takes the whole system down) ---- */
HANDLE RegisterDevice(LPCWSTR type, DWORD index, LPCWSTR lib, DWORD info);
BOOL DeregisterDevice(HANDLE);

void *memcpy(void *, const void *, u32);
void *memset(void *, int, u32);

#endif
