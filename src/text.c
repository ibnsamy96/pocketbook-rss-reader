#include "text.h"

#include "gfx.h"

#include <fribidi.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ fonts */

typedef struct {
    FT_Face ft;
    int ft_size; /* pixel size currently set on ft */
    hb_blob_t *blob;
    hb_face_t *hbface;
    unsigned upem;
} font_t;

static const char *font_files[TFONT_COUNT] = {
    "IBMPlexSansArabic-Regular.ttf",
    "IBMPlexSansArabic-Bold.ttf",
};

static FT_Library ftlib;
static font_t fonts[TFONT_COUNT];
static hb_buffer_t *hbbuf;

/* Small cache of HarfBuzz fonts per (style, size). */
#define HBFONT_CACHE 24
static struct {
    int style, size;
    hb_font_t *font;
} hbfonts[HBFONT_CACHE];
static int hbfonts_n;

static hb_font_t *get_hbfont(int style, int size)
{
    for (int i = 0; i < hbfonts_n; i++)
        if (hbfonts[i].style == style && hbfonts[i].size == size)
            return hbfonts[i].font;
    if (hbfonts_n == HBFONT_CACHE) {
        hb_font_destroy(hbfonts[0].font);
        memmove(&hbfonts[0], &hbfonts[1], sizeof(hbfonts[0]) * (HBFONT_CACHE - 1));
        hbfonts_n--;
    }
    hb_font_t *f = hb_font_create(fonts[style].hbface);
    /* 1 em = size px, positions in 26.6 fixed point. */
    hb_font_set_scale(f, size * 64, size * 64);
    hbfonts[hbfonts_n].style = style;
    hbfonts[hbfonts_n].size = size;
    hbfonts[hbfonts_n].font = f;
    hbfonts_n++;
    return f;
}

static void ft_set_size(font_t *f, int size)
{
    if (f->ft_size != size) {
        FT_Set_Pixel_Sizes(f->ft, 0, (FT_UInt)size);
        f->ft_size = size;
    }
}

/* ------------------------------------------------------------ glyph cache */

typedef struct glyph_entry {
    struct glyph_entry *next;
    uint32_t gid;
    uint16_t size;
    uint8_t style;
    int16_t left, top;
    uint16_t w, h;
    uint8_t *mask;
} glyph_entry;

#define GCACHE_BUCKETS 2048
#define GCACHE_MAX_BYTES (6 * 1024 * 1024)
static glyph_entry *gcache[GCACHE_BUCKETS];
static size_t gcache_bytes;

/* Darkens anti-aliased edges a little: grey edges look faint on e-ink. */
static uint8_t coverage_lut[256];

static void gcache_clear(void)
{
    for (int i = 0; i < GCACHE_BUCKETS; i++) {
        glyph_entry *e = gcache[i];
        while (e) {
            glyph_entry *n = e->next;
            free(e->mask);
            free(e);
            e = n;
        }
        gcache[i] = NULL;
    }
    gcache_bytes = 0;
}

static const glyph_entry *get_glyph(int style, int size, uint32_t gid)
{
    unsigned h = (gid * 2654435761u ^ (unsigned)size * 40503u ^ (unsigned)style * 977u) % GCACHE_BUCKETS;
    for (glyph_entry *e = gcache[h]; e; e = e->next)
        if (e->gid == gid && e->size == size && e->style == style)
            return e;

    font_t *f = &fonts[style];
    ft_set_size(f, size);
    if (FT_Load_Glyph(f->ft, gid, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT))
        return NULL;
    if (FT_Render_Glyph(f->ft->glyph, FT_RENDER_MODE_NORMAL))
        return NULL;
    FT_Bitmap *bm = &f->ft->glyph->bitmap;

    if (gcache_bytes > GCACHE_MAX_BYTES)
        gcache_clear();

    glyph_entry *e = calloc(1, sizeof(*e));
    if (!e)
        return NULL;
    e->gid = gid;
    e->size = (uint16_t)size;
    e->style = (uint8_t)style;
    e->left = (int16_t)f->ft->glyph->bitmap_left;
    e->top = (int16_t)f->ft->glyph->bitmap_top;
    e->w = (uint16_t)bm->width;
    e->h = (uint16_t)bm->rows;
    if (e->w && e->h) {
        e->mask = malloc((size_t)e->w * e->h);
        if (!e->mask) {
            free(e);
            return NULL;
        }
        for (unsigned y = 0; y < bm->rows; y++) {
            const uint8_t *src = bm->buffer + (long)y * bm->pitch;
            uint8_t *dst = e->mask + (size_t)y * e->w;
            for (unsigned x = 0; x < bm->width; x++)
                dst[x] = coverage_lut[src[x]];
        }
    }
    gcache_bytes += sizeof(*e) + (size_t)e->w * e->h;
    e->next = gcache[h];
    gcache[h] = e;
    return e;
}

/* --------------------------------------------------------------- init */

static int load_font(font_t *f, const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (!fp)
        return -1;
    fseek(fp, 0, SEEK_END);
    long len = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char *data = len > 0 ? malloc((size_t)len) : NULL;
    if (!data || fread(data, 1, (size_t)len, fp) != (size_t)len) {
        free(data);
        fclose(fp);
        return -1;
    }
    fclose(fp);

    /* HarfBuzz and FreeType share the same memory; the blob owns it. */
    f->blob = hb_blob_create(data, (unsigned)len, HB_MEMORY_MODE_READONLY, data, free);
    f->hbface = hb_face_create(f->blob, 0);
    f->upem = hb_face_get_upem(f->hbface);
    if (FT_New_Memory_Face(ftlib, (const FT_Byte *)data, len, 0, &f->ft))
        return -1;
    f->ft_size = 0;
    return 0;
}

int text_init(const char *font_dir)
{
    if (FT_Init_FreeType(&ftlib))
        return -1;
    for (int i = 0; i < 256; i++) {
        double v = pow(i / 255.0, 0.75) * 255.0;
        coverage_lut[i] = (uint8_t)(v > 255 ? 255 : v + 0.5);
    }
    char path[1024];
    for (int i = 0; i < TFONT_COUNT; i++) {
        snprintf(path, sizeof(path), "%s/%s", font_dir, font_files[i]);
        if (load_font(&fonts[i], path)) {
            fprintf(stderr, "text: cannot load font %s\n", path);
            return -1;
        }
    }
    hbbuf = hb_buffer_create();
    return 0;
}

void text_shutdown(void)
{
    gcache_clear();
    for (int i = 0; i < hbfonts_n; i++)
        hb_font_destroy(hbfonts[i].font);
    hbfonts_n = 0;
    for (int i = 0; i < TFONT_COUNT; i++) {
        if (fonts[i].ft)
            FT_Done_Face(fonts[i].ft);
        if (fonts[i].hbface)
            hb_face_destroy(fonts[i].hbface);
        if (fonts[i].blob)
            hb_blob_destroy(fonts[i].blob);
        memset(&fonts[i], 0, sizeof(fonts[i]));
    }
    if (hbbuf)
        hb_buffer_destroy(hbbuf);
    hbbuf = NULL;
    FT_Done_FreeType(ftlib);
}

int text_ascent(int size)
{
    FT_Face f = fonts[TFONT_REGULAR].ft;
    return (int)ceil((double)f->ascender * size / f->units_per_EM);
}

int text_line_height(int size)
{
    FT_Face f = fonts[TFONT_REGULAR].ft;
    return (int)ceil((double)(f->ascender - f->descender) * size / f->units_per_EM);
}

/* ---------------------------------------------------------------- UTF-8 */

/* Decodes UTF-8 into code points. Invalid bytes become U+FFFD; tabs become
 * spaces; other control characters except '\n' are dropped. Returns count. */
static int utf8_decode(const char *s, uint32_t **out)
{
    size_t len = strlen(s);
    uint32_t *cp = malloc((len + 1) * sizeof(uint32_t));
    if (!cp) {
        *out = NULL;
        return 0;
    }
    int n = 0;
    const unsigned char *p = (const unsigned char *)s, *end = p + len;
    while (p < end) {
        uint32_t c;
        int extra;
        if (*p < 0x80) { c = *p; extra = 0; }
        else if ((*p & 0xE0) == 0xC0) { c = *p & 0x1F; extra = 1; }
        else if ((*p & 0xF0) == 0xE0) { c = *p & 0x0F; extra = 2; }
        else if ((*p & 0xF8) == 0xF0) { c = *p & 0x07; extra = 3; }
        else { c = 0xFFFD; extra = -1; }
        p++;
        if (extra > 0) {
            int ok = 1;
            for (int i = 0; i < extra; i++) {
                if (p >= end || (*p & 0xC0) != 0x80) { ok = 0; break; }
                c = (c << 6) | (*p++ & 0x3F);
            }
            if (!ok || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
                c = 0xFFFD;
        }
        if (c == '\t')
            c = ' ';
        else if (c == '\r' || (c < 0x20 && c != '\n') || c == 0x7F)
            continue;
        cp[n++] = c;
    }
    *out = cp;
    return n;
}

static int is_space(uint32_t c) { return c == ' ' || c == 0x3000 || c == 0x200B; }

int text_is_rtl(const char *utf8)
{
    uint32_t *cp;
    int n = utf8_decode(utf8, &cp);
    int rtl = 0;
    for (int i = 0; i < n; i++) {
        FriBidiCharType t = fribidi_get_bidi_type(cp[i]);
        if (FRIBIDI_IS_LETTER(t)) {
            rtl = FRIBIDI_IS_RTL(t) ? 1 : 0;
            break;
        }
    }
    free(cp);
    return rtl;
}

/* --------------------------------------------------------------- layout */

typedef struct {
    uint32_t gid;
    int x, y; /* 26.6, relative to the line's pen origin */
} pglyph;

typedef struct {
    int g0, ng;
    int width; /* pixels */
    uint8_t rtl;
    uint8_t para_start;
} line_t;

struct text_layout {
    line_t *lines;
    int nlines, lcap;
    pglyph *glyphs;
    int nglyphs, gcap;
    int size, style;
    int lh, asc;
    int para_gap;
    int max_lines;
    int truncated;
};

static line_t *add_line(text_layout_t *l)
{
    if (l->nlines == l->lcap) {
        int cap = l->lcap ? l->lcap * 2 : 16;
        line_t *n = realloc(l->lines, sizeof(line_t) * cap);
        if (!n)
            return NULL;
        l->lines = n;
        l->lcap = cap;
    }
    line_t *ln = &l->lines[l->nlines++];
    memset(ln, 0, sizeof(*ln));
    ln->g0 = l->nglyphs;
    return ln;
}

static pglyph *add_glyphs(text_layout_t *l, int count)
{
    if (l->nglyphs + count > l->gcap) {
        int cap = l->gcap ? l->gcap : 256;
        while (cap < l->nglyphs + count)
            cap *= 2;
        pglyph *n = realloc(l->glyphs, sizeof(pglyph) * cap);
        if (!n)
            return NULL;
        l->glyphs = n;
        l->gcap = cap;
    }
    pglyph *g = &l->glyphs[l->nglyphs];
    l->nglyphs += count;
    return g;
}

/* Shapes text[a,b) (with the whole text as context) in one direction. */
static void shape(const text_layout_t *l, const uint32_t *text, int textlen, int a, int b, int rtl)
{
    hb_buffer_clear_contents(hbbuf);
    hb_buffer_add_utf32(hbbuf, text, textlen, (unsigned)a, b - a);
    hb_buffer_set_direction(hbbuf, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    hb_buffer_guess_segment_properties(hbbuf);
    hb_shape(get_hbfont(l->style, l->size), hbbuf, NULL, 0);
}

/* Fills adv[i] with the advance (26.6) contributed by code point i. */
static void measure(const text_layout_t *l, const uint32_t *text, int n, const FriBidiLevel *levels,
                    int *adv)
{
    memset(adv, 0, sizeof(int) * n);
    int a = 0;
    while (a < n) {
        int b = a + 1;
        while (b < n && levels[b] == levels[a])
            b++;
        shape(l, text, n, a, b, levels[a] & 1);
        unsigned gn;
        hb_glyph_info_t *info = hb_buffer_get_glyph_infos(hbbuf, &gn);
        hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(hbbuf, &gn);
        for (unsigned i = 0; i < gn; i++)
            adv[info[i].cluster] += pos[i].x_advance;
        a = b;
    }
}

typedef struct {
    int a, b;
    FriBidiLevel level;
} segment_t;

/* Emits one line made of text[s,e) in visual order. */
static int emit_line(text_layout_t *l, const uint32_t *text, int textlen, int s, int e,
                     const FriBidiLevel *levels, int rtl, int para_start)
{
    /* Trailing spaces are not drawn (rule L1: they would sit at the line end). */
    while (e > s && is_space(text[e - 1]))
        e--;

    line_t *ln = add_line(l);
    if (!ln)
        return -1;
    ln->rtl = (uint8_t)rtl;
    ln->para_start = (uint8_t)para_start;
    if (e <= s)
        return 0;

    /* Split into runs of equal embedding level (logical order). */
    int nseg = 0, segcap = 8;
    segment_t *seg = malloc(sizeof(segment_t) * segcap);
    if (!seg)
        return -1;
    for (int a = s; a < e;) {
        int b = a + 1;
        while (b < e && levels[b] == levels[a])
            b++;
        if (nseg == segcap) {
            segcap *= 2;
            segment_t *ns = realloc(seg, sizeof(segment_t) * segcap);
            if (!ns) {
                free(seg);
                return -1;
            }
            seg = ns;
        }
        seg[nseg].a = a;
        seg[nseg].b = b;
        seg[nseg].level = levels[a];
        nseg++;
        a = b;
    }

    /* Rule L2: reverse runs at each level from the highest to the lowest odd. */
    int maxl = 0, minodd = 255;
    for (int i = 0; i < nseg; i++) {
        if (seg[i].level > maxl)
            maxl = seg[i].level;
        if ((seg[i].level & 1) && seg[i].level < minodd)
            minodd = seg[i].level;
    }
    for (int lev = maxl; lev >= minodd && lev > 0; lev--) {
        for (int i = 0; i < nseg;) {
            if (seg[i].level < lev) {
                i++;
                continue;
            }
            int j = i;
            while (j < nseg && seg[j].level >= lev)
                j++;
            for (int p = i, q = j - 1; p < q; p++, q--) {
                segment_t t = seg[p];
                seg[p] = seg[q];
                seg[q] = t;
            }
            i = j;
        }
    }

    /* Shape each run and place its glyphs left to right. */
    int pen = 0;
    for (int i = 0; i < nseg; i++) {
        shape(l, text, textlen, seg[i].a, seg[i].b, seg[i].level & 1);
        unsigned gn;
        hb_glyph_info_t *info = hb_buffer_get_glyph_infos(hbbuf, &gn);
        hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(hbbuf, &gn);
        pglyph *g = add_glyphs(l, (int)gn);
        if (!g) {
            free(seg);
            return -1;
        }
        ln = &l->lines[l->nlines - 1]; /* add_glyphs does not move lines, but be safe */
        for (unsigned k = 0; k < gn; k++) {
            g[k].gid = info[k].codepoint;
            g[k].x = pen + pos[k].x_offset;
            g[k].y = pos[k].y_offset;
            pen += pos[k].x_advance;
        }
        ln->ng += (int)gn;
    }
    ln->width = (pen + 63) >> 6;
    free(seg);
    return 0;
}

static int resolve_levels(const uint32_t *cp, int n, text_dir_t dir, FriBidiLevel *levels, int *rtl)
{
    FriBidiCharType *types = malloc(sizeof(FriBidiCharType) * (n ? n : 1));
    if (!types)
        return -1;
    fribidi_get_bidi_types(cp, n, types);
    FriBidiParType pbase = dir == TDIR_RTL ? FRIBIDI_PAR_RTL : dir == TDIR_LTR ? FRIBIDI_PAR_LTR : FRIBIDI_PAR_ON;
    FriBidiLevel ok = fribidi_get_par_embedding_levels(types, n, &pbase, levels);
    free(types);
    if (!ok)
        memset(levels, dir == TDIR_RTL ? 1 : 0, (size_t)n);
    *rtl = dir == TDIR_RTL || (dir == TDIR_AUTO && FRIBIDI_IS_RTL(pbase));
    return 0;
}

/* Emits the final line of a truncated layout: text[s,e) + "…". */
static void emit_ellipsis_line(text_layout_t *l, const uint32_t *cp, int s, int e, int rtl, int para_start)
{
    int n = e - s;
    uint32_t *t = malloc(sizeof(uint32_t) * (n + 1));
    FriBidiLevel *lev = malloc(n + 1);
    if (!t || !lev) {
        free(t);
        free(lev);
        return;
    }
    memcpy(t, cp + s, sizeof(uint32_t) * n);
    while (n > 0 && is_space(t[n - 1]))
        n--;
    t[n++] = 0x2026;
    int r;
    resolve_levels(t, n, rtl ? TDIR_RTL : TDIR_LTR, lev, &r);
    emit_line(l, t, n, 0, n, lev, rtl, para_start);
    free(t);
    free(lev);
}

static int layout_paragraph(text_layout_t *l, const uint32_t *cp, int n, int width, text_dir_t dir,
                            int more_after)
{
    if (n == 0) {
        line_t *ln = add_line(l);
        if (ln) {
            ln->para_start = 1;
            ln->rtl = dir == TDIR_RTL;
        }
        return 0;
    }

    FriBidiLevel *levels = malloc(n);
    int *adv = malloc(sizeof(int) * n);
    if (!levels || !adv) {
        free(levels);
        free(adv);
        return -1;
    }
    int rtl;
    resolve_levels(cp, n, dir, levels, &rtl);
    measure(l, cp, n, levels, adv);

    const int W = width * 64;
    int ell_w = 0;
    if (l->max_lines > 0) {
        uint32_t e = 0x2026;
        FriBidiLevel lv = 0;
        int a;
        measure(l, &e, 1, &lv, &a);
        ell_w = a;
    }

    int start = 0, first = 1;
    while (start < n) {
        int w = 0, i = start, last_brk = -1;
        while (i < n) {
            if (!is_space(cp[i]) && w + adv[i] > W && i > start)
                break;
            w += adv[i];
            if (is_space(cp[i]) || cp[i] == '-' || cp[i] == 0x2014 || cp[i] == '/')
                last_brk = i + 1;
            i++;
        }
        int end = i >= n ? n : (last_brk > start ? last_brk : i);

        int is_last_allowed = l->max_lines > 0 && l->nlines == l->max_lines - 1;
        if (is_last_allowed && (end < n || more_after)) {
            /* Truncate: shrink this line until it fits with the ellipsis. */
            int e2 = n, sum = 0;
            for (int k = start; k < n; k++) {
                if (sum + adv[k] + ell_w > W) {
                    e2 = k;
                    break;
                }
                sum += adv[k];
            }
            /* Prefer cutting at a word boundary when one is reasonably close. */
            for (int k = e2; k > start + (e2 - start) / 2; k--)
                if (is_space(cp[k - 1])) {
                    e2 = k;
                    break;
                }
            emit_ellipsis_line(l, cp, start, e2, rtl, first);
            l->truncated = 1;
            break;
        }

        emit_line(l, cp, n, start, end, levels, rtl, first);
        first = 0;
        start = end;
        while (start < n && is_space(cp[start]))
            start++;
        if (l->max_lines > 0 && l->nlines >= l->max_lines)
            break;
    }
    free(levels);
    free(adv);
    return 0;
}

text_layout_t *text_layout(const char *utf8, int size, font_style_t style, int width, int max_lines,
                           text_dir_t dir, int line_spacing)
{
    text_layout_t *l = calloc(1, sizeof(*l));
    if (!l)
        return NULL;
    l->size = size;
    l->style = style;
    l->max_lines = max_lines;
    l->asc = text_ascent(size);
    l->lh = text_line_height(size) * (line_spacing > 0 ? line_spacing : 100) / 100;
    if (width < 1)
        width = 1;

    uint32_t *cp;
    int n = utf8_decode(utf8 ? utf8 : "", &cp);
    if (!cp) {
        free(l);
        return NULL;
    }
    int p = 0;
    while (p <= n) {
        int q = p;
        while (q < n && cp[q] != '\n')
            q++;
        layout_paragraph(l, cp + p, q - p, width, dir, q < n);
        if (l->truncated || (max_lines > 0 && l->nlines >= max_lines))
            break;
        p = q + 1;
    }
    free(cp);
    return l;
}

void text_layout_free(text_layout_t *l)
{
    if (!l)
        return;
    free(l->lines);
    free(l->glyphs);
    free(l);
}

int text_layout_lines(const text_layout_t *l) { return l ? l->nlines : 0; }

void text_layout_set_paragraph_gap(text_layout_t *l, int gap) { l->para_gap = gap; }

int text_layout_line_rtl(const text_layout_t *l, int i) { return l->lines[i].rtl; }

int text_layout_line_height(const text_layout_t *l, int i)
{
    return l->lh + (i > 0 && l->lines[i].para_start ? l->para_gap : 0);
}

int text_layout_height(const text_layout_t *l, int from, int count)
{
    int h = 0;
    for (int i = from; i < from + count && i < l->nlines; i++)
        h += l->lh + (i > from && l->lines[i].para_start ? l->para_gap : 0);
    return h;
}

int text_draw(const text_layout_t *l, int from, int count, int x, int y, int width, text_align_t align,
              uint8_t color)
{
    /* Centre the font's ascent+descent inside the (possibly taller) line box. */
    int extra = l->lh - text_line_height(l->size);
    for (int i = from; i < from + count && i < l->nlines; i++) {
        const line_t *ln = &l->lines[i];
        if (i > from && ln->para_start)
            y += l->para_gap;
        int x0;
        text_align_t a = align;
        if (a == TALIGN_START)
            a = ln->rtl ? TALIGN_RIGHT : TALIGN_LEFT;
        if (a == TALIGN_RIGHT)
            x0 = x + width - ln->width;
        else if (a == TALIGN_CENTER)
            x0 = x + (width - ln->width) / 2;
        else
            x0 = x;
        int baseline = y + extra / 2 + l->asc;
        for (int k = 0; k < ln->ng; k++) {
            const pglyph *g = &l->glyphs[ln->g0 + k];
            const glyph_entry *ge = get_glyph(l->style, l->size, g->gid);
            if (!ge || !ge->mask)
                continue;
            int gx = x0 + ((g->x + 32) >> 6) + ge->left;
            int gy = baseline - ((g->y + 32) >> 6) - ge->top;
            gfx_blend_mask(gx, gy, ge->mask, ge->w, ge->h, ge->w, color);
        }
        y += l->lh;
    }
    return y;
}

int text_width(const char *utf8, int size, font_style_t style)
{
    text_layout_t *l = text_layout(utf8, size, style, 1 << 20, 1, TDIR_AUTO, 100);
    int w = l && l->nlines ? l->lines[0].width : 0;
    text_layout_free(l);
    return w;
}

int text_draw_simple(const char *utf8, int size, font_style_t style, int x, int y, int width,
                     int max_lines, text_align_t align, uint8_t color)
{
    return text_draw_dir(utf8, size, style, x, y, width, max_lines, align, color, TDIR_AUTO);
}

int text_draw_dir(const char *utf8, int size, font_style_t style, int x, int y, int width, int max_lines,
                  text_align_t align, uint8_t color, text_dir_t dir)
{
    text_layout_t *l = text_layout(utf8, size, style, width, max_lines, dir, 100);
    if (!l)
        return 0;
    int h = text_layout_height(l, 0, l->nlines);
    text_draw(l, 0, l->nlines, x, y, width, align, color);
    text_layout_free(l);
    return h;
}
