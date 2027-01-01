/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aa_tls.h: TLS 1.2 over blocks of bytes in memory, the way Android Auto wants it. The library behind it is Mbed TLS (aa/tls, Apache License 2.0) */
#ifndef AA_TLS_H
#define AA_TLS_H
typedef struct AaTls AaTls;
/* cert, key: PEM text WITH its final zero, the length counts it. seed: anything that is different each time. out: called with bytes for the phone. *err: Mbed TLS error */
AaTls *aa_tls_open(const char *cert, unsigned certlen, const char *key, unsigned keylen, const void *seed, unsigned seedlen, int *err);
void aa_tls_close(AaTls *);
/* in: bytes from the phone (or none). out/outlen: bytes for the phone. Returns 1 = done, 0 = more needed, < 0 error */
int aa_tls_handshake(AaTls *, const unsigned char *in, unsigned inlen, const unsigned char **out, unsigned *outlen);
int aa_tls_encrypt(AaTls *, const unsigned char *in, unsigned inlen, const unsigned char **out, unsigned *outlen);      /* inlen up to 16384 */
int aa_tls_decrypt(AaTls *, const unsigned char *in, unsigned inlen, unsigned char *out, unsigned cap);          /* returns the number of bytes */
const char *aa_tls_suite(AaTls *);
/* Now and then a block does not pass its check on the MediaNav, although nothing is missing. It is then calculated again: aa_tls_second_ok counts those that were
 * right the second time. While aa_tls_lenient is set, one that stays wrong is used as it is and counted in aa_tls_damaged: only for sound and pictures, where a wrong
 * bit is a flaw and not a danger. It means that somebody on the cable could change them */
#include "tls/include/aa_repair.h"      /* ... or repaired, when the changed bits can be found (aa_tls_mended) */
#endif
