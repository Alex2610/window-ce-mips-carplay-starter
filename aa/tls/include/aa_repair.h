/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* the last record that did not pass its check: len bytes, wrong from byte at on (-1: not found), x = the changed bits; h and d allow a longer search on a PC */
#ifndef AA_REPAIR_H
#define AA_REPAIR_H
typedef struct { unsigned count, len; int at; unsigned x[4], h[4], d[4]; } AaRepair;
extern AaRepair aa_tls_repair; extern unsigned aa_tls_second_ok, aa_tls_damaged, aa_tls_mended; extern int aa_tls_lenient;
#endif
