/* sysinfo: looks around on the unit without changing anything and writes sysinfo_report.txt next to itself. Start here to plan your project:
 * processor, memory, disks and what is on their top level, drivers, running programs, sound formats, and whether your own DLLs load.
 * The registry is opened for reading only, no sound is played. READ THE REPORT BEFORE YOU SHARE IT: it can name devices of yours. */
#include "wince.h"
#include "report.h"

static u32 reg_lines;
static u32 vbuf[516];                    /* 2064 bytes, 4 aligned, used for registry values */

static DWORD mb_thread(LPVOID arg) {
    MessageBoxW(NULL, L"Done. sysinfo_report.txt is next to the program.", L"sysinfo",
                MB_OK | MB_TOPMOST | MB_SETFOREGROUND);
    return 0;
}

/* ---------------------------------------------------------------- identity */
static void identity(const WCHAR *path) {
    OSVERSIONINFOW ver;
    SYSTEM_INFO si;
    MEMORYSTATUS ms;
    rpt_sec("identity");
    rpt_s("exe: "); rpt_w(path); rpt_nl();
    ver.dwOSVersionInfoSize = sizeof ver;
    if (GetVersionExW(&ver)) {
        rpt_s("os: "); rpt_u(ver.dwMajorVersion); rpt_s("."); rpt_u(ver.dwMinorVersion);
        rpt_s(" build "); rpt_u(ver.dwBuildNumber); rpt_s(" platform "); rpt_u(ver.dwPlatformId); rpt_nl();
    }
    GetSystemInfo(&si);
    rpt_s("cpu: arch "); rpt_u(si.wProcessorArchitecture); rpt_s(" type "); rpt_u(si.dwProcessorType);
    rpt_s(" cores "); rpt_u(si.dwNumberOfProcessors); rpt_s(" page "); rpt_u(si.dwPageSize); rpt_nl();
    ms.dwLength = sizeof ms;
    GlobalMemoryStatus(&ms);
    rpt_s("mem: total "); rpt_u(ms.dwTotalPhys / 1024); rpt_s(" KB, free "); rpt_u(ms.dwAvailPhys / 1024);
    rpt_s(" KB, load "); rpt_u(ms.dwMemoryLoad); rpt_s("%"); rpt_nl();
    rpt_s("tick: "); rpt_u(GetTickCount()); rpt_nl();
}

/* ---------------------------------------------------------------- volumes */
static u32 mb_of(ULARGE v) { return (v.hi << 12) | (v.lo >> 20); }

static void volumes(void) {
    static FINDDATA fd;
    HANDLE h;
    int count = 0;
    rpt_sec("volumes (root folders, size and free space in MB)");
    h = FindFirstFileW(L"\\*", &fd);
    if (h == INVALID_HANDLE_VALUE) { rpt_s("FindFirstFile failed "); rpt_u(GetLastError()); rpt_nl(); return; }
    do {
        WCHAR p[MAX_PATH];
        ULARGE av, tot, fr;
        int i = 0, j = 0;
        p[i++] = '\\';
        while (fd.cFileName[j] && i < MAX_PATH - 3) p[i++] = fd.cFileName[j++];
        p[i++] = '\\'; p[i] = 0;
        rpt_w(fd.cFileName); rpt_s((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? "  [dir]" : "  [file]");
        rpt_s(" attr "); rpt_x(fd.dwFileAttributes);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            av.lo = av.hi = tot.lo = tot.hi = fr.lo = fr.hi = 0;
            if (GetDiskFreeSpaceExW(p, &av, &tot, &fr)) {
                rpt_s("  total "); rpt_u(mb_of(tot)); rpt_s(" MB, free "); rpt_u(mb_of(fr)); rpt_s(" MB");
            } else {
                rpt_s("  (no size info, error "); rpt_u(GetLastError()); rpt_s(")");
            }
        }
        rpt_nl();
    } while (++count < 80 && FindNextFileW(h, &fd));
    FindClose(h);
}

/* ---------------------------------------------------------------- registry (read only) */
static void show_value(const WCHAR *name, DWORD type, const u8 *d, DWORD cb) {
    rpt_s("    "); rpt_w(name[0] ? name : L"(default)"); rpt_s(" = ");
    if (type == 1 || type == 2) {
        rpt_s("\""); rpt_w((const WCHAR *)d); rpt_s("\"");
    } else if (type == 4 && cb >= 4) {
        u32 v = *(const u32 *)d;
        rpt_x(v); rpt_s(" ("); rpt_u(v); rpt_s(")");
    } else if (type == 7) {
        const WCHAR *w = (const WCHAR *)d;
        int guard = 0;
        rpt_s("multi: ");
        while (*w && guard++ < 16) { rpt_s("\""); rpt_w(w); rpt_s("\" "); while (*w) w++; w++; }
    } else {
        rpt_s("type "); rpt_u(type); rpt_s(" bin["); rpt_u(cb); rpt_s("] "); rpt_b(d, cb > 24 ? 24 : cb);
    }
    rpt_nl();
}

static void dump_key(HKEY root, const WCHAR *path, int depth) {
    HKEY k;
    i32 r;
    DWORD i, cn, type, cb;
    WCHAR nm[260];
    rpt_s("[key] "); rpt_s(root == HKLM ? "HKLM\\" : "HKCR\\"); rpt_w(path); rpt_nl();
    r = RegOpenKeyExW(root, path, 0, KEY_READ, &k);
    if (r) { rpt_s("    open failed, error "); rpt_u((u32)r); rpt_nl(); return; }
    for (i = 0; i < 400 && reg_lines < 3000; i++) {
        cn = 260; cb = sizeof vbuf - 4; type = 0;
        r = RegEnumValueW(k, i, nm, &cn, NULL, &type, (u8 *)vbuf, &cb);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r == ERROR_MORE_DATA) { rpt_s("    "); rpt_w(nm); rpt_s(" = (value too large, "); rpt_u(cb); rpt_s(" bytes)"); rpt_nl(); reg_lines++; continue; }
        if (r) break;
        ((u8 *)vbuf)[cb] = 0; ((u8 *)vbuf)[cb + 1] = 0; ((u8 *)vbuf)[cb + 2] = 0; ((u8 *)vbuf)[cb + 3] = 0;
        show_value(nm, type, (const u8 *)vbuf, cb);
        reg_lines++;
    }
    for (i = 0; i < 400 && reg_lines < 3000; i++) {
        cn = 260;
        r = RegEnumKeyExW(k, i, nm, &cn, NULL, NULL, NULL, NULL);
        if (r) break;
        rpt_s("    <subkey> "); rpt_w(nm); rpt_nl();
        reg_lines++;
        if (depth > 0) {
            WCHAR child[300];
            int a = 0, b = 0;
            while (path[a] && a < 270) { child[a] = path[a]; a++; }
            if (a) child[a++] = '\\';
            while (nm[b] && a < 298) child[a++] = nm[b++];
            child[a] = 0;
            dump_key(root, child, depth - 1);
        }
    }
    RegCloseKey(k);
}

static void registry(void) {
    rpt_sec("registry, read only");
    dump_key(HKLM, L"Drivers\\Active", 1);
    dump_key(HKLM, L"Drivers\\BuiltIn", 0);
}

/* ---------------------------------------------------------------- processes */
static void processes(void) {
    static PROCESSENTRY32 pe;
    HANDLE s;
    int n = 0;
    rpt_sec("processes");
    s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE || !s) { rpt_s("snapshot failed, error "); rpt_u(GetLastError()); rpt_nl(); return; }
    pe.dwSize = sizeof pe;
    if (Process32First(s, &pe)) {
        do {
            rpt_s("pid "); rpt_u(pe.th32ProcessID); rpt_s(" threads "); rpt_u(pe.cntThreads);
            rpt_s(" base "); rpt_x(pe.th32MemoryBase); rpt_s("  "); rpt_w(pe.szExeFile); rpt_nl();
            pe.dwSize = sizeof pe;
        } while (++n < 80 && Process32Next(s, &pe));
    } else {
        rpt_s("Process32First failed, error "); rpt_u(GetLastError()); rpt_nl();
    }
    CloseToolhelp32Snapshot(s);
}

/* ---------------------------------------------------------------- waveOut, queries only */
static void waveout(void) {
    static const struct { u32 rate; u16 ch; } fm[] = { {44100, 2}, {48000, 2}, {24000, 1}, {16000, 1}, {16000, 2}, {8000, 1} };
    u32 n, i, r;
    int k;
    rpt_sec("waveOut (queries only, no sound is ever played)");
    n = waveOutGetNumDevs();
    rpt_s("devices: "); rpt_u(n); rpt_nl();
    for (i = 0; i < n && i < 4; i++) {
        WAVEOUTCAPS c;
        u32 vol = 0;
        c.szPname[0] = 0; c.dwFormats = 0; c.wChannels = 0; c.dwSupport = 0;
        r = waveOutGetDevCaps(i, &c, sizeof c);
        rpt_s("dev "); rpt_u(i); rpt_s(": GetDevCaps result "); rpt_u(r);
        if (r == 0) { rpt_s(", name "); rpt_w(c.szPname); rpt_s(", channels "); rpt_u(c.wChannels); rpt_s(", formats "); rpt_x(c.dwFormats); rpt_s(", support "); rpt_x(c.dwSupport); }
        rpt_nl();
        r = waveOutGetVolume(i, &vol);
        rpt_s("  GetVolume result "); rpt_u(r); rpt_s(", value "); rpt_x(vol); rpt_nl();
    }
    for (k = 0; k < (int)(sizeof fm / sizeof fm[0]); k++) {
        WAVEFORMATEX f;
        f.wFormatTag = 1; f.nChannels = fm[k].ch; f.nSamplesPerSec = fm[k].rate; f.wBitsPerSample = 16;
        f.nBlockAlign = (u16)(f.nChannels * 2); f.nAvgBytesPerSec = f.nSamplesPerSec * f.nBlockAlign; f.cbSize = 0;
        r = waveOutOpen(NULL, WAVE_MAPPER, &f, 0, 0, WAVE_FORMAT_QUERY);
        rpt_s("format "); rpt_u(fm[k].rate); rpt_s(" Hz, "); rpt_u(fm[k].ch); rpt_s(" ch, 16 bit: query result "); rpt_u(r); rpt_s(r == 0 ? " (accepted)" : " (not accepted)"); rpt_nl();
    }
}

/* ---------------------------------------------------------------- DLL load test */
static void dll_test(const WCHAR *exe) {
    WCHAR p[MAX_PATH + 20];
    int i, last = -1, j = 0;
    HMODULE m;
    rpt_sec("DLL load test (user mode, from this folder)");
    for (i = 0; exe[i] && i < MAX_PATH; i++) if (exe[i] == '\\') last = i;
    for (i = 0; i <= last; i++) p[i] = exe[i];
    { static const WCHAR nm[] = L"hello_dll.dll"; while (nm[j]) p[i++] = nm[j++]; p[i] = 0; }
    rpt_s("path: "); rpt_w(p); rpt_nl();
    if (GetFileAttributesW(p) == 0xFFFFFFFFu) { rpt_s("hello_dll.dll is not there, skipping"); rpt_nl(); return; }
    rpt_s("LoadLibrary..."); rpt_nl(); rpt_flush();
    m = LoadLibraryW(p);
    if (!m) { rpt_s("LoadLibrary FAILED, error "); rpt_u(GetLastError()); rpt_nl(); return; }
    rpt_s("LoadLibrary ok, module "); rpt_x((u32)m); rpt_nl(); rpt_flush();
    {
        u32 (*f)(void) = (u32 (*)(void))GetProcAddressW(m, L"hello_answer");
        u32 (*g)(u32, u32) = (u32 (*)(u32, u32))GetProcAddressW(m, L"hello_add");
        if (f) { rpt_s("hello_answer() = "); rpt_x(f()); rpt_s(f() == 0x12345678u ? "  (correct)" : "  (WRONG)"); rpt_nl(); }
        else { rpt_s("GetProcAddress hello_answer failed, error "); rpt_u(GetLastError()); rpt_nl(); }
        if (g) { rpt_s("hello_add(40,2) = "); rpt_u(g(40, 2)); rpt_nl(); }
    }
    FreeLibrary(m);
    rpt_s("FreeLibrary done"); rpt_nl();
}

int entry(HANDLE hInst, HANDLE hPrev, LPWSTR cmd, int show) {
    WCHAR path[MAX_PATH];
    path[0] = 0;
    GetModuleFileNameW(NULL, path, MAX_PATH);
    rpt_open("sysinfo", path, L"sysinfo_report.txt");
    rpt_s("sysinfo start"); rpt_nlm();
    identity(path);
    volumes();
    registry();
    processes();
    waveout();
    dll_test(path);
    rpt_sec("end");
    rpt_s("sysinfo finished normally"); rpt_nlm();
    rpt_close();
    {
        DWORD tid = 0;
        HANDLE th = CreateThread(NULL, 0, mb_thread, NULL, 0, &tid);
        if (th) WaitForSingleObject(th, 20000);
    }
    TerminateProcess(CE_CURPROC, 0);
    return 0;
}
