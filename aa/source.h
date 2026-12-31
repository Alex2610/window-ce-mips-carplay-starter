/* source.h: which source the unit plays, and how to ask for another. For aa_run and aa_sound */
#ifndef AA_SOURCE_H
#define AA_SOURCE_H
/* ---------------------------------------------------------------- the unit's sound source
 * The speakers only play what the chosen source delivers. "Bluetooth" is sound from Windows CE (the unit's Blue.exe plays with waveOut on WAVE_MAPPER, like on_audio here), so
 * with that source ours is heard too. The unit's programs tell each other such things with one window message: number of the command << 16 | who sends << 8 | size of the value,
 * and the value. MicomManager.exe of software 9.1.3 (window MGRMCM) takes command 100 as "play source n" and notes n in the registry. The unit's programs use the same
 * kind of message among themselves. Another version may understand something else by it, so the version that MicomManager notes in the registry has to be 9.1.3.0210 */
static int source_now(void) {
    HKEY k; DWORD v = 0, t = 0, n = 4; int r = -1;
    if (RegOpenKeyExW((HKEY)0x80000002u, L"LGE\\SystemInfo", 0, 0, &k)) return -1;
    if (!RegQueryValueExW(k, L"CURRENT_AUD_SRC", NULL, &t, &v, &n) && t == 4 && n == 4 && v <= 8) r = (int)v;
    RegCloseKey(k); return r;
}
static int source_ask(int n) {
    static const WCHAR want[] = L"9.1.3.0210"; WCHAR v[16]; DWORD t = 0, l = sizeof v - 2; HKEY k; i32 e; int i;
    HWND w = FindWindowW(L"MGRMCM", NULL);
    if (!w || n < 0 || n > 5) return 0;
    memset(v, 0, sizeof v);
    if (RegOpenKeyExW((HKEY)0x80000002u, L"LGE\\SystemInfo", 0, 0, &k)) return 0;
    e = RegQueryValueExW(k, L"VerMgrMcm", NULL, &t, v, &l); RegCloseKey(k);
    for (i = 0; !e && t == 1 && i < 11; i++) if (v[i] != want[i]) e = 1;
    if (e || t != 1) return 0;
    return PostMessageW(w, 0x8064, 100u << 16 | 21u << 8 | 4, n);                /* 21 = AppMain, the menu */
}
#endif
