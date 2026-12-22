/* report.h: writes a text report next to the program, line by line. Include it in exactly one .c file per program.
 * On most units there is no console, so a report on the USB stick is the way to find out what happened. Every section is flushed
 * before the next one starts: after a crash you still have everything up to the crash. rpt_nlm() lines also go to the debug output. */
#ifndef REPORT_H
#define REPORT_H
#include "wince.h"
#pragma clang diagnostic ignored "-Wunused-function"

static HANDLE rpt_file = INVALID_HANDLE_VALUE;
static char rpt_buf[640];
static u32 rpt_n;
static const char *rpt_tag = "app";

static void rpt_open(const char *tag, const WCHAR *exe_path, const WCHAR *name) {
    WCHAR out[MAX_PATH + 40];
    int i, last = -1, j = 0;
    rpt_tag = tag;
    for (i = 0; exe_path[i] && i < MAX_PATH; i++) if (exe_path[i] == '\\') last = i;
    for (i = 0; i <= last; i++) out[i] = exe_path[i];
    if (last < 0) { out[0] = '\\'; i = 1; }
    while (name[j] && i < MAX_PATH + 30) out[i++] = name[j++];
    out[i] = 0;
    rpt_file = CreateFileW(out, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
}
static void rpt_c(char c) { if (rpt_n < sizeof rpt_buf - 4) rpt_buf[rpt_n++] = c; }
static void rpt_s(const char *s) { while (*s) rpt_c(*s++); }
static void rpt_w(const WCHAR *w) { while (*w) { WCHAR c = *w++; rpt_c((c >= 32 && c < 127) ? (char)c : '?'); } }
static void rpt_u(u32 v) {
    char t[12]; int n = 0;
    if (!v) t[n++] = '0';
    while (v) { t[n++] = (char)('0' + v % 10); v /= 10; }
    while (n) rpt_c(t[--n]);
}
static void rpt_x(u32 v) {
    int i;
    rpt_s("0x");
    for (i = 28; i >= 0; i -= 4) { u32 d = (v >> i) & 15; rpt_c((char)(d < 10 ? '0' + d : 'a' + d - 10)); }
}
static void rpt_b(const u8 *p, u32 n) {
    u32 i;
    for (i = 0; i < n; i++) { u32 d = p[i]; rpt_c((char)((d >> 4) < 10 ? '0' + (d >> 4) : 'a' + (d >> 4) - 10));
        rpt_c((char)((d & 15) < 10 ? '0' + (d & 15) : 'a' + (d & 15) - 10)); rpt_c(' '); }
}
/* write the line to the report file only */
static void rpt_nl(void) {
    if (rpt_file != INVALID_HANDLE_VALUE) {
        DWORD wr = 0;
        rpt_buf[rpt_n] = '\r'; rpt_buf[rpt_n + 1] = '\n';
        WriteFile(rpt_file, rpt_buf, rpt_n + 2, &wr, NULL);
    }
    rpt_n = 0;
}
/* write the line to the report file and to the debug output */
static void rpt_nlm(void) {
    WCHAR dbg[700];
    u32 i, k = 0;
    for (i = 0; rpt_tag[i] && k < 60; i++) dbg[k++] = (WCHAR)rpt_tag[i];
    dbg[k++] = ':'; dbg[k++] = ' ';
    for (i = 0; i < rpt_n && k < 690; i++) dbg[k++] = (WCHAR)(u8)rpt_buf[i];
    dbg[k++] = '\n'; dbg[k] = 0;
    OutputDebugStringW(dbg);
    rpt_nl();
}
static void rpt_flush(void) { if (rpt_file != INVALID_HANDLE_VALUE) FlushFileBuffers(rpt_file); }
static void rpt_close(void) {
    if (rpt_file != INVALID_HANDLE_VALUE) { FlushFileBuffers(rpt_file); CloseHandle(rpt_file); rpt_file = INVALID_HANDLE_VALUE; }
}
/* section header + flush, so a crash in the next section still leaves everything before it on disk */
static void rpt_sec(const char *name) { rpt_nl(); rpt_s("== "); rpt_s(name); rpt_nlm(); rpt_flush(); }
#endif
