/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aa_button: a small button that floats above everything and starts Android Auto (aa_run.exe in the same folder). Drag it where you like, hold it for 3 seconds to close it.
 * Started from a stick it offers to copy Android Auto into the unit's own memory (\Storage Card4\AndroidAuto), to update what is there, or to remove it.
 * It writes only in that folder. One exception, after a question of its own: \Storage Card\iTaskMgr.exe (samples/aa_boot), which shows the button when the unit is switched on. If a
 * file of that name is there and is not ours, it stays as it is.
 * The unit's own ULC_launcher.exe runs \MD\ULC2_recovery.exe whenever a stick appears. A copy of this program with that name on the stick shows the button without a question when the
 * folder has the same files as the stick; only when they differ, or nothing is installed yet, it asks.
 * Nothing is overwritten: new files are made with CREATE_NEW, which Windows refuses when the name exists, and before that only files are deleted that we wrote ourselves (names and
 * checksums in installati.txt). The factory's programs are read before and after, and the result goes to aa_controllo.txt (English: aa_check.txt) next to this program.
 * A copy with the name aa_rimuovi.exe or aa_remove.exe takes everything away again. */
#include "wince.h"
#include "../../aa/lang.h"
#include "icon.h"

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
static int put(const WCHAR *p, const void *d, u32 n, DWORD how) {
    DWORD w = 0; HANDLE f = CreateFileW(p, GENERIC_WRITE, 0, NULL, how, FILE_ATTRIBUTE_NORMAL, NULL); int ok; if (f == INVALID_HANDLE_VALUE) return 0;
    ok = WriteFile(f, d, n, &w, NULL) && w == n && FlushFileBuffers(f); CloseHandle(f); return ok;
}
static int save(const WCHAR *p, const void *d, u32 n) { return put(p, d, n, CREATE_ALWAYS); }             /* only for our own small notes */
#define ONLY_NEW 1                              /* CREATE_NEW: Windows itself refuses when the name exists */
static int copy(const WCHAR *a, const WCHAR *b) {                               /* and read again: what is there has to be what was meant */
    u32 n = 0, m = 0, i; u8 *d = load(a, &n), *e; int ok; if (!d) return 0;
    ok = put(b, d, n, ONLY_NEW); e = ok ? load(b, &m) : NULL; ok = e && m == n; for (i = 0; ok && i < n; i++) if (d[i] != e[i]) ok = 0;
    if (e) VirtualFree(e, 0, MEM_RELEASE);
    VirtualFree(d, 0, MEM_RELEASE); return ok;
}
static int camera(void);
static int start(const WCHAR *p) { PROCESS_INFORMATION pi; if (!CreateProcessW(p, NULL, NULL, NULL, FALSE, 0, NULL, NULL, NULL, &pi)) return 0; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return 1; }
static int close_old(void) { HWND w; int i; for (i = 0; i < 40 && (w = FindWindowW(CLASS, NULL)) != NULL; i++) { if (!(i % 10)) PostMessageW(w, WM_CLOSE, 0, 0); Sleep(100); } Sleep(300); return i < 40; }

/* ---------------------------------------------------------------- what is ours, and did anything else change? */
#define LIST HOME L"\\installati.txt"
static u32 crc_of(u32 c, const u8 *d, u32 n) { static u32 t[256]; u32 i, k, v; if (!t[1]) for (i = 0; i < 256; i++) { for (v = i, k = 0; k < 8; k++) v = v & 1 ? v >> 1 ^ 0xedb88320u : v >> 1; t[i] = v; } for (i = 0; i < n; i++) c = t[(c ^ d[i]) & 255] ^ c >> 8; return c; }
/* 0: cannot be read */
static int sum(const WCHAR *p, u32 *crc, u32 *size) {
    static u8 b[32768]; DWORD g = 0; u32 c = 0xffffffffu, n = 0; int ok = 1; HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | 2, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    while ((ok = ReadFile(f, b, sizeof b, &g, NULL)) != 0 && g) { c = crc_of(c, b, g); n += g; }
    CloseHandle(f); *crc = ~c; *size = n; return ok != 0;
}
static char note[6000]; static u32 note_n;                                      /* the text of aa_controllo.txt */
static void add(const char *t) { while (*t && note_n < sizeof note) note[note_n++] = *t++; }
static void addw(const WCHAR *t) { for (; *t && note_n < sizeof note; t++) note[note_n++] = *t < 127 ? (char)*t : '?'; }
static void addx(u32 v) { int i; for (i = 28; i >= 0 && note_n < sizeof note; i -= 4) note[note_n++] = "0123456789abcdef"[v >> i & 15]; }
static void note_save(void) { WCHAR p[MAX_PATH]; join(p, dir, TR(L"aa_controllo.txt", L"aa_check.txt")); save(p, note, note_n); }

static const WCHAR *const factory[] = {L"\\Storage Card\\System\\AppMain.exe", L"\\Storage Card\\System\\MicomManager.exe", L"\\Storage Card\\System\\Blue.exe", L"\\Storage Card\\System\\MgrUSB.exe",
    L"\\Storage Card\\System\\MgrIpod.exe", L"\\Storage Card\\System\\MgrDAB.exe", L"\\Storage Card\\System\\CmnDll.dll", L"\\Storage Card\\System\\CodeChecker.exe", L"\\Storage Card\\System\\UpgradeManager.exe",
    DISK L"\\NNG\\nngnavi.exe"};
#define FACTORY 10
static struct { int is; u32 crc, size; } was[FACTORY];
static void factory_before(void) { int i; for (i = 0; i < FACTORY; i++) was[i].is = sum(factory[i], &was[i].crc, &was[i].size); }
/* number of files that are not what they were. seen: how many could be compared */
static int factory_after(int *seen) {
    int i, bad = 0; *seen = 0; add(TR("\r\nFile Renault, prima e dopo:\r\n", "\r\nRenault files, before and after:\r\n"));
    for (i = 0; i < FACTORY; i++) {
        u32 c = 0, n = 0; int is = sum(factory[i], &c, &n), same_ = is == was[i].is && (!is || (c == was[i].crc && n == was[i].size));
        add(!is && !was[i].is ? TR("  non leggibile o assente  ", "  not readable or not there  ") : same_ ? TR("  INVARIATO  ", "  UNCHANGED  ") : TR("  DIVERSO    ", "  DIFFERENT  ")); if (is) { addx(c); add("  "); } addw(factory[i]); add("\r\n");
        if (!same_) bad++; else if (is) ++*seen;
    }
    return bad;
}
static int hexval(u8 c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
/* installati.txt has one line per file: checksum, blank, name. 1 = that name is in the list with this checksum, 2 = with another one, 0 = not there */
static int listed(const u8 *t, u32 n, const WCHAR *name, u32 crc) {
    u32 i = 0;
    while (i + 9 < n) {
        u32 v = 0, k; int bad = 0; for (k = 0; k < 8; k++) { int h = hexval(t[i + k]); if (h < 0) bad = 1; v = v << 4 | (u32)(h & 15); }
        if (!bad && t[i + 8] == ' ') { for (k = 0; name[k] && i + 9 + k < n && t[i + 9 + k] == (u8)name[k]; k++) { } if (!name[k] && i + 9 + k < n && t[i + 9 + k] == '\r') return v == crc ? 1 : 2; }
        while (i < n && t[i] != '\n') i++;
        i++;
    }
    return 0;
}
/* is the folder ours? The first versions had no list: then the button in it has to be our button */
static int our_folder(void) {
    static const WCHAR sign[] = CLASS; u32 n = 0, i; u8 *d; int r = 0;
    if (!there(HOME) || there(LIST)) return 1;
    d = load(HOME L"\\aa_button.exe", &n); if (!d) return 0;
    for (i = 0; !r && i + sizeof sign <= n; i++) { u32 k; for (k = 0; k < sizeof sign && d[i + k] == ((const u8 *)sign)[k]; k++) { } r = k == sizeof sign; }
    VirtualFree(d, 0, MEM_RELEASE); return r;
}
/* the name of a file in our folder that we did not write like that, or NULL */
static const WCHAR *foreign(void) {
    WCHAR p[MAX_PATH]; u32 n = 0, c, z; u8 *l = load(LIST, &n); int i; const WCHAR *r = NULL;
    for (i = 0; l && !r && i < FILES; i++) { join(p, HOME L"\\", files[i]); if (there(p) && (!sum(p, &c, &z) || listed(l, n, files[i], c) != 1)) r = files[i]; }
    if (l) VirtualFree(l, 0, MEM_RELEASE);
    return r;
}
static int write_list(void) {
    static char t[600]; WCHAR p[MAX_PATH]; u32 n = 0, c, z; int i, k;
    for (i = 0; i < FILES; i++) { join(p, HOME L"\\", files[i]); if (!sum(p, &c, &z)) return 0; for (k = 28; k >= 0; k -= 4) t[n++] = "0123456789abcdef"[c >> k & 15]; t[n++] = ' '; for (k = 0; files[i][k]; k++) t[n++] = (char)files[i][k]; t[n++] = '\r'; t[n++] = '\n'; }
    return save(LIST, t, n);
}
/* a line of text on the screen while files are read */
static const WCHAR *busy_text; static HWND busy_w;
static i32 busy_proc(HWND h, u32 m, u32 wp, i32 lp) {
    if (m == WM_PAINT) { PAINTSTRUCT ps; RECT r = {0, 0, 560, 90}; HANDLE dc = BeginPaint(h, &ps), b = CreateSolidBrush(RGB(28, 92, 160)); FillRect(dc, &r, b); DeleteObject(b); SetTextColor(dc, RGB(255, 255, 255)); SetBkMode(dc, TRANSPARENT); DrawTextW(dc, busy_text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); EndPaint(h, &ps); return 0; }
    return DefWindowProcW(h, m, wp, lp);
}
static void busy(const WCHAR *t) {
    static WNDCLASSW wc; if (busy_w) { DestroyWindow(busy_w); busy_w = NULL; } if (!t) return;
    busy_text = t; if (!wc.lpszClassName) { wc.lpfnWndProc = busy_proc; wc.lpszClassName = L"StarterAABusy"; RegisterClassW(&wc); }
    busy_w = CreateWindowExW(WS_EX_TOPMOST, L"StarterAABusy", L"", WS_POPUP | WS_VISIBLE, 120, 195, 560, 90, NULL, NULL, NULL, NULL); if (busy_w) UpdateWindow(busy_w);
}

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
    if (f == 2) { ask(TR(L"Avvio automatico non possibile: " BOOT L" esiste gia' e non e' nostro. Non lo tocco.", L"No automatic start: " BOOT L" is already there and is not ours. I leave it alone."), MB_OK); return; }
    if (ask(TR(L"Mostrare il pulsante AA da solo all'accensione?\nScrive un solo file: " BOOT L"\nPer toglierlo: aa_rimuovi.exe dalla chiavetta.", L"Show the AA button by itself at power on?\nWrites one file: " BOOT L"\nTo undo it: aa_remove.exe from the stick."), MB_YESNO) != 6) { if (!boot_off()) ask(TR(L"L'avvio automatico non si cancella, ma ora non fa piu' niente.", L"The automatic start cannot be deleted, but it does nothing any more."), MB_OK); return; }
    if (f == 1 && !DeleteFileW(BOOT)) { ask(TR(L"Il vecchio avvio automatico non si lascia sostituire: resta com'era.", L"The old automatic start cannot be replaced: it stays as it was."), MB_OK); return; }
    if (!copy(a, BOOT)) { boot_off(); ask(TR(L"Quella memoria non si lascia scrivere: niente avvio automatico. Il resto funziona.", L"That memory cannot be written: no automatic start. The rest works."), MB_OK); return; }
    if (!save(ALLOWED, "1", 1)) { boot_off(); ask(TR(L"Avvio automatico non riuscito, l'ho tolto.", L"The automatic start did not work out. I removed it."), MB_OK); return; }
    DeleteFileW(TRIES);
}
/* Started at power on. Five starts in a row that did not last: something is wrong, stay away until somebody installs it again */
static int boot_try(void) { u32 n = 0; u8 *d = load(TRIES, &n), t = 1; if (d) { t = (u8)(d[0] + 1); VirtualFree(d, 0, MEM_RELEASE); } return t <= TRUST && save(TRIES, &t, 1); }

/* takes away what we wrote, and nothing else. Returns the number of our files that are still there */
static int take_away(void) {
    static const WCHAR *const notes[] = {L"aa_report.txt", L"aa_button.pos", L"avvio.on", L"avvio.cnt", L"installati.txt"}; WCHAR p[MAX_PATH]; int i, left = 0, b = boot_file();
    add(TR("\r\nTolti:\r\n", "\r\nRemoved:\r\n"));
    if (b == 1) { boot_off(); if (there(BOOT)) left++; else { add("  "); addw(BOOT); add("\r\n"); } } else if (b == 2) add(TR("  (iTaskMgr.exe non e' nostro: lasciato dov'e')\r\n", "  (iTaskMgr.exe is not ours: left alone)\r\n"));
    for (i = 0; i < FILES; i++) { join(p, HOME L"\\", files[i]); if (!there(p)) continue; DeleteFileW(p); if (there(p)) { left++; add(TR("  NON TOLTO ", "  NOT REMOVED ")); } else add("  "); addw(p); add("\r\n"); }
    if (!left) for (i = 0; i < 5; i++) { join(p, HOME L"\\", notes[i]); if (there(p)) DeleteFileW(p); }
    RemoveDirectoryW(HOME); return left;
}
static void uninstall(int sure) {
    int left, bad, seen, rest; WCHAR m[MAX_PATH];
    if (!there(HOME) && boot_file() != 1) { ask(TR(L"Android Auto non e' installato: non c'e' niente da rimuovere.", L"Android Auto is not installed: there is nothing to remove."), MB_OK); return; }
    if (!our_folder()) { ask(TR(L"La cartella " HOME L" non e' stata fatta da questo programma. Non la tocco.", L"The folder " HOME L" was not made by this program. I leave it alone."), MB_OK); return; }
    if (!sure && ask(TR(L"Rimuovo Android Auto e l'avvio automatico dall'autoradio?\nI file Renault non vengono toccati.", L"Remove Android Auto and its automatic start from the unit?\nRenault's files are not touched."), MB_YESNO) != 6) return;
    if (FindWindowW(L"StarterAA", NULL)) { ask(TR(L"Android Auto e' aperto: chiudilo e riprova.", L"Android Auto is open: close it and try again."), MB_OK); return; }
    if (!close_old()) { ask(TR(L"Il pulsante non si chiude. Spegni e riaccendi l'autoradio, poi riprova.", L"The button does not close. Switch the unit off and on, then try again."), MB_OK); return; }
    note_n = 0; add(TR("aa_rimuovi\r\n", "aa_remove\r\n")); busy(TR(L"Controllo i file Renault, aspetta...", L"Checking Renault's files, please wait...")); factory_before(); busy(TR(L"Rimuovo...", L"Removing..."));
    left = take_away(); busy(TR(L"Ricontrollo i file Renault, aspetta...", L"Checking Renault's files again, please wait...")); bad = factory_after(&seen); rest = there(HOME); busy(NULL);
    if (rest && !left) add(TR("\r\nNella cartella ci sono altri file, non nostri: lasciati li'.\r\n", "\r\nThere are other files in the folder, not ours: left there.\r\n"));
    note_save();
    if (bad) join(m, TR(L"ATTENZIONE: un file Renault risulta diverso da prima. Guarda aa_controllo.txt e non spegnere.", L"WARNING: a file of Renault is not what it was before. Look at aa_check.txt and do not switch off."), L"");
    else if (left) join(m, TR(L"Qualche file nostro non si cancella. Spegni e riaccendi l'autoradio, poi riprova.", L"Some of our files cannot be deleted. Switch the unit off and on, then try again."), L"");
    else join(m, rest ? TR(L"Rimosso. Nella cartella restano file non nostri, li ho lasciati.", L"Removed. There are files in the folder that are not ours, I left them.") : TR(L"Rimosso tutto.", L"Everything removed."), seen ? TR(L"\nFile Renault controllati: invariati.\nOra spegni e riaccendi l'autoradio.", L"\nRenault's files were checked: unchanged.\nNow switch the unit off and on.") : TR(L"\nNon ho potuto leggere i file Renault per confrontarli.\nOra spegni e riaccendi l'autoradio.", L"\nI could not read Renault's files to compare them.\nNow switch the unit off and on."));
    ask(m, MB_OK);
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
    WCHAR a[MAX_PATH], b[MAX_PATH]; ULARGE fr, to, al; int i, bad, seen, here = there(HOME L"\\aa_run.exe") || there(HOME L"\\aa_button.exe");
    if (!there(DISK L"\\NNG")) { ask(TR(L"Non trovo " DISK L"\\NNG: non e' la memoria che conosco. Non ho scritto niente.", L"I cannot find " DISK L"\\NNG: this is not the memory that I know. Nothing was written."), MB_OK); return; }
    for (i = 0; i < FILES; i++) { join(a, dir, files[i]); if (!there(a)) { join(b, TR(L"Manca sulla chiavetta: ", L"Missing on the stick: "), files[i]); ask(b, MB_OK); return; } }
    if (!our_folder()) { ask(TR(L"La cartella " HOME L" esiste gia' e non e' nostra. Non scrivo niente.", L"The folder " HOME L" is already there and is not ours. Nothing was written."), MB_OK); return; }
    if (here) {
        const WCHAR *x; int r = ask(TR(L"Android Auto e' gia' nell'autoradio.\nSi' = aggiorna   No = rimuovi", L"Android Auto is already in the unit.\nYes = update   No = remove"), 3);                /* 3: yes, no, cancel */
        if (r != 6 && r != 7) return;
        if (r == 7) { if (ask(TR(L"Lo rimuovo davvero?", L"Really remove it?"), MB_YESNO) == 6) uninstall(1); return; }
        if ((x = foreign()) != NULL) { join(b, TR(L"Questo file e' stato cambiato dopo l'installazione. Lo sostituisco?\n", L"This file was changed after it was installed. Replace it?\n"), x); if (ask(b, MB_YESNO) != 6) return; }
        if (FindWindowW(L"StarterAA", NULL)) { ask(TR(L"Android Auto e' aperto: chiudilo e riprova.", L"Android Auto is open: close it and try again."), MB_OK); return; }
        if (!close_old()) { ask(TR(L"Il pulsante non si chiude. Spegni e riaccendi l'autoradio, poi riprova.", L"The button does not close. Switch the unit off and on, then try again."), MB_OK); return; }
    } else if (ask(TR(L"Copio Android Auto nella memoria dell'autoradio?\n" HOME, L"Copy Android Auto into the memory of the unit?\n" HOME), MB_YESNO) != 6) return;
    memset(&fr, 0, sizeof fr); if (!GetDiskFreeSpaceExW(DISK, &fr, &to, &al) || (!fr.hi && fr.lo < 8u << 20)) { ask(TR(L"Poco spazio sulla memoria 4 (servono 8 MB). Non ho scritto niente.", L"Not enough room in memory 4 (8 MB needed). Nothing was written."), MB_OK); return; }
    note_n = 0; add(TR("Installazione di Android Auto\r\n", "Installing Android Auto\r\n")); busy(TR(L"Controllo i file Renault, aspetta...", L"Checking Renault's files, please wait...")); factory_before(); busy(TR(L"Copio...", L"Copying..."));
    CreateDirectoryW(HOME, NULL); add(TR("\r\nScritti:\r\n", "\r\nWritten:\r\n"));
    for (i = 0; i < FILES; i++) {
        join(a, dir, files[i]); join(b, HOME L"\\", files[i]);
        if (here && there(b)) DeleteFileW(b);                                    /* ours, see above. A file that is still there makes copy fail */
        if (!copy(a, b)) { int had = there(b); busy(NULL); join(a, had ? TR(L"Esiste gia' e non lo sovrascrivo: ", L"Already there, and I do not overwrite it: ") : TR(L"Copia non riuscita: ", L"Copying failed: "), files[i]); ask(a, MB_OK); if (!here && !had) take_away(); return; }
        add("  "); addw(b); add("\r\n");
    }
    write_list(); busy(NULL); boot_on(); if (boot_file() == 1) { add("  "); addw(BOOT); add("\r\n"); }
    busy(TR(L"Ricontrollo i file Renault, aspetta...", L"Checking Renault's files again, please wait...")); bad = factory_after(&seen); busy(NULL); note_save();
    if (bad) { ask(TR(L"ATTENZIONE: un file Renault risulta diverso da prima. Guarda aa_controllo.txt sulla chiavetta e non spegnere.", L"WARNING: a file of Renault is not what it was before. Look at aa_check.txt on the stick and do not switch off."), MB_OK); return; }
    if (!start(HOME L"\\aa_button.exe")) { ask(TR(L"Copiato, ma il pulsante non parte.", L"Copied, but the button does not start."), MB_OK); return; }
    ask(seen ? TR(L"Fatto. File Renault controllati: invariati.\nTogli la chiavetta e premi il pulsante AA.", L"Done. Renault's files were checked: unchanged.\nRemove the stick and tap the AA button.") : TR(L"Fatto. Non ho potuto leggere i file Renault per confrontarli.\nTogli la chiavetta e premi il pulsante AA.", L"Done. I could not read Renault's files to compare them.\nRemove the stick and tap the AA button."), MB_OK);
}

static void text(HANDLE dc, const WCHAR *s, int y, int h, int size, u32 rgb) {
    LOGFONTW f; HANDLE n, old; RECT r = {0, y, SIZE, y + h}; memset(&f, 0, sizeof f); f.lfHeight = -size; f.lfWeight = 700; f.lfCharSet = 1;
    n = CreateFontIndirectW(&f); old = SelectObject(dc, n); SetTextColor(dc, rgb); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(dc, old); DeleteObject(n);
}
static void fill(HANDLE dc, int m, u32 rgb) { RECT r = {m, m, SIZE - m, SIZE - m}; HANDLE b = CreateSolidBrush(rgb); FillRect(dc, &r, b); DeleteObject(b); }
/* the car, white on the given colour. Grey while Android Auto starts */
static int picture(HANDLE dc, u32 rgb) {
    static HANDLE mdc; static u32 *bits; int i;
    if (!mdc) {
        i32 bi[10]; HANDLE b, d = CreateCompatibleDC(dc); memset(bi, 0, sizeof bi); bi[0] = 40; bi[1] = SIZE; bi[2] = -SIZE; bi[3] = 32 << 16 | 1;
        if (!d) return 0;
        b = CreateDIBSection(d, bi, 0, (void **)&bits, NULL, 0); if (!b || !bits) { bits = NULL; return 0; }
        SelectObject(d, b); mdc = d;
    }
    for (i = 0; i < SIZE * SIZE; i++) {
        u32 a = i & 1 ? icon[i >> 1] & 15 : icon[i >> 1] >> 4, r = rgb & 255, g = rgb >> 8 & 255, b = rgb >> 16 & 255;
        bits[i] = (r + (255 - r) * a / 15) << 16 | (g + (255 - g) * a / 15) << 8 | (b + (255 - b) * a / 15);
    }
    return BitBlt(dc, 2, 2, SIZE - 4, SIZE - 4, mdc, 2, 2, SRCCOPY);
}
static void go(void) {
    WCHAR p[MAX_PATH]; if (FindWindowW(L"StarterAA", NULL)) return;
    join(p, dir, L"aa_run.exe"); t_start = GetTickCount() | 1; InvalidateRect(wnd, NULL, FALSE); UpdateWindow(wnd);
    if (!start(p)) { t_start = 0; ask(TR(L"aa_run.exe non parte.", L"aa_run.exe does not start."), MB_OK); InvalidateRect(wnd, NULL, FALSE); }
}
static i32 proc(HWND h, u32 m, u32 wp, i32 lp) {
    int x = (i16)lp, y = lp >> 16;
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_CLOSE) { over = 1; return 0; }
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; HANDLE dc = BeginPaint(h, &ps); fill(dc, 0, RGB(235, 238, 242));
        if (closing || !picture(dc, t_start ? RGB(90, 96, 106) : RGB(28, 92, 160))) fill(dc, 2, closing ? RGB(170, 40, 30) : RGB(28, 92, 160));
        if (closing) { text(dc, L"X", 6, 42, 34, RGB(255, 255, 255)); text(dc, TR(L"chiudi", L"close"), 46, 22, 15, RGB(215, 222, 232)); }
        EndPaint(h, &ps); return 0;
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
    if (!same(dir, HOME L"\\")) { if (same(p + last + 1, L"aa_rimuovi.exe") || same(p + last + 1, L"aa_remove.exe")) uninstall(0); else if (!same(p + last + 1, L"ULC2_recovery.exe") || !by_itself()) install(); TerminateProcess(CE_CURPROC, 0); }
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
