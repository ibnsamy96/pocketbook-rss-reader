#include "text.h"

#include "gfx.h"

#include <fribidi.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <hb.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ fonts */

/* Font roles, each with a regular and a bold face:
 *   MAIN      the font the user chose (empty when the default is used)
 *   FALLBACK  Automatic's font (fonts_apply): always loaded, draws whatever
 *             the main font has no glyphs for
 *   PREVIEW   a font shown in the font list, loaded only while drawing it
 *   BRAND     the app's name in Latin letters (Literata), and
 *   BRAND_AR  in Arabic (Rakkas): used only inside text_brand_begin/end
 * A face id ("fid") is role * TFONT_COUNT + style. */
enum { ROLE_MAIN = 0, ROLE_FALLBACK = 1, ROLE_PREVIEW = 2, ROLE_BRAND = 3, ROLE_BRAND_AR = 4, ROLE_COUNT };
#define NFID (ROLE_COUNT * TFONT_COUNT)
/* Text sinks (the PDF) keep one slot per face id. */
typedef char nfid_fits_sinks[NFID <= TEXT_MAX_FACES ? 1 : -1];

typedef struct {
    FT_Face ft;
    int ft_size; /* pixel size currently set on ft */
    hb_blob_t *blob;
    hb_face_t *hbface;
    unsigned upem;
    int synth_bold; /* no bold file: the regular outlines are thickened */
} font_t;

/* Synthetic bold strength, as a fraction of the em (FreeType uses 1/24). */
#define SYNTH_BOLD 0.04f


static FT_Library ftlib;
static font_t fonts[NFID];
static hb_buffer_t *hbbuf;
/* Role used as the primary font: MAIN, FALLBACK (no font chosen) or PREVIEW. */
static int primary_role = ROLE_FALLBACK;
static int saved_primary_role = ROLE_FALLBACK;
/* Role that draws what the primary role lacks: FALLBACK, except for the
 * app's name (text_brand_begin). */
static int fallback_role = ROLE_FALLBACK;

static int fid_of(int role, int style) { return role * TFONT_COUNT + style; }

/* Small cache of HarfBuzz fonts per (face, size). */
#define HBFONT_CACHE 24
static struct {
    int fid, size;
    hb_font_t *font;
} hbfonts[HBFONT_CACHE];
static int hbfonts_n;

static hb_font_t *get_hbfont(int fid, int size)
{
    for (int i = 0; i < hbfonts_n; i++)
        if (hbfonts[i].fid == fid && hbfonts[i].size == size)
            return hbfonts[i].font;
    if (hbfonts_n == HBFONT_CACHE) {
        hb_font_destroy(hbfonts[0].font);
        memmove(&hbfonts[0], &hbfonts[1], sizeof(hbfonts[0]) * (HBFONT_CACHE - 1));
        hbfonts_n--;
    }
    hb_font_t *f = hb_font_create(fonts[fid].hbface);
    /* 1 em = size px, positions in 26.6 fixed point. */
    hb_font_set_scale(f, size * 64, size * 64);
    if (fonts[fid].synth_bold)
        hb_font_set_synthetic_bold(f, SYNTH_BOLD, SYNTH_BOLD, 0);
    hbfonts[hbfonts_n].fid = fid;
    hbfonts[hbfonts_n].size = size;
    hbfonts[hbfonts_n].font = f;
    hbfonts_n++;
    return f;
}

static void hbfonts_forget(int fid)
{
    int k = 0;
    for (int i = 0; i < hbfonts_n; i++) {
        if (hbfonts[i].fid == fid)
            hb_font_destroy(hbfonts[i].font);
        else
            hbfonts[k++] = hbfonts[i];
    }
    hbfonts_n = k;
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
    uint8_t fid;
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

/* Drops cached glyphs of one face (fid >= 0) or all of them (fid < 0). */
static void gcache_drop(int fid)
{
    for (int i = 0; i < GCACHE_BUCKETS; i++) {
        glyph_entry **pp = &gcache[i];
        while (*pp) {
            glyph_entry *e = *pp;
            if (fid < 0 || e->fid == fid) {
                *pp = e->next;
                gcache_bytes -= sizeof(*e) + (size_t)e->w * e->h;
                free(e->mask);
                free(e);
            } else {
                pp = &e->next;
            }
        }
    }
    if (fid < 0)
        gcache_bytes = 0;
}

static const glyph_entry *get_glyph(int fid, int size, uint32_t gid)
{
    unsigned h = (gid * 2654435761u ^ (unsigned)size * 40503u ^ (unsigned)fid * 977u) % GCACHE_BUCKETS;
    for (glyph_entry *e = gcache[h]; e; e = e->next)
        if (e->gid == gid && e->size == size && e->fid == fid)
            return e;

    font_t *f = &fonts[fid];
    if (!f->ft)
        return NULL;
    ft_set_size(f, size);
    if (FT_Load_Glyph(f->ft, gid, FT_LOAD_DEFAULT | FT_LOAD_TARGET_LIGHT))
        return NULL;
    if (f->synth_bold && f->ft->glyph->format == FT_GLYPH_FORMAT_OUTLINE) {
        FT_Pos str = (FT_Pos)(SYNTH_BOLD * size * 64);
        FT_Outline_EmboldenXY(&f->ft->glyph->outline, str, str);
    }
    if (FT_Render_Glyph(f->ft->glyph, FT_RENDER_MODE_NORMAL))
        return NULL;
    FT_Bitmap *bm = &f->ft->glyph->bitmap;

    if (gcache_bytes > GCACHE_MAX_BYTES)
        gcache_drop(-1);

    glyph_entry *e = calloc(1, sizeof(*e));
    if (!e)
        return NULL;
    e->gid = gid;
    e->size = (uint16_t)size;
    e->fid = (uint8_t)fid;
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

static void font_free(font_t *f)
{
    if (f->ft)
        FT_Done_Face(f->ft);
    if (f->hbface)
        hb_face_destroy(f->hbface);
    if (f->blob)
        hb_blob_destroy(f->blob);
    memset(f, 0, sizeof(*f));
}

/* Loads a TTF/OTF file into f (left untouched on failure). */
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

    font_t n;
    memset(&n, 0, sizeof(n));
    if (FT_New_Memory_Face(ftlib, (const FT_Byte *)data, len, 0, &n.ft) ||
        FT_Select_Charmap(n.ft, FT_ENCODING_UNICODE)) {
        if (n.ft)
            FT_Done_Face(n.ft);
        free(data);
        return -1;
    }
    /* HarfBuzz and FreeType share the same memory; the blob owns it. */
    n.blob = hb_blob_create(data, (unsigned)len, HB_MEMORY_MODE_READONLY, data, free);
    n.hbface = hb_face_create(n.blob, 0);
    n.upem = hb_face_get_upem(n.hbface);
    *f = n;
    return 0;
}

/* Makes dst a synthetic bold copy of src, sharing its memory. */
static int share_font(font_t *dst, const font_t *src)
{
    unsigned len;
    const char *data = hb_blob_get_data(src->blob, &len);
    font_t n;
    memset(&n, 0, sizeof(n));
    if (FT_New_Memory_Face(ftlib, (const FT_Byte *)data, (FT_Long)len, 0, &n.ft) ||
        FT_Select_Charmap(n.ft, FT_ENCODING_UNICODE)) {
        if (n.ft)
            FT_Done_Face(n.ft);
        return -1;
    }
    n.blob = hb_blob_reference(src->blob);
    n.hbface = hb_face_reference(src->hbface);
    n.upem = src->upem;
    n.synth_bold = 1;
    *dst = n;
    return 0;
}

static void role_free(int role)
{
    for (int s = 0; s < TFONT_COUNT; s++) {
        int fid = fid_of(role, s);
        gcache_drop(fid);
        hbfonts_forget(fid);
        font_free(&fonts[fid]);
    }
}

/* Loads a role's faces; bold may be NULL. Returns 0, or -1 (role empty). */
static int role_load(int role, const char *regular, const char *bold)
{
    role_free(role);
    font_t *r = &fonts[fid_of(role, TFONT_REGULAR)], *b = &fonts[fid_of(role, TFONT_BOLD)];
    if (load_font(r, regular))
        return -1;
    if ((bold && *bold && load_font(b, bold) == 0) || share_font(b, r) == 0)
        return 0;
    font_free(r);
    return -1;
}

static char *auto_regular, *auto_bold; /* main font of Automatic, or NULL */

int text_init(void)
{
    if (FT_Init_FreeType(&ftlib))
        return -1;
    for (int i = 0; i < 256; i++) {
        double v = pow(i / 255.0, 0.75) * 255.0;
        coverage_lut[i] = (uint8_t)(v > 255 ? 255 : v + 0.5);
    }
    primary_role = saved_primary_role = ROLE_FALLBACK;
    hbbuf = hb_buffer_create();
    return 0;
}

int text_ready(void) { return fonts[fid_of(ROLE_FALLBACK, TFONT_REGULAR)].ft != NULL; }

static int same_path(const char *a, const char *b) { return (!a && !b) || (a && b && !strcmp(a, b)); }

static char *fallback_regular, *fallback_bold;

int text_set_fallback(const char *regular, const char *bold)
{
    if (!regular || !*regular)
        return -1;
    if (text_ready() && same_path(regular, fallback_regular) && same_path(bold, fallback_bold))
        return 0;
    if (role_load(ROLE_FALLBACK, regular, bold)) {
        fprintf(stderr, "text: cannot load font %s\n", regular);
        return -1;
    }
    free(fallback_regular);
    free(fallback_bold);
    fallback_regular = strdup(regular);
    fallback_bold = bold ? strdup(bold) : NULL;
    return 0;
}

void text_set_auto_main(const char *regular, const char *bold)
{
    free(auto_regular);
    free(auto_bold);
    auto_regular = regular && *regular ? strdup(regular) : NULL;
    auto_bold = auto_regular && bold && *bold ? strdup(bold) : NULL;
}

/* Automatic as the main font: the auto main font, or the fallback alone. */
static void use_auto(void)
{
    if (auto_regular && role_load(ROLE_MAIN, auto_regular, auto_bold) == 0) {
        primary_role = saved_primary_role = ROLE_MAIN;
        return;
    }
    role_free(ROLE_MAIN);
    primary_role = saved_primary_role = ROLE_FALLBACK;
}

int text_set_font(const char *regular, const char *bold)
{
    if (!regular || !*regular) {
        use_auto();
        return 0;
    }
    if (role_load(ROLE_MAIN, regular, bold)) {
        fprintf(stderr, "text: cannot load font %s\n", regular);
        use_auto();
        return -1;
    }
    primary_role = saved_primary_role = ROLE_MAIN;
    return 0;
}

int text_preview_begin(const char *regular) { return text_temp_font_begin(regular, NULL); }

int text_temp_font_begin(const char *regular, const char *bold)
{
    if (primary_role != ROLE_PREVIEW)
        saved_primary_role = primary_role;
    if (!regular) { /* Automatic */
        regular = auto_regular;
        bold = auto_bold;
        if (!regular) {
            primary_role = ROLE_FALLBACK;
            return 0;
        }
    }
    if (role_load(ROLE_PREVIEW, regular, bold)) {
        primary_role = saved_primary_role;
        return -1;
    }
    primary_role = ROLE_PREVIEW;
    return 0;
}

void text_preview_end(void)
{
    primary_role = saved_primary_role;
    role_free(ROLE_PREVIEW);
}

static int paused_role = -1;

void text_temp_font_pause(int pause)
{
    if (pause && paused_role < 0) {
        paused_role = primary_role;
        primary_role = saved_primary_role;
    } else if (!pause && paused_role >= 0) {
        primary_role = paused_role;
        paused_role = -1;
    }
}

static char *brand_latin, *brand_arabic;
static int brand_open, brand_saved_primary, brand_saved_fallback;

int text_set_brand(const char *latin, const char *arabic)
{
    if (!latin || !arabic)
        return -1;
    if (same_path(latin, brand_latin) && same_path(arabic, brand_arabic) &&
        fonts[fid_of(ROLE_BRAND, TFONT_REGULAR)].ft && fonts[fid_of(ROLE_BRAND_AR, TFONT_REGULAR)].ft)
        return 0;
    free(brand_latin);
    free(brand_arabic);
    brand_latin = brand_arabic = NULL;
    if (role_load(ROLE_BRAND, latin, NULL) || role_load(ROLE_BRAND_AR, arabic, NULL)) {
        fprintf(stderr, "text: cannot load the name's fonts %s, %s\n", latin, arabic);
        role_free(ROLE_BRAND);
        role_free(ROLE_BRAND_AR);
        return -1;
    }
    brand_latin = strdup(latin);
    brand_arabic = strdup(arabic);
    return 0;
}

int text_brand_begin(text_brand_t which)
{
    if (brand_open || !fonts[fid_of(ROLE_BRAND, TFONT_REGULAR)].ft || !fonts[fid_of(ROLE_BRAND_AR, TFONT_REGULAR)].ft)
        return -1;
    brand_open = 1;
    brand_saved_primary = primary_role;
    brand_saved_fallback = fallback_role;
    /* One font alone keeps the line metrics to that font's. */
    primary_role = which == TBRAND_ARABIC ? ROLE_BRAND_AR : ROLE_BRAND;
    fallback_role = which == TBRAND_LATIN ? ROLE_BRAND : ROLE_BRAND_AR;
    return 0;
}

void text_brand_end(void)
{
    if (!brand_open)
        return;
    brand_open = 0;
    primary_role = brand_saved_primary;
    fallback_role = brand_saved_fallback;
}

const unsigned char *text_face_data(int face, size_t *len, int *synth_bold)
{
    if (face < 0 || face >= NFID || !fonts[face].blob)
        return NULL;
    unsigned n;
    const char *d = hb_blob_get_data(fonts[face].blob, &n);
    *len = n;
    *synth_bold = fonts[face].synth_bold;
    return (const unsigned char *)d;
}

int text_face_metrics(int face, int *upem, int *ascender, int *descender, int bbox[4])
{
    if (face < 0 || face >= NFID || !fonts[face].ft)
        return -1;
    FT_Face f = fonts[face].ft;
    *upem = f->units_per_EM;
    *ascender = f->ascender;
    *descender = f->descender;
    bbox[0] = (int)f->bbox.xMin;
    bbox[1] = (int)f->bbox.yMin;
    bbox[2] = (int)f->bbox.xMax;
    bbox[3] = (int)f->bbox.yMax;
    return 0;
}

int text_glyph_advance(int face, uint32_t gid)
{
    if (face < 0 || face >= NFID || !fonts[face].hbface)
        return 0;
    /* At size = upem, advances in 26.6 are font units * 64. */
    hb_font_t *f = get_hbfont(face, (int)fonts[face].upem);
    return (int)((hb_font_get_glyph_h_advance(f, gid) + 32) >> 6);
}

float text_synth_bold_strength(void) { return SYNTH_BOLD; }

void text_shutdown(void)
{
    gcache_drop(-1);
    for (int i = 0; i < hbfonts_n; i++)
        hb_font_destroy(hbfonts[i].font);
    hbfonts_n = 0;
    for (int i = 0; i < NFID; i++)
        font_free(&fonts[i]);
    primary_role = saved_primary_role = ROLE_FALLBACK;
    fallback_role = ROLE_FALLBACK;
    brand_open = 0;
    text_set_auto_main(NULL, NULL);
    free(fallback_regular);
    free(fallback_bold);
    fallback_regular = fallback_bold = NULL;
    free(brand_latin);
    free(brand_arabic);
    brand_latin = brand_arabic = NULL;
    if (hbbuf)
        hb_buffer_destroy(hbbuf);
    hbbuf = NULL;
    FT_Done_FreeType(ftlib);
}

/* Line metrics cover both the primary and the fallback font, so text drawn
 * with either always fits the line. */
int text_ascent(int size)
{
    int best = 0;
    for (int r = 0; r < 2; r++) {
        FT_Face f = fonts[fid_of(r ? fallback_role : primary_role, TFONT_REGULAR)].ft;
        int v = (int)ceil((double)f->ascender * size / f->units_per_EM);
        if (v > best)
            best = v;
    }
    return best;
}

static int descent(int size)
{
    int best = 0;
    for (int r = 0; r < 2; r++) {
        FT_Face f = fonts[fid_of(r ? fallback_role : primary_role, TFONT_REGULAR)].ft;
        int v = (int)ceil((double)-f->descender * size / f->units_per_EM);
        if (v > best)
            best = v;
    }
    return best;
}

int text_line_height(int size) { return text_ascent(size) + descent(size); }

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
    int cu;   /* the characters this glyph stands for: chars[cu, cu+cn) */
    uint8_t cn;
    uint8_t fid;
    uint8_t sc; /* characters of its cluster in the source text */
    int so;     /* source offset of its cluster (in the text given to text_layout) */
} pglyph;

typedef struct {
    int g0, ng;
    int width; /* pixels */
    int tu, tn; /* the line's text in logical order: chars[tu, tu+tn) */
    int so, sn; /* the same text in the source: [so, so+sn) */
    uint8_t rtl;
    uint8_t para_start;
} line_t;

struct text_layout {
    line_t *lines;
    int nlines, lcap;
    pglyph *glyphs;
    int nglyphs, gcap;
    uint32_t *chars; /* text kept for text sinks (PDF: copy and search) */
    int nchars, ccap;
    int size, style;
    int lh, asc;
    int para_gap;
    int max_lines;
    int truncated;
    int nsrc;           /* code points in the source text */
    int letter, word;   /* extra advance (26.6) after letters / spaces */
    int justify;        /* stretch every line but a paragraph's last */
    int width64;        /* layout width (26.6) */
};

/* Scripts whose letters join (Arabic): letter spacing would break them. */
static int joins(uint32_t c)
{
    return (c >= 0x0600 && c <= 0x06FF) || (c >= 0x0750 && c <= 0x077F) || (c >= 0x08A0 && c <= 0x08FF) ||
           (c >= 0xFB50 && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF);
}

/* Extra advance after code point c. */
static int extra_after(const text_layout_t *l, uint32_t c)
{
    if (c == ' ' || c == 0xA0)
        return l->word;
    if (l->letter && !joins(c) && c > ' ')
        return l->letter;
    return 0;
}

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

/* Appends code points to the layout's text; returns their offset or -1. */
static int add_chars(text_layout_t *l, const uint32_t *cp, int n)
{
    if (n <= 0)
        return l->nchars;
    if (l->nchars + n > l->ccap) {
        int cap = l->ccap ? l->ccap : 256;
        while (cap < l->nchars + n)
            cap *= 2;
        uint32_t *nc = realloc(l->chars, sizeof(uint32_t) * (size_t)cap);
        if (!nc)
            return -1;
        l->chars = nc;
        l->ccap = cap;
    }
    memcpy(l->chars + l->nchars, cp, sizeof(uint32_t) * (size_t)n);
    l->nchars += n;
    return l->nchars - n;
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

/* Shapes text[a,b) (with the whole text as context) in one direction, with
 * the given font role. */
static void shape(const text_layout_t *l, const uint32_t *text, int textlen, int a, int b, int rtl, int role)
{
    hb_buffer_clear_contents(hbbuf);
    hb_buffer_add_utf32(hbbuf, text, textlen, (unsigned)a, b - a);
    hb_buffer_set_direction(hbbuf, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    hb_buffer_guess_segment_properties(hbbuf);
    hb_shape(get_hbfont(fid_of(role, l->style), l->size), hbbuf, NULL, 0);
}

/* Characters that need no glyph of their own (spaces, bidi and joining
 * controls): they never force a fallback. */
static int is_ignorable(uint32_t c)
{
    return c == ' ' || c == 0xA0 || c == 0xAD || c == 0x061C || c == 0x3000 || c == 0xFEFF ||
           (c >= 0x2000 && c <= 0x200F) || (c >= 0x2028 && c <= 0x202F) || (c >= 0x2060 && c <= 0x206F);
}

static int weak_script(hb_script_t sc)
{
    return sc == HB_SCRIPT_COMMON || sc == HB_SCRIPT_INHERITED || sc == HB_SCRIPT_UNKNOWN;
}

/* Chooses a font role for every code point. Text is split into script runs
 * (spaces, digits, punctuation and marks join the run they sit in); a run
 * uses the primary font only if it has a glyph for every character of the
 * run, otherwise the fallback font. So an Arabic word is always drawn with
 * one font and its letters keep joining. */
static void assign_fonts(const uint32_t *cp, int n, int style, uint8_t *role)
{
    if (primary_role == fallback_role) {
        memset(role, (uint8_t)fallback_role, (size_t)n);
        return;
    }
    FT_Face pf = fonts[fid_of(primary_role, style)].ft;
    hb_unicode_funcs_t *uf = hb_unicode_funcs_get_default();
    /* Resolve weak scripts: to the previous strong script, or the next one
     * at the start of the text. */
    hb_script_t prev = HB_SCRIPT_UNKNOWN;
    hb_script_t *sc = malloc(sizeof(hb_script_t) * (n ? n : 1));
    if (!sc) {
        memset(role, (uint8_t)primary_role, (size_t)n);
        return;
    }
    for (int i = 0; i < n; i++) {
        hb_script_t s = hb_unicode_script(uf, cp[i]);
        if (weak_script(s))
            s = prev;
        else
            prev = s;
        sc[i] = s;
    }
    for (int i = 0; i < n && sc[i] == HB_SCRIPT_UNKNOWN; i++) {
        int j = i;
        while (j < n && sc[j] == HB_SCRIPT_UNKNOWN)
            j++;
        hb_script_t next = j < n ? sc[j] : HB_SCRIPT_COMMON;
        for (int k = i; k < j; k++)
            sc[k] = next;
        break;
    }
    for (int a = 0; a < n;) {
        int b = a + 1;
        while (b < n && sc[b] == sc[a])
            b++;
        int covered = 1;
        for (int i = a; i < b && covered; i++)
            if (!is_ignorable(cp[i]) && FT_Get_Char_Index(pf, cp[i]) == 0)
                covered = 0;
        memset(role + a, covered ? primary_role : fallback_role, (size_t)(b - a));
        a = b;
    }
    free(sc);
}

/* Fills adv[i] with the advance (26.6) contributed by code point i. */
static void measure(const text_layout_t *l, const uint32_t *text, int n, const FriBidiLevel *levels,
                    const uint8_t *roles, int *adv)
{
    memset(adv, 0, sizeof(int) * n);
    int a = 0;
    while (a < n) {
        int b = a + 1;
        while (b < n && levels[b] == levels[a] && roles[b] == roles[a])
            b++;
        shape(l, text, n, a, b, levels[a] & 1, roles[a]);
        unsigned gn;
        hb_glyph_info_t *info = hb_buffer_get_glyph_infos(hbbuf, &gn);
        hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(hbbuf, &gn);
        for (unsigned i = 0; i < gn; i++)
            adv[info[i].cluster] += pos[i].x_advance;
        a = b;
    }
    if (l->letter || l->word)
        for (int k = 0; k < n; k++)
            adv[k] += extra_after(l, text[k]);
}

typedef struct {
    int a, b;
    FriBidiLevel level;
    uint8_t role;
} segment_t;

/* Emits one line made of text[s,e) in visual order. */
static int emit_line(text_layout_t *l, const uint32_t *text, int textlen, int s, int e,
                     const FriBidiLevel *levels, const uint8_t *roles, int rtl, int para_start, int base,
                     int last)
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
    int tu = add_chars(l, text + s, e - s);
    ln = &l->lines[l->nlines - 1];
    if (tu >= 0) {
        ln->tu = tu;
        ln->tn = e - s;
    }
    ln->so = base + s;
    ln->sn = e - s;
    /* Justification: the room left, shared by the spaces of the line. */
    int stretch = 0;
    if (l->justify && !last) {
        int natural = 0, spaces = 0;
        int *adv = malloc(sizeof(int) * (size_t)(e - s));
        if (adv) {
            measure(l, text + s, e - s, levels + s, roles + s, adv);
            for (int k = 0; k < e - s; k++) {
                natural += adv[k];
                spaces += text[s + k] == ' ';
            }
            free(adv);
        }
        int room = l->width64 - natural;
        if (spaces && room > 0 && room / spaces < l->size * 64)
            stretch = room / spaces;
    }

    /* Split into runs of equal embedding level and font (logical order). */
    int nseg = 0, segcap = 8;
    segment_t *seg = malloc(sizeof(segment_t) * segcap);
    if (!seg)
        return -1;
    for (int a = s; a < e;) {
        int b = a + 1;
        while (b < e && levels[b] == levels[a] && roles[b] == roles[a])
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
        seg[nseg].role = roles[a];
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
        shape(l, text, textlen, seg[i].a, seg[i].b, seg[i].level & 1, seg[i].role);
        int fid = fid_of(seg[i].role, l->style);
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
            g[k].fid = (uint8_t)fid;
            g[k].x = pen + pos[k].x_offset;
            g[k].y = pos[k].y_offset;
            pen += pos[k].x_advance;
            /* Characters of the glyph's cluster (given to its first glyph). */
            unsigned c = info[k].cluster, next = (unsigned)seg[i].b;
            for (unsigned j = 0; j < gn; j++)
                if (info[j].cluster > c && info[j].cluster < next)
                    next = info[j].cluster;
            g[k].so = base + (int)c;
            g[k].sc = (uint8_t)(next - c < 255 ? next - c : 255);
            /* Spacing after the cluster's last glyph (visual order). */
            int last_of_cluster = seg[i].level & 1 ? (k == 0 || info[k - 1].cluster != c)
                                                   : (k + 1 == gn || info[k + 1].cluster != c);
            if (last_of_cluster) {
                for (unsigned q = c; q < next; q++)
                    pen += extra_after(l, text[q]) + (text[q] == ' ' ? stretch : 0);
            }
            g[k].cu = 0;
            g[k].cn = 0;
            if ((k == 0 || info[k - 1].cluster != c) && next > c && next - c < 256) {
                int cu = add_chars(l, text + c, (int)(next - c));
                if (cu >= 0) {
                    g[k].cu = cu;
                    g[k].cn = (uint8_t)(next - c);
                }
            }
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
static void emit_ellipsis_line(text_layout_t *l, const uint32_t *cp, int s, int e, int rtl, int para_start,
                               int base)
{
    int n = e - s;
    uint32_t *t = malloc(sizeof(uint32_t) * (n + 1));
    FriBidiLevel *lev = malloc(n + 1);
    uint8_t *roles = malloc(n + 1);
    if (!t || !lev || !roles) {
        free(t);
        free(lev);
        free(roles);
        return;
    }
    memcpy(t, cp + s, sizeof(uint32_t) * n);
    while (n > 0 && is_space(t[n - 1]))
        n--;
    t[n++] = 0x2026;
    int r;
    resolve_levels(t, n, rtl ? TDIR_RTL : TDIR_LTR, lev, &r);
    assign_fonts(t, n, l->style, roles);
    emit_line(l, t, n, 0, n, lev, roles, rtl, para_start, base + s, 1);
    free(t);
    free(lev);
    free(roles);
}

static int layout_paragraph(text_layout_t *l, const uint32_t *cp, int n, int width, text_dir_t dir,
                            int more_after, int base)
{
    if (n == 0) {
        line_t *ln = add_line(l);
        if (ln) {
            ln->para_start = 1;
            ln->rtl = dir == TDIR_RTL;
            ln->so = base;
        }
        return 0;
    }

    FriBidiLevel *levels = malloc(n);
    uint8_t *roles = malloc(n);
    int *adv = malloc(sizeof(int) * n);
    if (!levels || !adv || !roles) {
        free(levels);
        free(roles);
        free(adv);
        return -1;
    }
    int rtl;
    resolve_levels(cp, n, dir, levels, &rtl);
    assign_fonts(cp, n, l->style, roles);
    measure(l, cp, n, levels, roles, adv);

    const int W = width * 64;
    int ell_w = 0;
    if (l->max_lines > 0) {
        uint32_t e = 0x2026;
        FriBidiLevel lv = 0;
        uint8_t er;
        int a;
        assign_fonts(&e, 1, l->style, &er);
        measure(l, &e, 1, &lv, &er, &a);
        ell_w = a;
    }

    int start = 0, first = 1;
    while (start < n) {
        int w = 0, i = start, last_brk = -1, word = start;
        while (i < n) {
            if (!is_space(cp[i]) && w + adv[i] > W && i > start)
                break;
            w += adv[i];
            /* A hyphen breaks only after 3 letters of its word, so names such as
             * Al-Saheefa or al-Tahtawi and words such as e-reader stay whole. */
            if (is_space(cp[i]) || (cp[i] == '-' && i - word >= 3) || cp[i] == 0x2014 || cp[i] == '/')
                last_brk = i + 1;
            if (is_space(cp[i]))
                word = i + 1;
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
            emit_ellipsis_line(l, cp, start, e2, rtl, first, base);
            l->truncated = 1;
            break;
        }

        emit_line(l, cp, n, start, end, levels, roles, rtl, first, base, end >= n);
        first = 0;
        start = end;
        while (start < n && is_space(cp[start]))
            start++;
        if (l->max_lines > 0 && l->nlines >= l->max_lines)
            break;
    }
    free(levels);
    free(roles);
    free(adv);
    return 0;
}

text_layout_t *text_layout(const char *utf8, int size, font_style_t style, int width, int max_lines,
                           text_dir_t dir, int line_spacing)
{
    return text_layout_ex(utf8, size, style, width, max_lines, dir, line_spacing, NULL);
}

text_layout_t *text_layout_ex(const char *utf8, int size, font_style_t style, int width, int max_lines,
                              text_dir_t dir, int line_spacing, const text_opts_t *opts)
{
    text_layout_t *l = calloc(1, sizeof(*l));
    if (!l)
        return NULL;
    if (opts) {
        l->letter = size * 64 * opts->letter_pct / 100;
        l->word = size * 64 / 4 * opts->word_pct / 100; /* a space is about a quarter em */
        l->justify = opts->justify;
    }
    l->width64 = (width < 1 ? 1 : width) * 64;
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
    l->nsrc = n;
    int p = 0;
    while (p <= n) {
        int q = p;
        while (q < n && cp[q] != '\n')
            q++;
        layout_paragraph(l, cp + p, q - p, width, dir, q < n, p);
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
    free(l->chars);
    free(l);
}

int text_layout_lines(const text_layout_t *l) { return l ? l->nlines : 0; }

void text_layout_set_paragraph_gap(text_layout_t *l, int gap) { l->para_gap = gap; }

int text_layout_line_rtl(const text_layout_t *l, int i) { return l->lines[i].rtl; }

int text_layout_box_height(const text_layout_t *l) { return l ? l->lh : 0; }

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

static const text_sink_t *sink;

void text_set_sink(const text_sink_t *s) { sink = s; }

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
        if (sink) {
            sink->line(sink->ud, ln->tn ? l->chars + ln->tu : NULL, ln->tn, ln->rtl, 1);
            for (int k = 0; k < ln->ng; k++) {
                const pglyph *g = &l->glyphs[ln->g0 + k];
                sink->glyph(sink->ud, g->fid, g->gid, x0 * 64 + g->x, baseline * 64 - g->y, l->size,
                            g->cn ? l->chars + g->cu : NULL, g->cn);
            }
            sink->line(sink->ud, NULL, 0, ln->rtl, 0);
            y += l->lh;
            continue;
        }
        for (int k = 0; k < ln->ng; k++) {
            const pglyph *g = &l->glyphs[ln->g0 + k];
            const glyph_entry *ge = get_glyph(g->fid, l->size, g->gid);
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

/* ---- source positions (reading position, highlights) */

int text_layout_source_len(const text_layout_t *l) { return l ? l->nsrc : 0; }
int text_layout_line_start(const text_layout_t *l, int i) { return l->lines[i].so; }
int text_layout_line_end(const text_layout_t *l, int i) { return l->lines[i].so + l->lines[i].sn; }

int text_layout_line_of(const text_layout_t *l, int pos)
{
    int best = 0;
    for (int i = 0; i < l->nlines; i++)
        if (l->lines[i].so <= pos)
            best = i;
    return best;
}

static int line_x0(const text_layout_t *l, int i, int width, text_align_t align)
{
    const line_t *ln = &l->lines[i];
    if (align == TALIGN_START)
        align = ln->rtl ? TALIGN_RIGHT : TALIGN_LEFT;
    if (align == TALIGN_RIGHT)
        return width - ln->width;
    if (align == TALIGN_CENTER)
        return (width - ln->width) / 2;
    return 0;
}

/* Pixel span [x0, x1) of glyph k of line ln (relative to the line start). */
static void glyph_span(const text_layout_t *l, const line_t *ln, int k, int *x0, int *x1)
{
    const pglyph *g = &l->glyphs[ln->g0 + k];
    int a = g->x, b = k + 1 < ln->ng ? l->glyphs[ln->g0 + k + 1].x : ln->width * 64;
    if (b < a) {
        int t = a;
        a = b;
        b = t;
    }
    *x0 = a >> 6;
    *x1 = (b + 63) >> 6;
}

int text_layout_hit(const text_layout_t *l, int i, int x, int width, text_align_t align)
{
    if (!l || i < 0 || i >= l->nlines)
        return -1;
    const line_t *ln = &l->lines[i];
    if (!ln->ng)
        return ln->so;
    x -= line_x0(l, i, width, align);
    int best = -1, bestd = 1 << 30;
    for (int k = 0; k < ln->ng; k++) {
        int a, b;
        glyph_span(l, ln, k, &a, &b);
        const pglyph *g = &l->glyphs[ln->g0 + k];
        if (x >= a && x < b)
            return g->so;
        int d = x < a ? a - x : x - b + 1;
        if (d < bestd) {
            bestd = d;
            best = g->so;
        }
    }
    return best;
}

int text_layout_range_rects(const text_layout_t *l, int i, int c0, int c1, int width, text_align_t align,
                            int *spans, int max)
{
    if (!l || i < 0 || i >= l->nlines || c1 <= c0)
        return 0;
    const line_t *ln = &l->lines[i];
    int x0 = line_x0(l, i, width, align), n = 0;
    /* Glyphs in the range, merged into runs that touch. */
    int cur_a = 0, cur_b = -1;
    for (int k = 0; k < ln->ng; k++) {
        const pglyph *g = &l->glyphs[ln->g0 + k];
        if (g->so + (g->sc ? g->sc : 1) <= c0 || g->so >= c1)
            continue;
        int a, b;
        glyph_span(l, ln, k, &a, &b);
        if (cur_b >= 0 && a <= cur_b + 1 && b >= cur_a - 1) {
            if (a < cur_a)
                cur_a = a;
            if (b > cur_b)
                cur_b = b;
            continue;
        }
        if (cur_b >= 0 && n < max) {
            spans[2 * n] = x0 + cur_a;
            spans[2 * n + 1] = x0 + cur_b;
            n++;
        }
        cur_a = a;
        cur_b = b;
    }
    if (cur_b >= 0 && n < max) {
        spans[2 * n] = x0 + cur_a;
        spans[2 * n + 1] = x0 + cur_b;
        n++;
    }
    return n;
}

void text_layout_word_at(const text_layout_t *l, int pos, const char *utf8_unused, int *ws, int *we)
{
    (void)utf8_unused;
    /* Word bounds from the line's glyph clusters: the run of clusters
     * around pos without a space. */
    int i = text_layout_line_of(l, pos);
    const line_t *ln = &l->lines[i];
    *ws = pos;
    *we = pos + 1;
    if (!ln->tn)
        return;
    int rel = pos - ln->so;
    if (rel < 0 || rel >= ln->tn)
        return;
    const uint32_t *t = l->chars + ln->tu;
    int a = rel, b = rel;
    if (is_space(t[rel]))
        return;
    while (a > 0 && !is_space(t[a - 1]))
        a--;
    while (b < ln->tn && !is_space(t[b]))
        b++;
    /* Trim surrounding punctuation so a tap on "word," selects "word". */
    while (b > a + 1 && (t[b - 1] == ',' || t[b - 1] == '.' || t[b - 1] == 0x060C || t[b - 1] == ';' ||
                         t[b - 1] == ':' || t[b - 1] == '"' || t[b - 1] == ')' || t[b - 1] == 0x201D))
        b--;
    while (a < b - 1 && (t[a] == '"' || t[a] == '(' || t[a] == 0x201C))
        a++;
    *ws = ln->so + a;
    *we = ln->so + b;
}
