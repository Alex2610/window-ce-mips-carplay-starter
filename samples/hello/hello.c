/* hello: does the unit run a program of ours at all? Writes hello_report.txt next to itself and shows a message box.
 * The report comes first: it proves that the program ran even if the box is hidden behind the factory's screen. It always ends by itself. */
#include "wince.h"
#include "report.h"

static DWORD box(LPVOID arg) {
    MessageBoxW(NULL, L"It runs. The report is next to the program.", L"hello", MB_OK | MB_TOPMOST | MB_SETFOREGROUND);
    return 0;
}

int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    WCHAR path[MAX_PATH]; OSVERSIONINFOW v; SYSTEM_INFO si; MEMORYSTATUS m; HANDLE t;
    path[0] = 0;
    GetModuleFileNameW(NULL, path, MAX_PATH);
    rpt_open("hello", path, L"hello_report.txt");
    rpt_s("hello from "); rpt_w(path); rpt_nlm();
    v.dwOSVersionInfoSize = sizeof v;
    if (GetVersionExW(&v)) { rpt_s("Windows CE "); rpt_u(v.dwMajorVersion); rpt_c('.'); rpt_u(v.dwMinorVersion); rpt_s(", build "); rpt_u(v.dwBuildNumber); rpt_nl(); }
    GetSystemInfo(&si);
    rpt_s("processor architecture "); rpt_u(si.wProcessorArchitecture); rpt_s(" (1 = MIPS, 5 = ARM), type "); rpt_u(si.dwProcessorType); rpt_nl();
    m.dwLength = sizeof m; GlobalMemoryStatus(&m);
    rpt_s("memory "); rpt_u(m.dwTotalPhys / 1024); rpt_s(" KB, free "); rpt_u(m.dwAvailPhys / 1024); rpt_s(" KB"); rpt_nl();
    rpt_close();
    t = CreateThread(NULL, 0, box, NULL, 0, NULL);
    if (t) WaitForSingleObject(t, 20000);                    /* nobody can reach the button? Then it ends after 20 seconds */
    TerminateProcess(CE_CURPROC, 0);
    return 0;
}
