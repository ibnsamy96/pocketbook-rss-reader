#include "img.h"

#include "store.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_GIF
#define STBI_ONLY_BMP
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 8192
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

void img_free(gray_t *g)
{
    free(g->px);
    g->px = NULL;
    g->w = g->h = 0;
}

/* Scales the source rectangle (sx, sy, sw, sh) to dw x dh. Shrinking uses a
 * box filter (averages every covered source pixel); enlarging is bilinear. */
static void scale_rect(const gray_t *src, int sx, int sy, int sw, int sh, uint8_t *dst, int dw, int dh)
{
    if (sw >= dw && sh >= dh) {
        for (int y = 0; y < dh; y++) {
            int y0 = sy + (int)((long long)y * sh / dh);
            int y1 = sy + (int)((long long)(y + 1) * sh / dh);
            if (y1 <= y0)
                y1 = y0 + 1;
            for (int x = 0; x < dw; x++) {
                int x0 = sx + (int)((long long)x * sw / dw);
                int x1 = sx + (int)((long long)(x + 1) * sw / dw);
                if (x1 <= x0)
                    x1 = x0 + 1;
                unsigned sum = 0, n = 0;
                for (int yy = y0; yy < y1; yy++) {
                    const uint8_t *row = src->px + (size_t)yy * src->w;
                    for (int xx = x0; xx < x1; xx++)
                        sum += row[xx];
                    n += (unsigned)(x1 - x0);
                }
                dst[(size_t)y * dw + x] = (uint8_t)(sum / n);
            }
        }
        return;
    }
    for (int y = 0; y < dh; y++) {
        float fy = sy + (y + 0.5f) * sh / dh - 0.5f;
        if (fy < sy)
            fy = (float)sy;
        int y0 = (int)fy;
        int y1 = y0 + 1 < sy + sh ? y0 + 1 : y0;
        float ty = fy - y0;
        for (int x = 0; x < dw; x++) {
            float fx = sx + (x + 0.5f) * sw / dw - 0.5f;
            if (fx < sx)
                fx = (float)sx;
            int x0 = (int)fx;
            int x1 = x0 + 1 < sx + sw ? x0 + 1 : x0;
            float tx = fx - x0;
            const uint8_t *r0 = src->px + (size_t)y0 * src->w, *r1 = src->px + (size_t)y1 * src->w;
            float v = (r0[x0] * (1 - tx) + r0[x1] * tx) * (1 - ty) + (r1[x0] * (1 - tx) + r1[x1] * tx) * ty;
            dst[(size_t)y * dw + x] = (uint8_t)(v + 0.5f);
        }
    }
}

int img_scale_cover(const gray_t *src, int dw, int dh, gray_t *out)
{
    out->px = malloc((size_t)dw * dh);
    if (!out->px)
        return -1;
    out->w = dw;
    out->h = dh;
    /* Largest source rectangle with the destination's aspect ratio. */
    int sw = src->w, sh = src->h;
    if ((long long)sw * dh > (long long)sh * dw)
        sw = (int)((long long)sh * dw / dh);
    else
        sh = (int)((long long)sw * dh / dw);
    if (sw < 1)
        sw = 1;
    if (sh < 1)
        sh = 1;
    scale_rect(src, (src->w - sw) / 2, (src->h - sh) / 2, sw, sh, out->px, dw, dh);
    return 0;
}

/* Stretches the histogram so photos keep contrast on e-ink. */
static void auto_levels(gray_t *g)
{
    size_t n = (size_t)g->w * g->h;
    unsigned hist[256] = {0};
    for (size_t i = 0; i < n; i++)
        hist[g->px[i]]++;
    size_t cut = n / 100, acc = 0;
    int lo = 0, hi = 255;
    for (lo = 0; lo < 255 && (acc += hist[lo]) <= cut; lo++)
        ;
    acc = 0;
    for (hi = 255; hi > 0 && (acc += hist[hi]) <= cut; hi--)
        ;
    if (hi - lo < 32)
        return; /* flat image: leave it */
    uint8_t lut[256];
    for (int v = 0; v < 256; v++) {
        int o = (v - lo) * 255 / (hi - lo);
        lut[v] = (uint8_t)(o < 0 ? 0 : o > 255 ? 255 : o);
    }
    for (size_t i = 0; i < n; i++)
        g->px[i] = lut[g->px[i]];
}

static void write_cb(void *ctx, void *data, int size)
{
    sb_append((strbuf *)ctx, data, (size_t)size);
}

/* Writes src as a grayscale JPEG fitting max_w x max_h (enlarged at most 2x). */
static int write_fit(const gray_t *src, int max_w, int max_h, const char *path)
{
    double scale = (double)max_w / src->w;
    if (src->h * scale > max_h)
        scale = (double)max_h / src->h;
    if (scale > 2.0)
        scale = 2.0;
    int hw = (int)(src->w * scale + 0.5), hh = (int)(src->h * scale + 0.5);
    if (hw <= 0 || hh <= 0)
        return -1;
    gray_t out = {hw, hh, malloc((size_t)hw * hh)};
    if (!out.px)
        return -1;
    scale_rect(src, 0, 0, src->w, src->h, out.px, hw, hh);
    auto_levels(&out);
    strbuf b;
    sb_init(&b);
    int rc = -1;
    if (stbi_write_jpg_to_func(write_cb, &b, hw, hh, 1, out.px, 82))
        rc = file_write(path, b.s, b.len);
    sb_free(&b);
    free(out.px);
    return rc;
}

int img_process(const char *id, const unsigned char *data, size_t len)
{
    int w, h, comp;
    if (len > 0x7fffffff)
        return -1;
    unsigned char *px = stbi_load_from_memory(data, (int)len, &w, &h, &comp, 1);
    if (!px)
        return -1;
    gray_t src = {w, h, px};
    if (w < 64 || h < 48) { /* icons and tracking pixels */
        stbi_image_free(px);
        return -1;
    }

    char path[1024];
    int rc = 0;

    /* Thumbnail: square, raw "PBT1" + w + h + pixels. */
    gray_t th;
    if (img_scale_cover(&src, IMG_THUMB_SIZE, IMG_THUMB_SIZE, &th) == 0) {
        auto_levels(&th);
        strbuf b;
        sb_init(&b);
        unsigned char hdr[8] = {'P', 'B', 'T', '1', (unsigned char)(th.w & 0xFF), (unsigned char)(th.w >> 8),
                                (unsigned char)(th.h & 0xFF), (unsigned char)(th.h >> 8)};
        sb_append(&b, (const char *)hdr, 8);
        sb_append(&b, (const char *)th.px, (size_t)th.w * th.h);
        store_image_path(path, sizeof(path), id, ".thumb");
        rc |= file_write(path, b.s, b.len);
        sb_free(&b);
        img_free(&th);
    } else {
        rc = -1;
    }

    store_image_path(path, sizeof(path), id, ".jpg");
    rc |= write_fit(&src, IMG_HERO_MAX_W, IMG_HERO_MAX_H, path);
    stbi_image_free(px);
    return rc ? -1 : 0;
}

int img_process_inline(const char *id, int k, const unsigned char *data, size_t len)
{
    int w, h, comp;
    if (len > 0x7fffffff)
        return -1;
    unsigned char *px = stbi_load_from_memory(data, (int)len, &w, &h, &comp, 1);
    if (!px)
        return -1;
    gray_t src = {w, h, px};
    int rc = -1;
    if (w >= 100 && h >= 80) { /* smaller ones are icons, buttons, pixels */
        char path[1024], suffix[16];
        snprintf(suffix, sizeof(suffix), "_%d.jpg", k);
        store_image_path(path, sizeof(path), id, suffix);
        rc = write_fit(&src, IMG_INLINE_MAX_W, IMG_INLINE_MAX_H, path);
    }
    stbi_image_free(px);
    return rc;
}

int img_load_thumb(const char *id, gray_t *out)
{
    char path[1024];
    store_image_path(path, sizeof(path), id, ".thumb");
    size_t len;
    unsigned char *d = (unsigned char *)file_read(path, &len);
    memset(out, 0, sizeof(*out));
    if (!d)
        return -1;
    if (len < 8 || memcmp(d, "PBT1", 4) != 0) {
        free(d);
        return -1;
    }
    int w = d[4] | d[5] << 8, h = d[6] | d[7] << 8;
    if (w <= 0 || h <= 0 || len < 8 + (size_t)w * h) {
        free(d);
        return -1;
    }
    out->px = malloc((size_t)w * h);
    if (!out->px) {
        free(d);
        return -1;
    }
    memcpy(out->px, d + 8, (size_t)w * h);
    out->w = w;
    out->h = h;
    free(d);
    return 0;
}

static int load_jpg(const char *path, gray_t *out);

int img_inline_size(const char *id, int k, int *w, int *h)
{
    char path[1024], suffix[16];
    snprintf(suffix, sizeof(suffix), "_%d.jpg", k);
    store_image_path(path, sizeof(path), id, suffix);
    size_t len;
    unsigned char *d = (unsigned char *)file_read(path, &len);
    if (!d)
        return -1;
    int comp, ok = len < 0x7fffffff && stbi_info_from_memory(d, (int)len, w, h, &comp);
    free(d);
    return ok ? 0 : -1;
}

int img_resize(const gray_t *src, int w, int h, gray_t *out)
{
    memset(out, 0, sizeof(*out));
    if (w <= 0 || h <= 0 || !src->px)
        return -1;
    out->px = malloc((size_t)w * h);
    if (!out->px)
        return -1;
    scale_rect(src, 0, 0, src->w, src->h, out->px, w, h);
    out->w = w;
    out->h = h;
    return 0;
}

int img_load_hero(const char *id, gray_t *out)
{
    char path[1024];
    store_image_path(path, sizeof(path), id, ".jpg");
    return load_jpg(path, out);
}

int img_load_inline(const char *id, int k, gray_t *out)
{
    char path[1024], suffix[16];
    snprintf(suffix, sizeof(suffix), "_%d.jpg", k);
    store_image_path(path, sizeof(path), id, suffix);
    return load_jpg(path, out);
}

static int load_jpg(const char *path, gray_t *out)
{
    size_t len;
    unsigned char *d = (unsigned char *)file_read(path, &len);
    memset(out, 0, sizeof(*out));
    if (!d)
        return -1;
    int w, h, comp;
    unsigned char *px = stbi_load_from_memory(d, (int)len, &w, &h, &comp, 1);
    free(d);
    if (!px)
        return -1;
    out->px = malloc((size_t)w * h);
    if (!out->px) {
        stbi_image_free(px);
        return -1;
    }
    memcpy(out->px, px, (size_t)w * h);
    out->w = w;
    out->h = h;
    stbi_image_free(px);
    return 0;
}
