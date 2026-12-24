#include "gfx.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef PB_DEVICE
#include <inkview.h>
#else
#include <png.h>
#include <stdio.h>
#endif

static canvas_t g_screen;
static int clip_x0, clip_y0, clip_x1, clip_y1; /* x1/y1 exclusive */

int gfx_init(int w, int h)
{
    g_screen.px = malloc((size_t)w * h);
    if (!g_screen.px)
        return -1;
    g_screen.w = w;
    g_screen.h = h;
    gfx_reset_clip();
    memset(g_screen.px, GFX_WHITE, (size_t)w * h);
    return 0;
}

void gfx_shutdown(void)
{
    free(g_screen.px);
    g_screen.px = NULL;
}

canvas_t *gfx_screen(void) { return &g_screen; }
int gfx_width(void) { return g_screen.w; }
int gfx_height(void) { return g_screen.h; }

void gfx_set_clip(int x, int y, int w, int h)
{
    clip_x0 = x < 0 ? 0 : x;
    clip_y0 = y < 0 ? 0 : y;
    clip_x1 = x + w > g_screen.w ? g_screen.w : x + w;
    clip_y1 = y + h > g_screen.h ? g_screen.h : y + h;
}

void gfx_reset_clip(void)
{
    gfx_set_clip(0, 0, g_screen.w, g_screen.h);
}

static void pics_cut(int x0, int y0, int x1, int y1);
static void pics_reset(void);

/* ---- color rectangles: painted in their real color on color screens */
#define MAX_COLORS 256
static int g_colors[MAX_COLORS][5], g_ncolors; /* x0, y0, x1, y1, 0xRRGGBB */

void gfx_color_rect(int x, int y, int w, int h, uint32_t rgb)
{
    int x0 = x < clip_x0 ? clip_x0 : x, y0 = y < clip_y0 ? clip_y0 : y;
    int x1 = x + w > clip_x1 ? clip_x1 : x + w, y1 = y + h > clip_y1 ? clip_y1 : y + h;
    if (x0 >= x1 || y0 >= y1 || g_ncolors == MAX_COLORS)
        return;
    int *r = g_colors[g_ncolors++];
    r[0] = x0;
    r[1] = y0;
    r[2] = x1;
    r[3] = y1;
    r[4] = (int)(rgb & 0xFFFFFF);
}

/* Something drawn over a color rectangle hides it. */
static void colors_cut(int x0, int y0, int x1, int y1)
{
    int j = 0;
    for (int i = 0; i < g_ncolors; i++) {
        const int *r = g_colors[i];
        if (x1 <= r[0] || x0 >= r[2] || y1 <= r[1] || y0 >= r[3])
            memmove(g_colors[j++], r, sizeof(g_colors[0]));
    }
    g_ncolors = j;
}

int gfx_color_rect_count(void) { return g_ncolors; }

void gfx_clear(uint8_t c)
{
    memset(g_screen.px, c, (size_t)g_screen.w * g_screen.h);
    pics_reset();
    g_ncolors = 0;
}

void gfx_fill(int x, int y, int w, int h, uint8_t c)
{
    int x0 = x < clip_x0 ? clip_x0 : x;
    int y0 = y < clip_y0 ? clip_y0 : y;
    int x1 = x + w > clip_x1 ? clip_x1 : x + w;
    int y1 = y + h > clip_y1 ? clip_y1 : y + h;
    if (x0 >= x1 || y0 >= y1)
        return;
    for (int yy = y0; yy < y1; yy++)
        memset(g_screen.px + (size_t)yy * g_screen.w + x0, c, (size_t)(x1 - x0));
    pics_cut(x0, y0, x1, y1); /* a panel drawn over a picture is no picture */
    colors_cut(x0, y0, x1, y1);
}

void gfx_fade_except(const int *rects, int n, int keep)
{
    g_ncolors = 0; /* faded screens show no color */
    uint8_t lut[256];
    for (int v = 0; v < 256; v++)
        lut[v] = (uint8_t)(255 - (255 - v) * keep / 256);
    for (int y = 0; y < g_screen.h; y++) {
        uint8_t *row = g_screen.px + (size_t)y * g_screen.w;
        for (int x = 0; x < g_screen.w; x++) {
            int inside = 0;
            for (int i = 0; i < n && !inside; i++) {
                const int *r = rects + 4 * i;
                inside = x >= r[0] && x < r[0] + r[2] && y >= r[1] && y < r[1] + r[3];
            }
            if (!inside)
                row[x] = lut[row[x]];
        }
    }
}

void gfx_hline(int x, int y, int w, int t, uint8_t c) { gfx_fill(x, y, w, t, c); }
void gfx_vline(int x, int y, int h, int t, uint8_t c) { gfx_fill(x, y, t, h, c); }

void gfx_frame(int x, int y, int w, int h, int t, uint8_t c)
{
    gfx_fill(x, y, w, t, c);
    gfx_fill(x, y + h - t, w, t, c);
    gfx_fill(x, y, t, h, c);
    gfx_fill(x + w - t, y, t, h, c);
}

void gfx_blend_mask(int x, int y, const uint8_t *mask, int mw, int mh, int pitch, uint8_t c)
{
    for (int j = 0; j < mh; j++) {
        int yy = y + j;
        if (yy < clip_y0 || yy >= clip_y1)
            continue;
        const uint8_t *m = mask + (size_t)j * pitch;
        uint8_t *d = g_screen.px + (size_t)yy * g_screen.w;
        for (int i = 0; i < mw; i++) {
            int xx = x + i;
            unsigned a = m[i];
            if (!a || xx < clip_x0 || xx >= clip_x1)
                continue;
            d[xx] = (uint8_t)((d[xx] * (255 - a) + c * a + 127) / 255);
        }
    }
}

/* Blends colour c into one pixel with coverage a (0..1). */
static void blend_px(int x, int y, float a, uint8_t c)
{
    if (a <= 0 || x < clip_x0 || x >= clip_x1 || y < clip_y0 || y >= clip_y1)
        return;
    if (a > 1)
        a = 1;
    uint8_t *d = g_screen.px + (size_t)y * g_screen.w + x;
    *d = (uint8_t)(*d * (1 - a) + c * a + 0.5f);
}

void gfx_line(int x0, int y0, int x1, int y1, int t, uint8_t c)
{
    float hw = t / 2.0f;
    float dx = (float)(x1 - x0), dy = (float)(y1 - y0);
    float len2 = dx * dx + dy * dy;
    int bx0 = (x0 < x1 ? x0 : x1) - t - 1, bx1 = (x0 > x1 ? x0 : x1) + t + 1;
    int by0 = (y0 < y1 ? y0 : y1) - t - 1, by1 = (y0 > y1 ? y0 : y1) + t + 1;
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++) {
            /* Distance from the pixel centre to the segment (round caps). */
            float px_ = x + 0.5f - x0, py_ = y + 0.5f - y0;
            float u = len2 > 0 ? (px_ * dx + py_ * dy) / len2 : 0;
            if (u < 0) u = 0;
            if (u > 1) u = 1;
            float ex = px_ - u * dx, ey = py_ - u * dy;
            float d = sqrtf(ex * ex + ey * ey);
            blend_px(x, y, hw + 0.5f - d, c);
        }
}

void gfx_circle(int cx, int cy, int r, int t, uint8_t c)
{
    for (int y = cy - r - 1; y <= cy + r + 1; y++)
        for (int x = cx - r - 1; x <= cx + r + 1; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            float d = sqrtf(dx * dx + dy * dy);
            float a = r + 0.5f - d; /* inside the outer edge */
            if (t > 0) {
                float inner = d - (r - t) + 0.5f; /* outside the inner edge */
                if (inner < a)
                    a = inner;
            }
            blend_px(x, y, a, c);
        }
}

void gfx_triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint8_t c)
{
    int vx[3] = {x0, x1, x2}, vy[3] = {y0, y1, y2};
    /* Orient counter-clockwise in screen space so "inside" is positive. */
    float area = (float)(x1 - x0) * (y2 - y0) - (float)(x2 - x0) * (y1 - y0);
    float sgn = area < 0 ? -1.0f : 1.0f;
    int bx0 = x0, bx1 = x0, by0 = y0, by1 = y0;
    for (int i = 1; i < 3; i++) {
        if (vx[i] < bx0) bx0 = vx[i];
        if (vx[i] > bx1) bx1 = vx[i];
        if (vy[i] < by0) by0 = vy[i];
        if (vy[i] > by1) by1 = vy[i];
    }
    for (int y = by0 - 1; y <= by1 + 1; y++)
        for (int x = bx0 - 1; x <= bx1 + 1; x++) {
            float px_ = x + 0.5f, py_ = y + 0.5f, a = 1e9f;
            for (int i = 0; i < 3; i++) {
                int j = (i + 1) % 3;
                float ex = (float)(vx[j] - vx[i]), ey = (float)(vy[j] - vy[i]);
                float l = sqrtf(ex * ex + ey * ey);
                if (l == 0)
                    continue;
                /* Signed distance to the edge, positive inside. */
                float d = sgn * (ex * (py_ - vy[i]) - ey * (px_ - vx[i])) / l;
                if (d + 0.5f < a)
                    a = d + 0.5f;
            }
            blend_px(x, y, a, c);
        }
}

/* ---- output palette and picture rectangles */
#define MAX_PICS 128
static uint8_t g_map[256], g_pic_map[256];
static int g_palette_on;
static int g_pics[MAX_PICS][4], g_npics;

void gfx_set_palette(const uint8_t *map, const uint8_t *pic_map)
{
    g_palette_on = 0;
    for (int i = 0; i < 256; i++) {
        g_map[i] = map ? map[i] : (uint8_t)i;
        g_pic_map[i] = pic_map ? pic_map[i] : (uint8_t)i;
        if (g_map[i] != i || g_pic_map[i] != i)
            g_palette_on = 1;
    }
}

static void add_pic(int x0, int y0, int x1, int y1)
{
    if (x1 <= x0 || y1 <= y0)
        return;
    if (g_npics == MAX_PICS) { /* merge into the last one */
        int *r = g_pics[MAX_PICS - 1];
        if (x0 < r[0]) r[0] = x0;
        if (y0 < r[1]) r[1] = y0;
        if (x1 > r[2]) r[2] = x1;
        if (y1 > r[3]) r[3] = y1;
        return;
    }
    g_pics[g_npics][0] = x0;
    g_pics[g_npics][1] = y0;
    g_pics[g_npics][2] = x1;
    g_pics[g_npics][3] = y1;
    g_npics++;
}

static void pics_reset(void) { g_npics = 0; }

/* Removes the rectangle from the picture areas (splitting them). */
static void pics_cut(int x0, int y0, int x1, int y1)
{
    int old[MAX_PICS][4], n = g_npics;
    memcpy(old, g_pics, sizeof(int) * 4 * (size_t)n);
    g_npics = 0;
    for (int k = 0; k < n; k++) {
        const int *r = old[k];
        if (x1 <= r[0] || x0 >= r[2] || y1 <= r[1] || y0 >= r[3]) {
            add_pic(r[0], r[1], r[2], r[3]);
            continue;
        }
        if (r[1] < y0) add_pic(r[0], r[1], r[2], y0);
        if (y1 < r[3]) add_pic(r[0], y1, r[2], r[3]);
        int my0 = r[1] > y0 ? r[1] : y0, my1 = r[3] < y1 ? r[3] : y1;
        if (r[0] < x0) add_pic(r[0], my0, x0, my1);
        if (x1 < r[2]) add_pic(x1, my0, r[2], my1);
    }
}

void gfx_output_region(int x, int y, int w, int h, uint8_t *out)
{
    for (int j = 0; j < h; j++) {
        const uint8_t *src = g_screen.px + (size_t)(y + j) * g_screen.w + x;
        uint8_t *dst = out + (size_t)j * w;
        if (!g_palette_on) {
            memcpy(dst, src, (size_t)w);
            continue;
        }
        for (int i = 0; i < w; i++)
            dst[i] = g_map[src[i]];
        int yy = y + j;
        for (int k = 0; k < g_npics; k++) {
            const int *r = g_pics[k];
            if (yy < r[1] || yy >= r[3])
                continue;
            int a = r[0] > x ? r[0] : x, b = r[2] < x + w ? r[2] : x + w;
            for (int xx = a; xx < b; xx++)
                dst[xx - x] = g_pic_map[src[xx - x]];
        }
    }
}

void gfx_blit(int x, int y, const uint8_t *img, int iw, int ih, int pitch)
{
    {
        int x0 = x < clip_x0 ? clip_x0 : x, x1 = x + iw > clip_x1 ? clip_x1 : x + iw;
        int y0 = y < clip_y0 ? clip_y0 : y, y1 = y + ih > clip_y1 ? clip_y1 : y + ih;
        add_pic(x0, y0, x1, y1);
    }
    for (int j = 0; j < ih; j++) {
        int yy = y + j;
        if (yy < clip_y0 || yy >= clip_y1)
            continue;
        int x0 = x < clip_x0 ? clip_x0 : x;
        int x1 = x + iw > clip_x1 ? clip_x1 : x + iw;
        if (x0 >= x1)
            continue;
        memcpy(g_screen.px + (size_t)yy * g_screen.w + x0, img + (size_t)j * pitch + (x0 - x),
               (size_t)(x1 - x0));
    }
}

#ifdef PB_DEVICE

void gfx_update(int x, int y, int w, int h, int full)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > g_screen.w) w = g_screen.w - x;
    if (y + h > g_screen.h) h = g_screen.h - y;
    if (w <= 0 || h <= 0)
        return;

    /* Copy the region into an 8-bit InkView bitmap and draw it. */
    size_t sz = sizeof(ibitmap) + (size_t)w * h;
    ibitmap *bmp = malloc(sz);
    if (!bmp)
        return;
    bmp->width = (unsigned short)w;
    bmp->height = (unsigned short)h;
    bmp->depth = 8;
    bmp->scanline = (unsigned short)w;
    gfx_output_region(x, y, w, h, bmp->data);
    DrawBitmap(x, y, bmp);
    free(bmp);
    /* Color screens: paint the color rectangles in their real color. */
    static int depth = -1;
    if (depth < 0)
        depth = GetHardwareDepth();
    for (int i = 0; depth > 8 && i < g_ncolors; i++) {
        const int *r = g_colors[i];
        int x0 = r[0] > x ? r[0] : x, y0 = r[1] > y ? r[1] : y;
        int x1 = r[2] < x + w ? r[2] : x + w, y1 = r[3] < y + h ? r[3] : y + h;
        if (x0 < x1 && y0 < y1)
            FillArea(x0, y0, x1 - x0, y1 - y0, r[4]);
    }

    if (full == 2)
        DynamicUpdateA2(x, y, w, h);
    else if (full)
        FullUpdate();
    else
        PartialUpdate(x, y, w, h);
}

void gfx_update_fast(int x, int y, int w, int h) { gfx_update(x, y, w, h, 2); }

void gfx_update_all(int full)
{
    gfx_update(0, 0, g_screen.w, g_screen.h, full);
}

#else

void gfx_update(int x, int y, int w, int h, int full)
{
    (void)x; (void)y; (void)w; (void)h; (void)full;
}

void gfx_update_all(int full) { (void)full; }
void gfx_update_fast(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }

/* The screen as a color reader would show it: the color rectangles in
 * their real colors (RGB PNG, for the screenshots). */
int gfx_save_png_color(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png ? png_create_info_struct(png) : NULL;
    if (!png || !info || setjmp(png_jmpbuf(png))) {
        png_destroy_write_struct(&png, &info);
        fclose(f);
        return -1;
    }
    png_init_io(png, f);
    png_set_IHDR(png, info, (png_uint_32)g_screen.w, (png_uint_32)g_screen.h, 8, PNG_COLOR_TYPE_RGB,
                 PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    uint8_t *gray = malloc((size_t)g_screen.w), *rgb = malloc((size_t)g_screen.w * 3);
    for (int y = 0; gray && rgb && y < g_screen.h; y++) {
        gfx_output_region(0, y, g_screen.w, 1, gray);
        for (int x = 0; x < g_screen.w; x++)
            rgb[3 * x] = rgb[3 * x + 1] = rgb[3 * x + 2] = gray[x];
        for (int i = 0; i < g_ncolors; i++) {
            const int *r = g_colors[i];
            if (y < r[1] || y >= r[3])
                continue;
            for (int x = r[0]; x < r[2]; x++) {
                rgb[3 * x] = (uint8_t)(r[4] >> 16);
                rgb[3 * x + 1] = (uint8_t)(r[4] >> 8);
                rgb[3 * x + 2] = (uint8_t)r[4];
            }
        }
        png_write_row(png, rgb);
    }
    free(gray);
    free(rgb);
    png_write_end(png, NULL);
    png_destroy_write_struct(&png, &info);
    fclose(f);
    return 0;
}

int gfx_save_png(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png ? png_create_info_struct(png) : NULL;
    if (!png || !info || setjmp(png_jmpbuf(png))) {
        png_destroy_write_struct(&png, &info);
        fclose(f);
        return -1;
    }
    png_init_io(png, f);
    png_set_IHDR(png, info, (png_uint_32)g_screen.w, (png_uint_32)g_screen.h, 8, PNG_COLOR_TYPE_GRAY,
                 PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    uint8_t *row = malloc((size_t)g_screen.w);
    for (int y = 0; row && y < g_screen.h; y++) {
        gfx_output_region(0, y, g_screen.w, 1, row);
        png_write_row(png, row);
    }
    free(row);
    png_write_end(png, NULL);
    png_destroy_write_struct(&png, &info);
    fclose(f);
    return 0;
}

#endif
