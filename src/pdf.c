#include "pdf.h"

#include "util.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>

#define MAX_FONTS 16 /* one per text face id: TEXT_MAX_FACES */

typedef struct {
    int used;
    pdf_font_t f;
    /* glyphs used: advance (font units) and the text they stand for */
    uint32_t *gids;
    int *adv;
    uint32_t **uni; /* malloc'd code points, may be NULL */
    int *nuni;
    int n, cap;
} font_rec;

typedef struct {
    char *path;
} image_rec;

typedef struct {
    double x, y, w, h; /* PDF coordinates: origin at the bottom left */
    int dest;          /* page index in the saved document */
} link_rec;

typedef struct {
    strbuf s;         /* the content stream while the page is open */
    unsigned char *z; /* then compressed (Flate); NULL: still in s */
    size_t zlen;
    double w, h;
    link_rec *links;
    int nlinks;
} page_rec;

typedef struct {
    char *title;
    int dest;
} outline_rec;

struct pdf {
    font_rec fonts[MAX_FONTS];
    image_rec *images;
    int nimages, icap;
    page_rec *pages;
    int npages, pcap;
    outline_rec *outlines;
    int noutlines;
    strbuf *cur;
    double cur_h;
    /* text state of the current line */
    int in_text, tf_font, tr_mode;
    double tf_size;
};

pdf_t *pdf_new(void) { return calloc(1, sizeof(pdf_t)); }

void pdf_free(pdf_t *p)
{
    if (!p)
        return;
    for (int i = 0; i < MAX_FONTS; i++) {
        font_rec *r = &p->fonts[i];
        for (int k = 0; k < r->n; k++)
            free(r->uni[k]);
        free(r->gids);
        free(r->adv);
        free(r->uni);
        free(r->nuni);
    }
    for (int i = 0; i < p->nimages; i++)
        free(p->images[i].path);
    free(p->images);
    for (int i = 0; i < p->npages; i++) {
        sb_free(&p->pages[i].s);
        free(p->pages[i].z);
        free(p->pages[i].links);
    }
    free(p->pages);
    for (int i = 0; i < p->noutlines; i++)
        free(p->outlines[i].title);
    free(p->outlines);
    free(p);
}

void pdf_font(pdf_t *p, int id, const pdf_font_t *f)
{
    if (id < 0 || id >= MAX_FONTS || p->fonts[id].used)
        return;
    p->fonts[id].used = 1;
    p->fonts[id].f = *f;
}

void pdf_page_begin(pdf_t *p, double w, double h)
{
    p->cur = NULL;
    if (p->npages == p->pcap) {
        int cap = p->pcap ? p->pcap * 2 : 8;
        page_rec *np = realloc(p->pages, sizeof(page_rec) * (size_t)cap);
        if (!np)
            return;
        p->pages = np;
        p->pcap = cap;
    }
    page_rec *pg = &p->pages[p->npages++];
    memset(pg, 0, sizeof(*pg));
    sb_init(&pg->s);
    pg->w = w;
    pg->h = h;
    p->cur = &pg->s;
    p->cur_h = h;
    p->in_text = 0;
    p->tf_font = -1;
    p->tr_mode = 0;
}

/* The page is done: its content is compressed now, so a long document
 * doesn't keep every page's drawing commands in memory. */
void pdf_page_end(pdf_t *p)
{
    if (!p->cur || p->npages == 0)
        return;
    page_rec *pg = &p->pages[p->npages - 1];
    p->cur = NULL;
    if (!pg->s.len)
        return;
    uLongf clen = compressBound((uLong)pg->s.len);
    unsigned char *c = malloc(clen);
    if (!c)
        return;
    if (compress2(c, &clen, (const Bytef *)pg->s.s, (uLong)pg->s.len, 6) != Z_OK) {
        free(c);
        return;
    }
    unsigned char *shrunk = realloc(c, clen ? clen : 1);
    pg->z = shrunk ? shrunk : c;
    pg->zlen = clen;
    sb_free(&pg->s);
}

int pdf_page_count(const pdf_t *p) { return p->npages; }

void pdf_move_pages(pdf_t *p, int at, int n)
{
    if (n <= 0 || n > p->npages || at < 0 || at >= p->npages - n + 1 || p->cur)
        return;
    page_rec *tmp = malloc(sizeof(page_rec) * (size_t)n);
    if (!tmp)
        return;
    int from = p->npages - n;
    memcpy(tmp, p->pages + from, sizeof(page_rec) * (size_t)n);
    memmove(p->pages + at + n, p->pages + at, sizeof(page_rec) * (size_t)(from - at));
    memcpy(p->pages + at, tmp, sizeof(page_rec) * (size_t)n);
    free(tmp);
}

void pdf_link(pdf_t *p, double x, double y, double w, double h, int dest)
{
    if (!p->cur || p->npages == 0 || w <= 0 || h <= 0)
        return;
    page_rec *pg = &p->pages[p->npages - 1];
    link_rec *n = realloc(pg->links, sizeof(link_rec) * (size_t)(pg->nlinks + 1));
    if (!n)
        return;
    pg->links = n;
    pg->links[pg->nlinks++] = (link_rec){x, p->cur_h - y - h, w, h, dest};
}

void pdf_outline(pdf_t *p, const char *title, int dest)
{
    outline_rec *n = realloc(p->outlines, sizeof(outline_rec) * (size_t)(p->noutlines + 1));
    if (!n)
        return;
    p->outlines = n;
    p->outlines[p->noutlines].title = xstrdup(title ? title : "");
    p->outlines[p->noutlines++].dest = dest;
}

static void out(pdf_t *p, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void out(pdf_t *p, const char *fmt, ...)
{
    if (!p->cur)
        return;
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0)
        sb_append(p->cur, buf, (size_t)(n < (int)sizeof(buf) ? n : (int)sizeof(buf) - 1));
}

void pdf_color(pdf_t *p, uint32_t rgb)
{
    double r = ((rgb >> 16) & 255) / 255.0, g = ((rgb >> 8) & 255) / 255.0, b = (rgb & 255) / 255.0;
    out(p, "%.3f %.3f %.3f rg %.3f %.3f %.3f RG\n", r, g, b, r, g, b);
}

void pdf_rect(pdf_t *p, double x, double y, double w, double h)
{
    out(p, "%.2f %.2f %.2f %.2f re f\n", x, p->cur_h - y - h, w, h);
}

void pdf_frame(pdf_t *p, double x, double y, double w, double h, double width)
{
    out(p, "%.2f w %.2f %.2f %.2f %.2f re S\n", width, x + width / 2, p->cur_h - y - h + width / 2, w - width,
        h - width);
}

void pdf_line(pdf_t *p, double x0, double y0, double x1, double y1, double width)
{
    out(p, "%.2f w %.2f %.2f m %.2f %.2f l S\n", width, x0, p->cur_h - y0, x1, p->cur_h - y1);
}

void pdf_polygon(pdf_t *p, const double *xy, int n)
{
    if (n < 3)
        return;
    for (int i = 0; i < n; i++)
        out(p, "%.2f %.2f %s\n", xy[2 * i], p->cur_h - xy[2 * i + 1], i ? "l" : "m");
    out(p, "h f\n");
}

void pdf_clip_begin(pdf_t *p, double x, double y, double w, double h)
{
    out(p, "q %.2f %.2f %.2f %.2f re W n\n", x, p->cur_h - y - h, w, h);
}

void pdf_clip_end(pdf_t *p) { out(p, "Q\n"); }

static int jpeg_info_mem(const unsigned char *d, size_t len, int *w, int *h, int *comps)
{
    if (len < 4 || d[0] != 0xFF || d[1] != 0xD8)
        return -1;
    size_t i = 2;
    while (i + 4 <= len) {
        if (d[i] != 0xFF) {
            i++;
            continue;
        }
        unsigned m = d[i + 1];
        if (m == 0xFF) {
            i++;
            continue;
        }
        if (m == 0xD8 || m == 0x01 || (m >= 0xD0 && m <= 0xD7)) {
            i += 2;
            continue;
        }
        size_t seg = ((size_t)d[i + 2] << 8) | d[i + 3];
        /* SOF0..SOF15 except DHT (C4), JPG (C8) and DAC (CC) */
        if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) {
            if (i + 10 > len)
                return -1;
            *h = (d[i + 5] << 8) | d[i + 6];
            *w = (d[i + 7] << 8) | d[i + 8];
            *comps = d[i + 9];
            return *w > 0 && *h > 0 && (*comps == 1 || *comps == 3 || *comps == 4) ? 0 : -1;
        }
        if (m == 0xDA || m == 0xD9)
            return -1;
        i += 2 + seg;
    }
    return -1;
}

int pdf_jpeg_info(const char *path, int *w, int *h, int *comps)
{
    size_t len;
    unsigned char *d = (unsigned char *)file_read(path, &len);
    if (!d)
        return -1;
    int rc = jpeg_info_mem(d, len, w, h, comps);
    free(d);
    return rc;
}

void pdf_jpeg(pdf_t *p, const char *path, double x, double y, double w, double h)
{
    int idx = -1;
    for (int i = 0; i < p->nimages; i++)
        if (strcmp(p->images[i].path, path) == 0)
            idx = i;
    if (idx < 0) {
        if (p->nimages == p->icap) {
            int cap = p->icap ? p->icap * 2 : 16;
            image_rec *n = realloc(p->images, sizeof(image_rec) * (size_t)cap);
            if (!n)
                return;
            p->images = n;
            p->icap = cap;
        }
        idx = p->nimages++;
        p->images[idx].path = xstrdup(path);
    }
    out(p, "q %.2f 0 0 %.2f %.2f %.2f cm /Im%d Do Q\n", w, h, x, p->cur_h - y - h, idx);
}

/* UTF-16BE hex of code points (for ActualText and ToUnicode). */
static void put_utf16(strbuf *b, const uint32_t *cp, int n)
{
    char h[16];
    for (int i = 0; i < n; i++) {
        uint32_t c = cp[i];
        if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
            c = 0xFFFD;
        if (c >= 0x10000) {
            c -= 0x10000;
            snprintf(h, sizeof(h), "%04X%04X", 0xD800 + (unsigned)(c >> 10), 0xDC00 + (unsigned)(c & 0x3FF));
        } else {
            snprintf(h, sizeof(h), "%04X", (unsigned)c);
        }
        sb_puts(b, h);
    }
}

void pdf_line_begin(pdf_t *p, const uint32_t *text, int n)
{
    if (!p->cur)
        return;
    if (text && n > 0) {
        sb_puts(p->cur, "/Span <</ActualText <FEFF");
        /* Copied text leaves out the invisible bidi controls. */
        for (int i = 0; i < n; i++) {
            uint32_t c = text[i];
            if (c == 0x200E || c == 0x200F || c == 0x061C || (c >= 0x202A && c <= 0x202E) ||
                (c >= 0x2066 && c <= 0x2069))
                continue;
            put_utf16(p->cur, &c, 1);
        }
        sb_puts(p->cur, ">>> BDC\n");
    } else {
        sb_puts(p->cur, "/Span <<>> BDC\n");
    }
    sb_puts(p->cur, "BT\n");
    p->in_text = 1;
    p->tf_font = -1;
    p->tr_mode = 0;
}

void pdf_line_end(pdf_t *p)
{
    if (!p->cur || !p->in_text)
        return;
    sb_puts(p->cur, "ET\nEMC\n");
    p->in_text = 0;
}

/* Records a glyph of a font (for widths and ToUnicode). */
static void note_glyph(font_rec *r, uint32_t gid, int advance, const uint32_t *chars, int nchars)
{
    for (int i = 0; i < r->n; i++)
        if (r->gids[i] == gid) {
            if (!r->uni[i] && chars && nchars > 0) {
                r->uni[i] = malloc(sizeof(uint32_t) * (size_t)nchars);
                if (r->uni[i]) {
                    memcpy(r->uni[i], chars, sizeof(uint32_t) * (size_t)nchars);
                    r->nuni[i] = nchars;
                }
            }
            return;
        }
    if (r->n == r->cap) {
        int cap = r->cap ? r->cap * 2 : 128;
        uint32_t *g = realloc(r->gids, sizeof(uint32_t) * (size_t)cap);
        if (g)
            r->gids = g;
        int *a = realloc(r->adv, sizeof(int) * (size_t)cap);
        if (a)
            r->adv = a;
        uint32_t **u = realloc(r->uni, sizeof(uint32_t *) * (size_t)cap);
        if (u)
            r->uni = u;
        int *nu = realloc(r->nuni, sizeof(int) * (size_t)cap);
        if (nu)
            r->nuni = nu;
        if (!g || !a || !u || !nu)
            return;
        r->cap = cap;
    }
    r->gids[r->n] = gid;
    r->adv[r->n] = advance;
    r->uni[r->n] = NULL;
    r->nuni[r->n] = 0;
    if (chars && nchars > 0) {
        r->uni[r->n] = malloc(sizeof(uint32_t) * (size_t)nchars);
        if (r->uni[r->n]) {
            memcpy(r->uni[r->n], chars, sizeof(uint32_t) * (size_t)nchars);
            r->nuni[r->n] = nchars;
        }
    }
    r->n++;
}

void pdf_glyph(pdf_t *p, int font, uint32_t gid, int advance, double x, double y, double size,
               const uint32_t *chars, int nchars)
{
    if (!p->cur || !p->in_text || font < 0 || font >= MAX_FONTS || !p->fonts[font].used)
        return;
    font_rec *r = &p->fonts[font];
    note_glyph(r, gid, advance, chars, nchars);
    if (font != p->tf_font || size != p->tf_size) {
        out(p, "/F%d %.2f Tf\n", font, size);
        p->tf_font = font;
        p->tf_size = size;
        int mode = r->f.synth_bold ? 2 : 0;
        if (mode)
            out(p, "%.3f w ", r->f.bold_strength * size);
        if (mode != p->tr_mode) {
            out(p, "%d Tr\n", mode);
            p->tr_mode = mode;
        }
    }
    out(p, "1 0 0 1 %.2f %.2f Tm <%04X> Tj\n", x, p->cur_h - y, (unsigned)(gid & 0xFFFF));
}

/* ------------------------------------------------------------ writing */

typedef struct {
    FILE *f;
    long *offs;
    int nobj, cap;
    int err;
} writer_t;

static int new_obj(writer_t *w)
{
    if (w->nobj + 1 >= w->cap) {
        int cap = w->cap ? w->cap * 2 : 64;
        long *n = realloc(w->offs, sizeof(long) * (size_t)cap);
        if (!n) {
            w->err = 1;
            return w->nobj;
        }
        w->offs = n;
        w->cap = cap;
    }
    w->offs[++w->nobj] = 0;
    return w->nobj;
}

static void begin_obj(writer_t *w, int id)
{
    if (id < w->cap)
        w->offs[id] = ftell(w->f);
    fprintf(w->f, "%d 0 obj\n", id);
}

/* A stream object, Flate-compressed unless raw (then filter names the
 * filter it already has, e.g. DCTDecode). extra goes into the dictionary. */
static void write_stream(writer_t *w, int id, const void *data, size_t len, const char *extra, const char *filter)
{
    begin_obj(w, id);
    if (filter) {
        fprintf(w->f, "<< /Length %lu /Filter /%s %s >>\nstream\n", (unsigned long)len, filter, extra ? extra : "");
        fwrite(data, 1, len, w->f);
    } else {
        uLongf clen = compressBound((uLong)len);
        unsigned char *c = malloc(clen ? clen : 1);
        if (c && compress2(c, &clen, (const Bytef *)data, (uLong)len, 6) == Z_OK) {
            fprintf(w->f, "<< /Length %lu /Filter /FlateDecode %s >>\nstream\n", (unsigned long)clen,
                    extra ? extra : "");
            fwrite(c, 1, clen, w->f);
        } else {
            fprintf(w->f, "<< /Length %lu %s >>\nstream\n", (unsigned long)len, extra ? extra : "");
            fwrite(data, 1, len, w->f);
        }
        free(c);
    }
    fprintf(w->f, "\nendstream\nendobj\n");
}

/* Decodes one UTF-8 sequence; returns its length (0 at the end). */
static int utf8_next(const char *str, uint32_t *c)
{
    const unsigned char *s = (const unsigned char *)str;
    if (!*s)
        return 0;
    int n = *s < 0x80 ? 1 : (*s >> 5) == 6 ? 2 : (*s >> 4) == 14 ? 3 : (*s >> 3) == 30 ? 4 : 1;
    uint32_t v = n == 1 ? *s : n == 2 ? (*s & 0x1Fu) : n == 3 ? (*s & 0x0Fu) : (*s & 0x07u);
    for (int i = 1; i < n; i++) {
        if ((s[i] & 0xC0) != 0x80) {
            *c = 0xFFFD;
            return i;
        }
        v = (v << 6) | (s[i] & 0x3Fu);
    }
    *c = n == 1 && *s >= 0x80 ? 0xFFFD : v;
    return n;
}

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/* Writes one embedded font; returns the Type0 font object id. */
static int write_font(writer_t *w, int idx, const font_rec *r)
{
    const pdf_font_t *f = &r->f;
    int is_cff = f->len >= 4 && memcmp(f->data, "OTTO", 4) == 0;
    double k = 1000.0 / (f->upem > 0 ? f->upem : 1000);
    int type0 = new_obj(w), cid = new_obj(w), desc = new_obj(w), file = new_obj(w), tounicode = new_obj(w);

    char extra[64];
    if (is_cff)
        snprintf(extra, sizeof(extra), "/Subtype /OpenType");
    else
        snprintf(extra, sizeof(extra), "/Length1 %lu", (unsigned long)f->len);
    write_stream(w, file, f->data, f->len, extra, NULL);

    begin_obj(w, desc);
    fprintf(w->f,
            "<< /Type /FontDescriptor /FontName /AlSaheefa%d /Flags 32 /FontBBox [%d %d %d %d] /ItalicAngle 0 "
            "/Ascent %d /Descent %d /CapHeight %d /StemV 80 /%s %d 0 R >>\nendobj\n",
            idx, (int)(f->bbox[0] * k), (int)(f->bbox[1] * k), (int)(f->bbox[2] * k), (int)(f->bbox[3] * k),
            (int)(f->ascender * k), (int)(f->descender * k), (int)(f->ascender * k * 0.7),
            is_cff ? "FontFile3" : "FontFile2", file);

    /* Widths of the glyphs used, sorted by glyph id. */
    uint32_t *pairs = malloc(sizeof(uint32_t) * 2 * (size_t)(r->n ? r->n : 1));
    for (int i = 0; pairs && i < r->n; i++) {
        pairs[2 * i] = r->gids[i];
        pairs[2 * i + 1] = (uint32_t)(r->adv[i] > 0 ? r->adv[i] : 0);
    }
    if (pairs)
        qsort(pairs, (size_t)r->n, sizeof(uint32_t) * 2, cmp_u32);
    begin_obj(w, cid);
    fprintf(w->f,
            "<< /Type /Font /Subtype /%s /BaseFont /AlSaheefa%d /CIDSystemInfo << /Registry (Adobe) /Ordering "
            "(Identity) /Supplement 0 >> /FontDescriptor %d 0 R /DW 1000 /W [",
            is_cff ? "CIDFontType0" : "CIDFontType2", idx, desc);
    for (int i = 0; pairs && i < r->n; i++)
        fprintf(w->f, " %u [%d]", (unsigned)pairs[2 * i], (int)(pairs[2 * i + 1] * k + 0.5));
    fprintf(w->f, " ]%s >>\nendobj\n", is_cff ? "" : " /CIDToGIDMap /Identity");
    free(pairs);

    /* ToUnicode: glyph -> characters. */
    strbuf cm;
    sb_init(&cm);
    sb_puts(&cm, "/CIDInit /ProcSet findresource begin\n12 dict begin\nbegincmap\n"
                 "/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def\n"
                 "/CMapName /Adobe-Identity-UCS def\n/CMapType 2 def\n"
                 "1 begincodespacerange\n<0000> <FFFF>\nendcodespacerange\n");
    int mapped = 0;
    for (int i = 0; i < r->n; i++)
        mapped += r->uni[i] != NULL;
    for (int i = 0, done = 0; done < mapped; ) {
        int chunk = mapped - done < 100 ? mapped - done : 100;
        char h[32];
        snprintf(h, sizeof(h), "%d beginbfchar\n", chunk);
        sb_puts(&cm, h);
        int c = 0;
        for (; i < r->n && c < chunk; i++) {
            if (!r->uni[i])
                continue;
            snprintf(h, sizeof(h), "<%04X> <", (unsigned)(r->gids[i] & 0xFFFF));
            sb_puts(&cm, h);
            put_utf16(&cm, r->uni[i], r->nuni[i]);
            sb_puts(&cm, ">\n");
            c++;
        }
        sb_puts(&cm, "endbfchar\n");
        done += c;
        if (c == 0)
            break;
    }
    sb_puts(&cm, "endcmap\nCMapName currentdict /CMap defineresource pop\nend\nend\n");
    write_stream(w, tounicode, cm.s, cm.len, NULL, NULL);
    sb_free(&cm);

    begin_obj(w, type0);
    fprintf(w->f,
            "<< /Type /Font /Subtype /Type0 /BaseFont /AlSaheefa%d /Encoding /Identity-H /DescendantFonts [%d 0 R] "
            "/ToUnicode %d 0 R >>\nendobj\n",
            idx, cid, tounicode);
    return type0;
}

/* "FEFF…": text as a UTF-16BE hex string (titles, bookmarks). */
static void utf16_text(strbuf *t, const char *s)
{
    sb_puts(t, "FEFF");
    uint32_t cps[512];
    int n = 0;
    for (const unsigned char *u = (const unsigned char *)(s ? s : ""); *u && n < 512;) {
        uint32_t c;
        int l = utf8_next((const char *)u, &c);
        if (l <= 0)
            break;
        /* bookmarks and titles leave out the invisible bidi controls */
        if (!(c == 0x200E || c == 0x200F || c == 0x061C || (c >= 0x202A && c <= 0x202E) ||
              (c >= 0x2066 && c <= 0x2069)))
            cps[n++] = c;
        u += l;
    }
    put_utf16(t, cps, n);
}

int pdf_save(pdf_t *p, const char *path, const char *title)
{
    writer_t w;
    memset(&w, 0, sizeof(w));
    w.f = fopen(path, "wb");
    if (!w.f)
        return -1;
    fprintf(w.f, "%%PDF-1.7\n%%\xE2\xE3\xCF\xD3\n");
    int catalog = new_obj(&w), pages = new_obj(&w), info = new_obj(&w);

    int font_obj[MAX_FONTS] = {0};
    for (int i = 0; i < MAX_FONTS; i++)
        if (p->fonts[i].used && p->fonts[i].n > 0)
            font_obj[i] = write_font(&w, i, &p->fonts[i]);

    int *img_obj = calloc((size_t)(p->nimages ? p->nimages : 1), sizeof(int));
    if (!img_obj)
        w.err = 1;
    for (int i = 0; img_obj && i < p->nimages; i++) {
        size_t len;
        char *d = file_read(p->images[i].path, &len);
        int iw, ih, nc;
        if (!d || jpeg_info_mem((const unsigned char *)d, len, &iw, &ih, &nc)) {
            free(d);
            continue;
        }
        img_obj[i] = new_obj(&w);
        char extra[160];
        snprintf(extra, sizeof(extra), "/Type /XObject /Subtype /Image /Width %d /Height %d /ColorSpace /%s "
                 "/BitsPerComponent 8%s", iw, ih, nc == 1 ? "DeviceGray" : nc == 3 ? "DeviceRGB" : "DeviceCMYK",
                 nc == 4 ? " /Decode [1 0 1 0 1 0 1 0]" : "");
        write_stream(&w, img_obj[i], d, len, extra, "DCTDecode");
        free(d);
    }

    /* One resource dictionary for every page. */
    int res = new_obj(&w);
    begin_obj(&w, res);
    fprintf(w.f, "<< /Font <<");
    for (int i = 0; i < MAX_FONTS; i++)
        if (font_obj[i])
            fprintf(w.f, " /F%d %d 0 R", i, font_obj[i]);
    fprintf(w.f, " >> /XObject <<");
    for (int i = 0; img_obj && i < p->nimages; i++)
        if (img_obj[i])
            fprintf(w.f, " /Im%d %d 0 R", i, img_obj[i]);
    fprintf(w.f, " >> >>\nendobj\n");
    free(img_obj);

    /* Every page's object number first: links and bookmarks point to them. */
    int *page_obj = malloc(sizeof(int) * (size_t)(p->npages ? p->npages : 1));
    if (!page_obj)
        w.err = 1;
    for (int i = 0; page_obj && i < p->npages; i++)
        page_obj[i] = new_obj(&w);
    for (int i = 0; page_obj && i < p->npages; i++) {
        const page_rec *pg = &p->pages[i];
        int content = new_obj(&w);
        if (pg->z)
            write_stream(&w, content, pg->z, pg->zlen, "", "FlateDecode");
        else
            write_stream(&w, content, pg->s.s ? pg->s.s : "", pg->s.len, NULL, NULL);
        int first_annot = 0;
        for (int k = 0; k < pg->nlinks; k++) {
            const link_rec *l = &pg->links[k];
            int a = new_obj(&w);
            if (!k)
                first_annot = a;
            int dest = l->dest >= 0 && l->dest < p->npages ? page_obj[l->dest] : page_obj[0];
            begin_obj(&w, a);
            fprintf(w.f, "<< /Type /Annot /Subtype /Link /Rect [%.2f %.2f %.2f %.2f] /Border [0 0 0] "
                         "/Dest [%d 0 R /Fit] >>\nendobj\n",
                    l->x, l->y, l->x + l->w, l->y + l->h, dest);
        }
        begin_obj(&w, page_obj[i]);
        fprintf(w.f, "<< /Type /Page /Parent %d 0 R /MediaBox [0 0 %.2f %.2f] /Resources %d 0 R /Contents %d 0 R",
                pages, pg->w, pg->h, res, content);
        if (pg->nlinks) {
            fprintf(w.f, " /Annots [");
            for (int k = 0; k < pg->nlinks; k++) /* written one after another just above */
                fprintf(w.f, " %d 0 R", first_annot + k);
            fprintf(w.f, " ]");
        }
        fprintf(w.f, " >>\nendobj\n");
    }
    begin_obj(&w, pages);
    fprintf(w.f, "<< /Type /Pages /Count %d /Kids [", p->npages);
    for (int i = 0; page_obj && i < p->npages; i++)
        fprintf(w.f, " %d 0 R", page_obj[i]);
    fprintf(w.f, " ] >>\nendobj\n");

    /* Bookmarks: one level, in order (the reader's Contents). */
    int outlines = 0;
    if (p->noutlines && page_obj) {
        outlines = new_obj(&w);
        int first = w.nobj + 1;
        for (int i = 0; i < p->noutlines; i++)
            new_obj(&w);
        for (int i = 0; i < p->noutlines; i++) {
            const outline_rec *o = &p->outlines[i];
            int dest = o->dest >= 0 && o->dest < p->npages ? page_obj[o->dest] : page_obj[0];
            strbuf ot;
            sb_init(&ot);
            utf16_text(&ot, o->title);
            begin_obj(&w, first + i);
            fprintf(w.f, "<< /Title <%s> /Parent %d 0 R", ot.s ? ot.s : "FEFF", outlines);
            if (i > 0)
                fprintf(w.f, " /Prev %d 0 R", first + i - 1);
            if (i < p->noutlines - 1)
                fprintf(w.f, " /Next %d 0 R", first + i + 1);
            fprintf(w.f, " /Dest [%d 0 R /Fit] >>\nendobj\n", dest);
            sb_free(&ot);
        }
        begin_obj(&w, outlines);
        fprintf(w.f, "<< /Type /Outlines /First %d 0 R /Last %d 0 R /Count %d >>\nendobj\n", first,
                first + p->noutlines - 1, p->noutlines);
    }
    free(page_obj);

    begin_obj(&w, catalog);
    fprintf(w.f, "<< /Type /Catalog /Pages %d 0 R /MarkInfo << /Marked true >>", pages);
    if (outlines)
        fprintf(w.f, " /Outlines %d 0 R", outlines);
    fprintf(w.f, " >>\nendobj\n");

    /* Title as UTF-16BE. */
    strbuf t;
    sb_init(&t);
    utf16_text(&t, title);
    begin_obj(&w, info);
    fprintf(w.f, "<< /Title <%s> /Producer (Al-Saheefa for PocketBook) >>\nendobj\n", t.s);
    sb_free(&t);

    long xref = ftell(w.f);
    fprintf(w.f, "xref\n0 %d\n0000000000 65535 f \n", w.nobj + 1);
    for (int i = 1; i <= w.nobj; i++)
        fprintf(w.f, "%010ld 00000 n \n", w.offs[i]);
    fprintf(w.f, "trailer\n<< /Size %d /Root %d 0 R /Info %d 0 R >>\nstartxref\n%ld\n%%%%EOF\n", w.nobj + 1, catalog,
            info, xref);
    int rc = w.err || ferror(w.f) ? -1 : 0;
    /* Put the file on the storage now: the reader may be switched off, or
     * plugged into a PC, right after the export. */
    if (fflush(w.f) || fsync(fileno(w.f)))
        rc = -1;
    if (fclose(w.f))
        rc = -1;
    sync();
    free(w.offs);
    if (rc)
        unlink(path);
    return rc;
}
