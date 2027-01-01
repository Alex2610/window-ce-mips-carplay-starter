/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026-2027 Alex2610. Part of Android Auto for MediaNav, see LICENSES.md. No warranty */
/* aa_gcm.c: whole blocks of AES-GCM, faster than the general code of Mbed TLS (part of this project, not of Mbed TLS). Music and pictures are some 400 KB per second, and the
 * processor has little to spare. The hash takes a byte at a time (4 KB of table for every key) and the counter mode reuses what does not change between two blocks.
 * Table lookups depend on the key and the data, as in the table based AES of Mbed TLS: fine for a cable in your own car, not for a server that others share */
#include "common.h"
#include "mbedtls/gcm.h"
#include "mbedtls/aes.h"
typedef struct __attribute__((packed)) { uint32_t v; } Any;
#define GET(p) (((const Any *) (p))->v)
#define PUT(p, x) (((Any *) (p))->v = (x))
#define SWAP(x) ((x) << 24 | ((x) & 0xff00) << 8 | ((x) >> 8 & 0xff00) | (x) >> 24)
static uint32_t T[4][256], R[256]; static unsigned char S[256]; static int made;
static unsigned rot(unsigned x, int n) { return (x << n | x >> (8 - n)) & 255; }
static void make(const uint64_t *last4)
{
    unsigned p = 1, q = 1, i;
    do {                                                                        /* p runs through all numbers but 0, q is its inverse */
        p = (p ^ p << 1 ^ (p & 128 ? 0x11b : 0)) & 255;
        q ^= q << 1; q ^= q << 2; q ^= q << 4; q &= 255; if (q & 128) q ^= 9;
        S[p] = (unsigned char) (q ^ rot(q, 1) ^ rot(q, 2) ^ rot(q, 3) ^ rot(q, 4) ^ 0x63);
    } while (p != 1);
    S[0] = 0x63;
    for (i = 0; i < 256; i++) {
        uint32_t s = S[i], d = (s << 1 ^ (s & 128 ? 0x11b : 0)) & 255, t = d | s << 8 | s << 16 | (d ^ s) << 24; uint64_t h = last4[i & 15] << 48;
        T[0][i] = t; T[1][i] = t << 8 | t >> 24; T[2][i] = t << 16 | t >> 16; T[3][i] = t << 24 | t >> 8;
        h = h >> 4 ^ last4[i >> 4] << 48; R[i] = (uint32_t) (h >> 32);
    }
    made = 1;
}
void aa_gcm_table(mbedtls_gcm_context *g, const uint64_t *last4)
{
    int b;
    if (!made) make(last4);
    for (b = 0; b < 256; b++) {
        uint64_t l = g->HL[b & 15], h = g->HH[b & 15]; unsigned r = (unsigned) l & 15;
        l = h << 60 | l >> 4; h = h >> 4 ^ last4[r] << 48; h ^= g->HH[b >> 4]; l ^= g->HL[b >> 4];
        g->aa[b][0] = (uint32_t) (h >> 32); g->aa[b][1] = (uint32_t) h; g->aa[b][2] = (uint32_t) (l >> 32); g->aa[b][3] = (uint32_t) l;
    }
}
#define ONE(o, a, b, c, d, k) o = T[0][(a) & 255] ^ T[1][(b) >> 8 & 255] ^ T[2][(c) >> 16 & 255] ^ T[3][(d) >> 24] ^ (k)
#define STEP(x) { const uint32_t *m = M[(x) & 255]; uint32_t e = R[z3 & 255]; \
        z3 = (z3 >> 8 | z2 << 24) ^ m[3]; z2 = (z2 >> 8 | z1 << 24) ^ m[2]; z1 = (z1 >> 8 | z0 << 24) ^ m[1]; z0 = z0 >> 8 ^ e ^ m[0]; }
#define WORD(w) STEP(w) STEP((w) >> 8) STEP((w) >> 16) STEP((w) >> 24)
void aa_gcm_blocks(mbedtls_gcm_context *g, size_t blocks, const unsigned char *in, unsigned char *out)
{
    const mbedtls_aes_context *aes = g->cipher_ctx.cipher_ctx; const uint32_t *rk = aes->rk, (*M)[4] = (const uint32_t (*)[4]) g->aa; int nr = aes->nr, dec = g->mode == MBEDTLS_GCM_DECRYPT;
    uint32_t n = SWAP(GET(g->y + 12)), x0 = GET(g->y) ^ rk[0], x1 = GET(g->y + 4) ^ rk[1], x2 = GET(g->y + 8) ^ rk[2], x3;
    uint32_t h0 = SWAP(GET(g->buf)), h1 = SWAP(GET(g->buf + 4)), h2 = SWAP(GET(g->buf + 8)), h3 = SWAP(GET(g->buf + 12));
    uint32_t f = 0, y1 = 0, y2 = 0, y3 = 0, c0 = 0, c1 = 0, c2 = 0, c3 = 0; int fresh = 1;
    for (; blocks; blocks--, in += 16, out += 16) {
        uint32_t a, b, c, d, p, q, r, s; const uint32_t *k = rk + 12; int i;
        n++; x3 = SWAP(n) ^ rk[3];
        if (fresh || !(n & 255)) {                                              /* only the last byte of the counter changes for the next 255 blocks */
            fresh = 0; f = T[0][x0 & 255] ^ T[1][x1 >> 8 & 255] ^ T[2][x2 >> 16 & 255] ^ rk[4];
            ONE(y1, x1, x2, x3, x0, rk[5]); ONE(y2, x2, x3, x0, x1, rk[6]); ONE(y3, x3, x0, x1, x2, rk[7]);
            c0 = T[1][y1 >> 8 & 255] ^ T[2][y2 >> 16 & 255] ^ T[3][y3 >> 24] ^ rk[8];
            c1 = T[0][y1 & 255] ^ T[1][y2 >> 8 & 255] ^ T[2][y3 >> 16 & 255] ^ rk[9];
            c2 = T[0][y2 & 255] ^ T[1][y3 >> 8 & 255] ^ T[3][y1 >> 24] ^ rk[10];
            c3 = T[0][y3 & 255] ^ T[2][y1 >> 16 & 255] ^ T[3][y2 >> 24] ^ rk[11];
        }
        p = f ^ T[3][x3 >> 24];
        a = c0 ^ T[0][p & 255]; b = c1 ^ T[3][p >> 24]; c = c2 ^ T[2][p >> 16 & 255]; d = c3 ^ T[1][p >> 8 & 255];
        for (i = nr - 3; ; ) {
            ONE(p, a, b, c, d, k[0]); ONE(q, b, c, d, a, k[1]); ONE(r, c, d, a, b, k[2]); ONE(s, d, a, b, c, k[3]); k += 4;
            if (!--i) break;
            ONE(a, p, q, r, s, k[0]); ONE(b, q, r, s, p, k[1]); ONE(c, r, s, p, q, k[2]); ONE(d, s, p, q, r, k[3]); k += 4;
            --i;
        }
        a = (S[p & 255] | S[q >> 8 & 255] << 8 | S[r >> 16 & 255] << 16 | (uint32_t) S[s >> 24] << 24) ^ k[0]; b = (S[q & 255] | S[r >> 8 & 255] << 8 | S[s >> 16 & 255] << 16 | (uint32_t) S[p >> 24] << 24) ^ k[1];
        c = (S[r & 255] | S[s >> 8 & 255] << 8 | S[p >> 16 & 255] << 16 | (uint32_t) S[q >> 24] << 24) ^ k[2]; d = (S[s & 255] | S[p >> 8 & 255] << 8 | S[q >> 16 & 255] << 16 | (uint32_t) S[r >> 24] << 24) ^ k[3];
        p = GET(in); q = GET(in + 4); r = GET(in + 8); s = GET(in + 12);
        a ^= p; b ^= q; c ^= r; d ^= s; PUT(out, a); PUT(out + 4, b); PUT(out + 8, c); PUT(out + 12, d);
        if (!dec) { p = a; q = b; r = c; s = d; }                                /* the hash is always over what travels */
        h0 ^= SWAP(p); h1 ^= SWAP(q); h2 ^= SWAP(r); h3 ^= SWAP(s);
        { uint32_t z0 = 0, z1 = 0, z2 = 0, z3 = 0, w[4]; int j = 3; w[0] = h0; w[1] = h1; w[2] = h2; w[3] = h3; do { uint32_t x = w[j]; WORD(x) } while (--j >= 0); h0 = z0; h1 = z1; h2 = z2; h3 = z3; }
    }
    PUT(g->y + 12, SWAP(n)); PUT(g->buf, SWAP(h0)); PUT(g->buf + 4, SWAP(h1)); PUT(g->buf + 8, SWAP(h2)); PUT(g->buf + 12, SWAP(h3));
}
