/* Home+ native: an icon's tile, worked out from its pixels: its logo cut out of its background, the tile's
 * colour and the logo's size on it, and the cover made from it (tiles.c says how they look). This is the
 * heavy part, so a network worker does it as the icon arrives (net_prepare); it touches neither the GPU nor
 * the launcher's state, and the main thread only uploads what it made (icon_apply). */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "home.h"

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static inline unsigned short pick(unsigned short a, unsigned short b, int most)
{
    return most ? (a > b ? a : b) : (a < b ? a : b);
}

/* Repeating the edge can't change a minimum or maximum. Only handle boundaries
 * at the ends of a row, and select the five input rows once per output row. */
static inline unsigned short pick5(unsigned short a, unsigned short b, unsigned short c,
                                   unsigned short d, unsigned short e, int most)
{
    return pick(pick(pick(a, b, most), pick(d, e, most), most), c, most);
}

static inline void spread(const unsigned short *v, unsigned short *tmp, unsigned short *out, int w, int h, int most)
{
    for (int y = 0; y < h; y++) {
        const unsigned short *row = v + y * w;
        unsigned short *dst = tmp + y * w;
        for (int x = 0; x < w; x++) {
            if (x >= 2 && x < w - 2)
                dst[x] = pick5(row[x-2], row[x-1], row[x], row[x+1], row[x+2], most);
            else
                dst[x] = pick5(row[clampi(x-2, 0, w-1)], row[clampi(x-1, 0, w-1)], row[x],
                               row[clampi(x+1, 0, w-1)], row[clampi(x+2, 0, w-1)], most);
        }
    }
    for (int y = 0; y < h; y++) {
        const unsigned short *a = tmp + clampi(y-2, 0, h-1) * w, *b = tmp + clampi(y-1, 0, h-1) * w;
        const unsigned short *d = tmp + clampi(y+1, 0, h-1) * w, *e = tmp + clampi(y+2, 0, h-1) * w;
        for (int x = 0; x < w; x++) out[y*w+x] = pick5(a[x], b[x], tmp[y*w+x], d[x], e[x], most);
    }
}

enum { BLUR_R = 7, BLUR_PASSES = 3, STRIDE = 3 * COVER_W };

/* Keep the same float differences and double running sums, visiting memory
 * in row order in both passes. RGB share the same two window edges. */
void cover_blur(float *f, float *t)
{
    for (int pass = 0; pass < BLUR_PASSES; pass++) {
        for (int y = 0; y < COVER_H; y++) {
            const float *row = f + y * STRIDE;
            double sum[3] = { 0 };
            for (int k = -BLUR_R; k <= BLUR_R; k++)
                for (int c = 0; c < 3; c++) sum[c] += row[3 * clampi(k, 0, COVER_W - 1) + c];
            for (int x = 0; x < COVER_W; x++) {
                int add = 3 * clampi(x + BLUR_R + 1, 0, COVER_W - 1), sub = 3 * clampi(x - BLUR_R, 0, COVER_W - 1);
                for (int c = 0; c < 3; c++) {
                    t[y * STRIDE + 3*x + c] = (float)(sum[c] / (2 * BLUR_R + 1));
                    sum[c] += row[add+c] - row[sub+c];
                }
            }
        }
        double sums[STRIDE] = { 0 };
        for (int k = -BLUR_R; k <= BLUR_R; k++)
            for (int i = 0; i < STRIDE; i++) sums[i] += t[clampi(k, 0, COVER_H - 1) * STRIDE + i];
        for (int y = 0; y < COVER_H; y++) {
            const float *add = t + clampi(y + BLUR_R + 1, 0, COVER_H - 1) * STRIDE;
            const float *sub = t + clampi(y - BLUR_R, 0, COVER_H - 1) * STRIDE;
            for (int i = 0; i < STRIDE; i++) {
                f[y * STRIDE + i] = (float)(sums[i] / (2 * BLUR_R + 1));
                sums[i] += add[i] - sub[i];
            }
        }
    }
}

/* A cover for apps without artwork: the icon stretched over a small 16:9 frame (over the tile's colour where
 * it's transparent), blurred into soft colour fields; icon_cover shades it. Drawn full screen, the GPU's
 * filtering smooths it further. 0: no memory for it. */
static int cover_base(const unsigned char *px, int w, int h, const unsigned char col[3], float *f)
{
    float *t = malloc(sizeof(float) * COVER_W * COVER_H * 3);
    if (!t) return 0;
    float sc = fmaxf((float)COVER_W / w, (float)COVER_H / h);
    int sx[COVER_W];
    for (int x = 0; x < COVER_W; x++)
        sx[x] = clampi((int)((x + 0.5f - COVER_W / 2.0f) / sc + w / 2.0f), 0, w - 1);
    for (int y = 0; y < COVER_H; y++) {
        int sy = clampi((int)((y + 0.5f - COVER_H / 2.0f) / sc + h / 2.0f), 0, h - 1);
        for (int x = 0; x < COVER_W; x++) {
            const unsigned char *p = px + ((size_t)sy * w + sx[x]) * 4;
            float al = p[3] / 255.0f;
            for (int c = 0; c < 3; c++) f[(y * COVER_W + x) * 3 + c] = p[c] * al + col[c] * (1 - al);
        }
    }
    cover_blur(f, t);
    free(t);
    return 1;
}

/* The cover, shaded: calm (vivid 0) is halfway to grey and dark, so a focused app doesn't flood the room
 * (HyperHDR mirrors the screen into the lights); darker towards the edges. out: COVER_W x COVER_H RGBA. */
void icon_cover(const IconPrep *ip, int vivid, unsigned char *out)
{
    for (int y = 0; y < COVER_H; y++) {
        for (int x = 0; x < COVER_W; x++) {
            float dx = (x - COVER_W / 2.0f) / (COVER_W / 2.0f), dy = (y - COVER_H / 2.0f) / (COVER_H / 2.0f);
            float shade = (vivid ? 0.82f : 0.45f) * (1 - 0.35f * fminf(1, (dx * dx + dy * dy) * 0.6f));
            const float *pc = &ip->cover[(y * COVER_W + x) * 3];
            float luma = 0.299f * pc[0] + 0.587f * pc[1] + 0.114f * pc[2];
            unsigned char *o = out + ((size_t)y * COVER_W + x) * 4;
            for (int c = 0; c < 3; c++) {
                float v = (pc[c] + (luma - pc[c]) * (vivid ? 0 : 0.55f)) * shade;
                o[c] = (unsigned char)(v > 255 ? 255 : v);
            }
            o[3] = 255;
        }
    }
}

IconPrep *icon_prepare(const unsigned char *px, int w, int h)
{
    /* background: the first opaque pixel (2 px in, past the anti-aliased edge)
     * on 24 lines inward from each side */
    enum { LINES = 24 };
    unsigned char samp[4 * LINES][3];
    int n = 0;
    double m[3] = { 0 };
    for (int side = 0; side < 4; side++) {
        for (int k = 1; k <= LINES; k++) {
            int along = side < 2 ? w : h, depth = side < 2 ? h : w, t = k * along / (LINES + 1);
            for (int d = 0; d < depth / 3; d++) {
                int dd = d;
                int x = side == 0 || side == 1 ? t : side == 2 ? dd : w - 1 - dd;
                int y = side == 0 ? dd : side == 1 ? h - 1 - dd : t;
                if (px[((size_t)y * w + x) * 4 + 3] <= 200) continue;
                dd = d + 2 < depth ? d + 2 : d;
                x = side == 0 || side == 1 ? t : side == 2 ? dd : w - 1 - dd;
                y = side == 0 ? dd : side == 1 ? h - 1 - dd : t;
                const unsigned char *p = px + ((size_t)y * w + x) * 4;
                memcpy(samp[n++], p, 3);
                m[0] += p[0];
                m[1] += p[1];
                m[2] += p[2];
                break;
            }
        }
    }
    enum { SOLID, PICTURE, CLEAR } mode = CLEAR;
    if (n >= 4 * LINES * 3 / 4) {
        double dev = 0;
        for (int c = 0; c < 3; c++) m[c] /= n;
        for (int i = 0; i < n; i++) dev += fabs(samp[i][0] - m[0]) + fabs(samp[i][1] - m[1]) + fabs(samp[i][2] - m[2]);
        mode = dev / n < 24 ? SOLID : PICTURE;
    }
    IconPrep o = { 0 }; /* (copied to the block it's answered in, with its pictures) */

    /* keyed copy: background pixels fade to transparent; then the logo's bounding box */
    unsigned char *k = malloc((size_t)w * h * 4);
    if (!k) return NULL;
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    double lum = 0, lum_n = 0;
    /* for the looks: how far the logo's ink stands out from the icon's background (a logo with
     * none: its own luminance), and how much of it is grey or white */
    float ref = mode == CLEAR ? -1 : (float)((0.299 * m[0] + 0.587 * m[1] + 0.114 * m[2]) / 255);
    int stand[32] = { 0 }, grey = 0, far = 0;
    /* A logo's edge pixels are part background. How far one is from the background, against how far
     * the logo's ink is nearby (the most within 2 px), says how much of it is logo; taking the
     * background's part out of its colour leaves the ink's. On the icon's own colour the tile looks
     * the same; on a look's tile no rim of the old background shows round the logo. */
    unsigned short *dist = mode == SOLID ? malloc(sizeof *dist * (size_t)w * h * 4) : NULL, *ink_near = NULL, *bg_near = NULL;
    unsigned char *key = dist ? malloc((size_t)w * h) : NULL; /* the plain key: the logo's box and size, as before */
    if (dist) {
        unsigned short *tmp = dist + (size_t)w * h;
        ink_near = tmp + (size_t)w * h;
        bg_near = ink_near + (size_t)w * h;
        for (int i = 0; i < w * h; i++) {
            const unsigned char *p = px + (size_t)i * 4;
            dist[i] = (unsigned short)(fabs(p[0] - m[0]) + fabs(p[1] - m[1]) + fabs(p[2] - m[2]));
        }
        spread(dist, tmp, ink_near, w, h, 1);
        spread(dist, tmp, bg_near, w, h, 0); /* only where the background is near: inside, two inks meet */
    }
    for (int i = 0; i < w * h; i++) {
        const unsigned char *p = px + (size_t)i * 4;
        unsigned char *q = k + (size_t)i * 4;
        float alpha = p[3], d = 0, plain;
        memcpy(q, p, 3);
        if (dist && key) {
            /* Both smoothing factors are zero, including the plain key. */
            if (ink_near[i] <= 24) {
                q[3] = key[i] = 0;
                continue;
            }
            float nn = ink_near[i], logo = bg_near[i] >= 24 ? 1 : fminf(1, fmaxf(0, (dist[i] - 12) / (nn - 12)));
            d = dist[i];
            key[i] = (unsigned char)(alpha * smooth01(24, 72, d));
            alpha *= logo * smooth01(24, 72, nn);
            if (logo > 0.02f && logo < 1)
                for (int c = 0; c < 3; c++) q[c] = (unsigned char)fmin(255, fmax(0, m[c] + (p[c] - m[c]) / logo + 0.5));
        } else if (mode == SOLID) { /* (no memory for that: a plain key) */
            d = fabsf(p[0] - (float)m[0]) + fabsf(p[1] - (float)m[1]) + fabsf(p[2] - (float)m[2]);
            alpha *= smooth01(24, 72, d);
        }
        q[3] = (unsigned char)alpha;
        plain = key ? key[i] : alpha;
        if (mode == PICTURE ? p[3] > 40 : plain > 40) {
            int x = i % w, y = i / w;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
            float l = (0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]) / 255, lq = (0.299f * q[0] + 0.587f * q[1] + 0.114f * q[2]) / 255;
            lum += l;
            lum_n++;
            stand[(int)((ref < 0 ? lq : fabsf(lq - ref)) * 31.99f)]++;
            if (d > 200) { /* the ink itself, not its edge blending into the background */
                int hi = p[0] > p[1] ? (p[0] > p[2] ? p[0] : p[2]) : (p[1] > p[2] ? p[1] : p[2]);
                int lo = p[0] < p[1] ? (p[0] < p[2] ? p[0] : p[2]) : (p[1] < p[2] ? p[1] : p[2]);
                far++;
                if (hi - lo < 40) grey++;
            }
        }
    }
    free(dist);
    /* the most it stands out: past all but its 5% that stand out most (a few stray pixels don't count) */
    o.ink_ref = ref;
    o.ink_span = 1;
    for (int b = 31, acc = 0; b >= 0; b--)
        if ((acc += stand[b]) > lum_n / 20) {
            o.ink_span = (b + 1) / 32.0f;
            break;
        }
    int hi = (int)fmax(m[0], fmax(m[1], m[2])), lo = (int)fmin(m[0], fmin(m[1], m[2]));
    o.ink_tint = mode == SOLID && hi - lo > 60 && far && grey > far * 0.85;
    if (x1 < x0) { /* nothing but background: keep the whole icon */
        x0 = y0 = 0;
        x1 = w - 1;
        y1 = h - 1;
        mode = PICTURE;
        o.ink_ref = -1;
        o.ink_span = 1;
    }
    if (mode == PICTURE) {
        memcpy(k, px, (size_t)w * h * 4);
        free(key), key = NULL;
    }
    double ink = 0; /* how much logo there is: sizes logos by what you see, not their box */
    x0 = x0 > 2 ? x0 - 2 : 0;
    y0 = y0 > 2 ? y0 - 2 : 0;
    x1 = x1 < w - 3 ? x1 + 2 : w - 1;
    y1 = y1 < h - 3 ? y1 + 2 : h - 1;
    int cw = x1 - x0 + 1, ch = y1 - y0 + 1;
    size_t cover_bytes = sizeof(float) * COVER_W * COVER_H * 3;
    IconPrep *ip = malloc(sizeof *ip + cover_bytes + (size_t)cw * ch * 4); /* one block: it's freed whole */
    if (!ip) {
        free(k);
        free(key);
        return NULL;
    }
    *ip = o;
    ip->cover = (float *)(ip + 1);
    ip->crop = (unsigned char *)ip->cover + cover_bytes;
    ip->cw = cw, ip->ch = ch;
    for (int y = 0; y < ch; y++) memcpy(ip->crop + (size_t)y * cw * 4, k + ((size_t)(y0 + y) * w + x0) * 4, (size_t)cw * 4);
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < cw; x++) ink += (key ? key[(size_t)(y0 + y) * w + x0 + x] : ip->crop[((size_t)y * cw + x) * 4 + 3]) / 255.0;
    free(key);
    free(k);

    /* one visual size: about the same area for every logo, within a box; as
     * big as tvOS's glyphs, which fill about 60% of a tile's height */
    if (mode == PICTURE) {
        float side = TILE_H * 0.66f;
        ip->logo_w = ip->logo_h = side;
        ip->logo_r = TILE_R * side / TILE_H; /* same corner-to-size ratio as the tile */
    } else {
        /* the same amount of logo on every tile (a square of about 40% of the
         * tile's height, filled), but never wider or taller than the tile allows */
        float sc = TILE_H * 0.42f / sqrtf((float)(ink > 1 ? ink : 1));
        sc = fminf(sc, fminf(TILE_W * 0.72f / cw, TILE_H * 0.62f / ch));
        sc = fminf(sc, 1.5f); /* LG ships 130 px icons: more than this goes soft */
        ip->logo_w = cw * sc;
        ip->logo_h = ch * sc;
        ip->logo_r = 0;
    }
    /* the tile: the icon's background, a darkened average behind pictures, graphite behind bare logos */
    if (mode == SOLID) {
        for (int c = 0; c < 3; c++) ip->col[c] = (Uint8)(m[c] + 0.5);
    } else if (mode == PICTURE) {
        for (int c = 0; c < 3; c++) ip->col[c] = (Uint8)(n ? m[c] * 0.55 : 40);
    } else {
        int light = lum_n > 0 && lum / lum_n < 0.25;
        ip->col[0] = ip->col[1] = light ? 236 : 40;
        ip->col[2] = light ? 240 : 46;
    }
    ip->fullbleed = mode == SOLID;
    ip->has_cover = cover_base(px, w, h, ip->col, ip->cover);
    return ip;
}
