/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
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
/* the messages we use. Everything else is refused here */
#define UNIT_SOURCE 100                         /* 0 radio, 1 AUX, 2 USB, 3 iPod, 4 DAB, 5 Bluetooth */
#define UNIT_VOICE 105                          /* 1: spoken directions start, 0: they end */
#define UNIT_ASSISTANT 205                      /* 1: the voice assistant of the phone starts: the source goes silent and the microphone goes on, without a call. 0: it ends */
#define UNIT_MEDIA_MUTE 139                     /* 1: media is silent (the unit does this when a USB player or an iPod pauses), 0: media can be heard */
static int unit_known(void) {
    static const WCHAR want[] = L"9.1.3.0210"; WCHAR v[16]; DWORD t = 0, l = sizeof v - 2; HKEY k; i32 e; int i;
    memset(v, 0, sizeof v);
    if (RegOpenKeyExW((HKEY)0x80000002u, L"LGE\\SystemInfo", 0, 0, &k)) return 0;
    e = RegQueryValueExW(k, L"VerMgrMcm", NULL, &t, v, &l); RegCloseKey(k);
    for (i = 0; !e && t == 1 && i < 11; i++) if (v[i] != want[i]) e = 1;
    return !e && t == 1;
}
/* 1: a call or the unit's own assistant is on, or we cannot tell. Then nobody may touch the microphone. The menu notes it in the registry; no such note: there was none yet */
static int unit_talks(void) {
    HKEY k; DWORD v = 0, t = 0, n = 4; i32 e = RegOpenKeyExW((HKEY)0x80000002u, L"LGE\\SystemStatus\\BTCall", 0, 0, &k);
    if (e) return e != 2;                                                       /* 2: not found */
    e = RegQueryValueExW(k, L"CallState", NULL, &t, &v, &n); RegCloseKey(k);
    return e ? e != 2 : t != 4 || v != 0;
}
static int unit_tell(int what, int n) {
    HWND w = FindWindowW(L"MGRMCM", NULL);
    if (!w || n < 0 || n > (what == UNIT_SOURCE ? 5 : 1) || (what != UNIT_SOURCE && what != UNIT_VOICE && what != UNIT_MEDIA_MUTE && what != UNIT_ASSISTANT)) return 0;
    if (!unit_known()) return 0;
    return PostMessageW(w, 0x8064, (u32)what << 16 | 21u << 8 | 4, n);           /* 21 = AppMain, the menu */
}
/* The menu (AppMain) keeps its own idea of the source, and the keys on the steering wheel go by that. Change the source behind its back and the wheel stops working: the source
 * key goes to "the one after the radio", which is on already, and next/previous look for a radio station. So the menu has to make the change. This is the message it gets
 * when the source key is pressed: command 117 (a key), from 3 (MicomManager), key 3 (source). No other key is ever sent from here */
static int unit_source_key(void) { HWND w = FindWindowW(L"AppMain", NULL); return w && unit_known() && PostMessageW(w, 0x8064, 117u << 16 | 3u << 8, 3); }
#endif
