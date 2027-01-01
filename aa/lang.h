/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* lang.h: the texts exist twice. Italian unless AA_ENGLISH is defined:  XFLAGS="-DAA_ENGLISH" ./build.sh ... */
#ifndef AA_LANG_H
#define AA_LANG_H
#ifdef AA_ENGLISH
#define TR(it, en) en
#else
#define TR(it, en) it
#endif
#endif
