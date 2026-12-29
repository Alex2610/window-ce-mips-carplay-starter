/* Full range YCbCr with the BT.601 matrix, that is what a CarPlay dongle sends. Ordinary videos are limited range: they look a little pale with this. */
#include "yuv565.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
static u16 r5[768], g6[768], b5[768];              /* value + 256 -> clipped and moved to its place in RGB 5:6:5 */
static short rv[256], gu[256], gv[256], bu[256];
static int cl(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
void y2r_init(void) {
    int i;
    for (i = 0; i < 768; i++) { int v = cl(i - 256); r5[i] = (u16)((v >> 3) << 11); g6[i] = (u16)((v >> 2) << 5); b5[i] = (u16)(v >> 3); }
    for (i = 0; i < 256; i++) { int c = i - 128; rv[i] = (short)((91881 * c + 32768) >> 16); bu[i] = (short)((116130 * c + 32768) >> 16); gu[i] = (short)((-22554 * c) >> 16); gv[i] = (short)((-46802 * c + 32768) >> 16); }
}
void y2r_block(const H264Pic *p, int bx, int by, void *dst, int ds) {
    const u8 *y0 = p->y + by * 16 * p->stride + bx * 16, *u = p->u + by * 8 * p->cstride + bx * 8, *v = p->v + by * 8 * p->cstride + bx * 8;
    u8 *d = (u8 *)dst + by * 16 * ds + bx * 32; int i, j;
    for (j = 0; j < 8; j++) {
        const u8 *y1 = y0 + p->stride; u32 *o = (u32 *)d, *q = (u32 *)(d + ds);
        for (i = 0; i < 8; i++) {
            int cu = u[i], cv = v[i]; const u16 *r = r5 + 256 + rv[cv], *g = g6 + 256 + gu[cu] + gv[cv], *b = b5 + 256 + bu[cu]; u32 a, c;
            a = y0[2 * i]; c = y0[2 * i + 1]; o[i] = (u32)(r[a] | g[a] | b[a]) | (u32)(r[c] | g[c] | b[c]) << 16;
            a = y1[2 * i]; c = y1[2 * i + 1]; q[i] = (u32)(r[a] | g[a] | b[a]) | (u32)(r[c] | g[c] | b[c]) << 16;
        }
        y0 += 2 * p->stride; u += p->cstride; v += p->cstride; d += 2 * ds;
    }
}
/* The same for what h264_colour says. Ordinary videos have a limited range (16 to 235): the brightness is stretched inside the clipping tables, so the
 * colour differences are made smaller here by the same factor. Screens recorded by a Samsung S25 are limited range BT.709 */
void y2r_init_colour(int c) {
    static const int f[2][4] = {{89831, 113538, -22050, -45757}, {100906, 118896, -12001, -29994}}; const int *k = f[c & H264_709 ? 1 : 0]; int i;
    if (c & H264_FULL) { y2r_init(); return; }
    for (i = 0; i < 768; i++) { int v = cl((76309 * (i - 256 - 16) + 32768) >> 16); r5[i] = (u16)((v >> 3) << 11); g6[i] = (u16)((v >> 2) << 5); b5[i] = (u16)(v >> 3); }
    for (i = 0; i < 256; i++) { int d = i - 128; rv[i] = (short)((k[0] * d + 32768) >> 16); bu[i] = (short)((k[1] * d + 32768) >> 16); gu[i] = (short)((k[2] * d) >> 16); gv[i] = (short)((k[3] * d + 32768) >> 16); }
}
