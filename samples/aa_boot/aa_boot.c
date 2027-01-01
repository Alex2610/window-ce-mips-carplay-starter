/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aa_boot: shows the floating button of Android Auto when the unit is switched on. aa_button installs it, after asking, as \Storage Card\iTaskMgr.exe: one of the names that the
 * unit's own ULC_launcher.exe (software 9.1.3) looks for at power on, and that the factory left empty.
 * It must never be in the way of the unit's own start: the first copy starts a second one and ends at once. The second one waits for \Storage Card4 and starts aa_button.exe there.
 * No window, writes nothing, and does nothing at all when the button is not there any more. */
#include "wince.h"
#define BUTTON L"\\Storage Card4\\AndroidAuto\\aa_button.exe"
#define ALLOWED L"\\Storage Card4\\AndroidAuto\\avvio.on"
const volatile char mark[] = "MN2-AA-BOOT";                                      /* aa_button knows by this that the file is ours, and removes no other */
static int there(const WCHAR *p) { return GetFileAttributesW(p) != 0xffffffffu; }
static void start(const WCHAR *p, const WCHAR *arg) { PROCESS_INFORMATION pi; if (CreateProcessW(p, arg, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } }
int entry(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
    WCHAR me[MAX_PATH]; int i;
    if (mark[0] != 'M') TerminateProcess(CE_CURPROC, 1);
    if (!cmd || cmd[0] != 'w') { me[0] = 0; GetModuleFileNameW(NULL, me, MAX_PATH); start(me, L"w"); TerminateProcess(CE_CURPROC, 0); }
    for (i = 0; i < 90 && !there(BUTTON); i++) Sleep(1000);
    if (there(BUTTON) && there(ALLOWED)) start(BUTTON, L"boot");
    TerminateProcess(CE_CURPROC, 0); return 0;
}
