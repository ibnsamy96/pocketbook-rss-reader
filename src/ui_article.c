/* Article screen: image, title, source and date, then the full text,
 * paginated (no scrolling). */
#include "icons.h"
#include "img.h"
#include "notes.h"
#include "platform.h"
#include "prefs.h"
#include "stats.h"
#include "store.h"
#include "tags.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_PAGES 512

/* The body is a list of blocks: text (a layout) or a picture. Pages are runs
 * of rows: one row per text line or per picture. */
typedef struct {
    text_layout_t *text; /* NULL for a picture */
    int img;             /* picture number (store_picture_path(id, img)) */
    int w, h;            /* picture size on screen */
    int base;            /* code point offset of the text in the article's body */
    char *src;           /* the block's text (for quotes) */
} block_t;

typedef struct {
    int block;
    int line; /* text line, unused for pictures */
} row_t;

static int index_;
static text_layout_t *title_l;
static gray_t hero;
static block_t *blocks;
static int nblocks;
static row_t *rows;
static int nrows;
static int page, npages;
static int page_first[MAX_PAGES]; /* first row of each page */
static int page_count[MAX_PAGES]; /* rows on each page */
static int header_block_h;        /* height of image + title + meta on page 1 */
static char meta[512];
static int meta_rtl;

static int fresh;        /* opened now (not back from another screen) */
static time_t page_since; /* when the current page appeared */
static int zen;
static int resumed; /* reopened on the saved page: "Continuing from N%" until the next turn */

void article_set_index(int index)
{
    index_ = index;
    fresh = 1;
}

static int margin(void) { return px(56) * prefs_reading()->margin / 100; }
static int content_top(void) { return zen ? px(44) : px(116) + px(36); }
static int content_bottom(void) { return ui_H - (zen ? px(60) : px(56)); }
static int block_gap(void) { return px(36); }
/* "Finished reading?" box at the end of the text. */
static int finish_h(void) { return px(150); }
static int finish_gap(void) { return px(40); }
static int finish_page; /* page that shows the box */

static void release(void)
{
    text_layout_free(title_l);
    title_l = NULL;
    for (int i = 0; i < nblocks; i++) {
        text_layout_free(blocks[i].text);
        free(blocks[i].src);
    }
    free(blocks);
    blocks = NULL;
    nblocks = 0;
    free(rows);
    rows = NULL;
    nrows = 0;
    img_free(&hero);
}

static void add_block(block_t b)
{
    block_t *nb = realloc(blocks, sizeof(block_t) * (size_t)(nblocks + 1));
    if (!nb) {
        text_layout_free(b.text);
        free(b.src);
        return;
    }
    blocks = nb;
    blocks[nblocks++] = b;
}

/* Code points in s[0, n). */
static int cp_count(const char *s, size_t n)
{
    int c = 0;
    for (size_t i = 0; i < n; i++)
        c += ((unsigned char)s[i] & 0xC0) != 0x80;
    return c;
}

static const char *body_start; /* the body being split (for block offsets) */

static void add_text_block(const char *text, size_t len, int cw)
{
    if (!len)
        return;
    char *t = malloc(len + 1);
    if (!t)
        return;
    memcpy(t, text, len);
    t[len] = 0;
    const reading_prefs_t *r = prefs_reading();
    text_opts_t o = {r->letter, r->word, r->align == ALIGN_JUSTIFY};
    text_layout_t *l = text_layout_ex(t, FS.body, TFONT_REGULAR, cw, 0, TDIR_AUTO, r->line, &o);
    if (!l) {
        free(t);
        return;
    }
    text_layout_set_paragraph_gap(l, px(26) * r->para / 100);
    int base = body_start && text >= body_start ? cp_count(body_start, (size_t)(text - body_start)) : 0;
    add_block((block_t){l, 0, 0, 0, base, t});
}

/* Splits the body at picture markers into text and picture blocks. */
static void build_blocks(const char *id, const char *body, int cw)
{
    const int page_h = content_bottom() - content_top();
    const char *run = body; /* start of the pending text */
    body_start = body;
    for (const char *p = body; *p;) {
        const char *e = strchr(p, '\n');
        const char *next = e ? e + 1 : p + strlen(p);
        if (*p == '\x1E') {
            add_text_block(run, (size_t)(p > run ? p - run - (p[-1] == '\n') : 0), cw);
            run = next;
            int k = atoi(p + 1), w, h;
            if (img_inline_size(id, k, &w, &h) == 0 && w > 0 && h > 0) {
                /* Fit the column, and a whole page. */
                if (w > cw) {
                    h = (int)((long long)h * cw / w);
                    w = cw;
                }
                if (h > page_h) {
                    w = (int)((long long)w * page_h / h);
                    h = page_h;
                }
                if (w > 0 && h > 0)
                    add_block((block_t){NULL, k, w, h, 0, NULL});
            }
        }
        p = next;
    }
    add_text_block(run, strlen(run), cw);
    body_start = NULL;
}

/* ---- tag chips on page 1, under the meta line, in the article's direction */
#define CHIP_H px(58)
#define CHIP_GAP px(14)
static int chips_y, chips_h; /* their band on page 1, for the tap */

/* Lays out the article's tag chips and "+ Tag" at y (drawing them with
 * draw); returns the height used. */
static int tag_chips(int y, int draw)
{
    const article_t *a = store_article(index_);
    if (!a)
        return 0;
    const int m = margin(), cw = ui_W - 2 * m;
    int same = meta_rtl == i18n_rtl(), cur = 0, line = 0;
    for (int k = 0; k <= a->ntags; k++) {
        const tag_t *t = k < a->ntags ? tags_by_id(a->tags[k]) : NULL;
        if (k < a->ntags && !t)
            continue;
        const char *text = t ? NULL : tr(S_TAG_ADD_CHIP);
        int w = tag_chip_width(CHIP_H, t, text, FS.meta, cw);
        if (cur > 0 && cur + w > cw) {
            line++;
            cur = 0;
        }
        if (draw)
            tag_chip(same ? m + cur : ui_W - m - cur - w, y + line * (CHIP_H + CHIP_GAP), CHIP_H, t, text, FS.meta,
                     cw);
        cur += w + px(14);
    }
    return (line + 1) * (CHIP_H + CHIP_GAP) - CHIP_GAP;
}

/* Height a row adds to a page: first says it starts the page. */
static int row_height(int r, int first)
{
    const block_t *b = &blocks[rows[r].block];
    int new_block = r == 0 || rows[r - 1].block != rows[r].block;
    int gap = first || !new_block ? 0 : block_gap();
    if (!b->text)
        return gap + b->h;
    if (first || new_block)
        return gap + text_layout_height(b->text, rows[r].line, 1);
    return text_layout_line_height(b->text, rows[r].line);
}

static void build(void)
{
    release();
    const article_t *a = store_article(index_);
    if (!a)
        return;
    int cw = ui_W - 2 * margin();

    if (a->has_image && img_load_hero(a->id, &hero) == 0 && hero.w > cw) {
        /* Should not happen (heroes are made narrower), but never overflow. */
        img_free(&hero);
    }

    title_l = text_layout(a->title, FS.article_title, TFONT_BOLD, cw, 0, TDIR_AUTO, 100);
    meta_rtl = text_is_rtl(a->title[0] ? a->title : a->source_name);
    char words[48], mins[32], extra[128];
    int nw = store_article_words(index_);
    format_words(nw, words, sizeof(words));
    format_minutes(reading_minutes(nw), mins, sizeof(mins));
    snprintf(extra, sizeof(extra), "%s  \xC2\xB7  ", words);
    size_t el = strlen(extra);
    snprintf(extra + el, sizeof(extra) - el, tr(S_READ_TIME), mins);
    format_meta(a->source_name, a->date ? a->date : a->fetched, meta_rtl, extra, meta, sizeof(meta));

    char *body = store_load_body(a->id);
    if (body)
        build_blocks(a->id, body, cw);
    free(body);
    if (nblocks == 0) {
        add_text_block(tr(S_NO_TEXT), strlen(tr(S_NO_TEXT)), cw);
        if (nblocks)
            blocks[0].base = -1000000; /* not the article's text: no highlights */
    }

    /* One row per text line or picture. */
    int total = 0;
    for (int i = 0; i < nblocks; i++)
        total += blocks[i].text ? text_layout_lines(blocks[i].text) : 1;
    rows = calloc(total ? (size_t)total : 1, sizeof(row_t));
    for (int i = 0; rows && i < nblocks; i++) {
        int n = blocks[i].text ? text_layout_lines(blocks[i].text) : 1;
        for (int l = 0; l < n; l++)
            rows[nrows++] = (row_t){i, l};
    }

    /* Page 1 starts with the image, title and meta line. */
    header_block_h = 0;
    if (hero.px)
        header_block_h += hero.h + px(36);
    if (title_l)
        header_block_h += text_layout_height(title_l, 0, text_layout_lines(title_l)) + px(14);
    header_block_h += text_line_height(FS.meta) + px(26) + px(3) + px(30);
    header_block_h += px(18) + tag_chips(0, 0);

    /* Paginate by row heights; a picture that does not fit moves on. */
    npages = 0;
    int r = 0, last_used = 0;
    while (npages < MAX_PAGES) {
        int avail = content_bottom() - content_top() - (npages == 0 ? header_block_h : 0);
        int start = r, h = 0;
        while (r < nrows) {
            int rh = row_height(r, r == start);
            if (h + rh > avail)
                break;
            h += rh;
            r++;
        }
        if (r == start && r < nrows && npages > 0) {
            h += row_height(r, 1);
            r++; /* taller than a page: never loop forever */
        }
        page_first[npages] = start;
        page_count[npages] = r - start;
        last_used = h + (npages == 0 ? header_block_h : 0);
        npages++;
        if (r >= nrows)
            break;
    }
    if (npages == 0)
        npages = 1;

    /* Room for the end box after the last row, or a page of its own. */
    if (last_used + finish_gap() + finish_h() <= content_bottom() - content_top() || npages >= MAX_PAGES) {
        finish_page = npages - 1;
    } else {
        page_first[npages] = nrows;
        page_count[npages] = 0;
        finish_page = npages++;
    }
    page = 0;
}

/* ---- lines on screen, highlights and the selection
 *
 * While drawing, each text line shown is recorded with its box, so a press
 * can be turned into a character. Highlights are drawn under the text (a
 * light band); the selection is drawn over it, inverted. */

typedef struct {
    int block, line, y, h;
} dline_t;
#define MAX_DLINES 200
static dline_t dl[MAX_DLINES];
static int ndl;

typedef struct {
    int x, y, w, h, note;
} hl_hit_t;
#define MAX_HL_HITS 96
static hl_hit_t hl_hits[MAX_HL_HITS];
static int nhl_hits;

static struct {
    int active, block;
    int s0, s1;    /* selected [s0, s1), offsets in the block */
    int a0, a1;    /* the word first held */
    int dragging;  /* the finger is down */
    int moving;    /* 1: the start handle, 2: the end handle */
    int bar;       /* released: the bar is shown */
    int hx[2], hy[2]; /* the handles (start, end) on screen */
    long long last_ms;
} sel;

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void sel_cancel(void)
{
    memset(&sel, 0, sizeof(sel));
}

/* Spans of [c0, c1) on a recorded line, as screen rectangles; returns their count. */
static int line_rects(const dline_t *d, int c0, int c1, int *rx, int *rw, int max)
{
    const block_t *b = &blocks[d->block];
    const int m = margin(), cw = ui_W - 2 * m;
    int ls = text_layout_line_start(b->text, d->line), le = text_layout_line_end(b->text, d->line);
    if (c1 <= ls || c0 >= le + 1)
        return 0;
    int spans[16];
    int n = text_layout_range_rects(b->text, d->line, c0, c1, cw, TALIGN_START, spans, 8);
    int k = 0;
    for (int i = 0; i < n && k < max; i++) {
        if (spans[2 * i + 1] <= spans[2 * i])
            continue;
        rx[k] = m + spans[2 * i];
        rw[k] = spans[2 * i + 1] - spans[2 * i];
        k++;
    }
    return k;
}

/* Records the lines [first, first + n) of block b drawn from y, and draws the
 * article's highlights under them. */
static void article_draw_marks(int bi, int first, int n, int y)
{
    const block_t *b = &blocks[bi];
    const article_t *a = store_article(index_);
    int bh = text_layout_box_height(b->text);
    for (int k = 0; k < n; k++) {
        int i = first + k;
        if (k > 0)
            y += text_layout_line_height(b->text, i) - bh; /* a paragraph gap, as text_draw adds it */
        if (ndl < MAX_DLINES)
            dl[ndl++] = (dline_t){bi, i, y, bh};
        y += bh;
    }
    if (!a || b->base < 0)
        return;
    for (int ni = 0; ni < notes_count(); ni++) {
        const note_t *nt = notes_get(ni);
        if (strcmp(nt->article_id, a->id))
            continue;
        int c0 = nt->start - b->base, c1 = nt->end - b->base;
        if (c1 <= 0 || c0 >= text_layout_source_len(b->text))
            continue;
        int last_line = -1, last_y = 0;
        for (int d = ndl - n; d < ndl; d++) {
            if (d < 0 || dl[d].block != bi)
                continue;
            int rx[8], rw[8];
            int nr = line_rects(&dl[d], c0, c1, rx, rw, 8);
            for (int r = 0; r < nr; r++) {
                gfx_fill(rx[r], dl[d].y, rw[r], dl[d].h, GFX_LIGHT);
                if (nhl_hits < MAX_HL_HITS)
                    hl_hits[nhl_hits++] = (hl_hit_t){rx[r], dl[d].y, rw[r], dl[d].h, ni};
            }
            if (nr) {
                last_line = dl[d].line;
                last_y = dl[d].y;
            }
        }
        /* A note: a small mark in the margin at the end of its last line. */
        if (nt->note && last_line >= 0 && c1 <= text_layout_line_end(b->text, last_line) + 1) {
            const int m = margin(), is = px(30);
            int rtl = text_layout_line_rtl(b->text, last_line);
            int ix = rtl ? m - is - px(10) : ui_W - m + px(10);
            if (ix < 0)
                ix = 0;
            icon_draw(ICON_NOTE, ix, last_y + (bh - is) / 2, is, GFX_BLACK);
            if (nhl_hits < MAX_HL_HITS)
                hl_hits[nhl_hits++] = (hl_hit_t){ix - px(10), last_y, is + px(20), bh, ni};
        }
    }
}

/* The selection over the lines of block bi just drawn: black bands with the
 * text again in white, and a handle at each end. */
static void draw_selection(int bi)
{
    if (!sel.active || sel.block != bi)
        return;
    const block_t *b = &blocks[bi];
    const int m = margin(), cw = ui_W - 2 * m;
    int first = 1;
    for (int d = 0; d < ndl; d++) {
        if (dl[d].block != bi)
            continue;
        int rx[8], rw[8];
        int nr = line_rects(&dl[d], sel.s0, sel.s1, rx, rw, 8);
        if (!nr)
            continue;
        int minx = rx[0], maxx = rx[0] + rw[0];
        for (int r = 0; r < nr; r++) {
            gfx_fill(rx[r], dl[d].y, rw[r], dl[d].h, GFX_BLACK);
            gfx_set_clip(rx[r], dl[d].y, rw[r], dl[d].h);
            text_draw(b->text, dl[d].line, 1, m, dl[d].y, cw, TALIGN_START, GFX_WHITE);
            gfx_reset_clip();
            if (rx[r] < minx)
                minx = rx[r];
            if (rx[r] + rw[r] > maxx)
                maxx = rx[r] + rw[r];
        }
        int rtl = text_layout_line_rtl(b->text, dl[d].line);
        if (first) {
            sel.hx[0] = rtl ? maxx : minx;
            sel.hy[0] = dl[d].y;
            first = 0;
        }
        sel.hx[1] = rtl ? minx : maxx;
        sel.hy[1] = dl[d].y + dl[d].h;
    }
    if (first)
        return;
    /* Handles: a bar down from the start's top, and up to the end's bottom, each with a knob. */
    int r = px(13), t = px(5);
    gfx_fill(sel.hx[0] - t / 2, sel.hy[0] - px(16), t, px(16), GFX_BLACK);
    gfx_circle(sel.hx[0], sel.hy[0] - px(16), r, 0, GFX_BLACK);
    gfx_fill(sel.hx[1] - t / 2, sel.hy[1], t, px(16), GFX_BLACK);
    gfx_circle(sel.hx[1], sel.hy[1] + px(16), r, 0, GFX_BLACK);
}

/* The selected text, trimmed (malloc'd). */
static char *selected_text(void)
{
    if (!sel.active || sel.block < 0 || sel.block >= nblocks || !blocks[sel.block].src)
        return NULL;
    const char *t = blocks[sel.block].src;
    int cp = 0;
    const char *p = t, *a = NULL, *e = NULL;
    for (; *p; p++) {
        if (((unsigned char)*p & 0xC0) == 0x80)
            continue;
        if (cp == sel.s0)
            a = p;
        if (cp == sel.s1) {
            e = p;
            break;
        }
        cp++;
    }
    if (!a)
        return NULL;
    if (!e)
        e = p;
    while (a < e && (*a == ' ' || *a == '\n' || *a == '\t'))
        a++;
    while (e > a && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\t'))
        e--;
    if (e <= a)
        return NULL;
    char *out = malloc((size_t)(e - a) + 1);
    if (!out)
        return NULL;
    memcpy(out, a, (size_t)(e - a));
    out[e - a] = 0;
    for (char *q = out; *q; q++)
        if (*q == '\n' || *q == '\t')
            *q = ' ';
    return out;
}

/* The bar under or over the selection: Highlight, Note, Share as QR, Cancel. */
static void draw_sel_bar(void)
{
    if (!sel.active || !sel.bar)
        return;
    hit_add(0, 0, ui_W, ui_H, ACT_SEL_CANCEL, 0); /* a tap elsewhere cancels */
    const int bm = px(24), bw = ui_W - 2 * bm, bh = px(140);
    int top = sel.hy[0] < sel.hy[1] ? sel.hy[0] : sel.hy[1];
    int bottom = sel.hy[0] > sel.hy[1] ? sel.hy[0] : sel.hy[1];
    int by = bottom + px(40);
    if (by + bh > ui_H - px(10))
        by = top - px(40) - bh;
    if (by < px(10))
        by = px(10);
    gfx_fill(bm, by, bw, bh, GFX_WHITE);
    gfx_frame(bm, by, bw, bh, px(4), GFX_BLACK);
    static const int icons[4] = {ICON_HIGHLIGHT, ICON_NOTE, ICON_QR, ICON_CROSS};
    static const str_id labels[4] = {S_SEL_HIGHLIGHT, S_SEL_NOTE, S_SEL_QR, S_CANCEL};
    static const action_t acts[4] = {ACT_SEL_HIGHLIGHT, ACT_SEL_NOTE, ACT_SEL_QR, ACT_SEL_CANCEL};
    int q = bw / 4, is = px(46);
    for (int i = 0; i < 4; i++) {
        int lx = bm + i * q, w = i == 3 ? bw - 3 * q : q;
        int x = mx(lx, w);
        icon_draw(icons[i], x + (w - is) / 2, by + px(20), is, GFX_BLACK);
        text_draw_simple(tr(labels[i]), FS.small, TFONT_BOLD, x + px(6), by + px(20) + is + px(12), w - px(12), 1,
                         TALIGN_CENTER, GFX_BLACK);
        if (i > 0)
            gfx_vline(mx(lx, 1), by + px(22), bh - px(44), px(2), GFX_GRAY);
        hit_add(x, by, w, bh, acts[i], 0);
    }
}

static const dline_t *line_at(int y, int block)
{
    const dline_t *best = NULL;
    for (int d = 0; d < ndl; d++) {
        if (block >= 0 && dl[d].block != block)
            continue;
        if (y >= dl[d].y && y < dl[d].y + dl[d].h)
            return &dl[d];
        if (block >= 0) { /* nearest line of that block */
            if (!best || (y < dl[d].y ? dl[d].y - y : y - dl[d].y - dl[d].h) <
                             (y < best->y ? best->y - y : y - best->y - best->h))
                best = &dl[d];
        }
    }
    return best;
}

/* Screen rows covering block offsets [c0, c1) on the page. */
static void range_band(int c0, int c1, int *y0, int *y1)
{
    for (int d = 0; d < ndl; d++) {
        if (dl[d].block != sel.block)
            continue;
        const block_t *b = &blocks[dl[d].block];
        int ls = text_layout_line_start(b->text, dl[d].line), le = text_layout_line_end(b->text, dl[d].line);
        if (c1 <= ls || c0 > le)
            continue;
        if (dl[d].y < *y0)
            *y0 = dl[d].y;
        if (dl[d].y + dl[d].h > *y1)
            *y1 = dl[d].y + dl[d].h;
    }
}

static int hit_char(const dline_t *d, int x)
{
    const int m = margin(), cw = ui_W - 2 * m;
    return text_layout_hit(blocks[d->block].text, d->line, x - m, cw, TALIGN_START);
}

int article_hold(int x, int y)
{
    if (!store_article(index_))
        return 0;
    if (sel.active && sel.bar) {
        /* Holding a handle moves that end. */
        for (int k = 0; k < 2; k++) {
            int hy = k == 0 ? sel.hy[0] - px(16) : sel.hy[1] + px(16);
            if (abs(x - sel.hx[k]) < px(56) && abs(y - hy) < px(56)) {
                sel.dragging = 1;
                sel.moving = k + 1;
                sel.bar = 0;
                ui_refresh_screen(0);
                return 1;
            }
        }
    }
    const dline_t *d = line_at(y, -1);
    if (!d || !blocks[d->block].text || blocks[d->block].base < 0)
        return 0;
    int had_bar = sel.active;
    int pos = hit_char(d, x), ws = pos, we = pos + 1;
    text_layout_word_at(blocks[d->block].text, pos, NULL, &ws, &we);
    if (we <= ws)
        we = ws + 1;
    sel_cancel();
    sel.active = 1;
    sel.block = d->block;
    sel.s0 = sel.a0 = ws;
    sel.s1 = sel.a1 = we;
    sel.dragging = 1;
    sel.last_ms = now_ms();
    if (had_bar)
        ui_refresh_screen(0);
    else
        ui_refresh_band(d->y - px(40), d->y + d->h + px(40), 1);
    return 1;
}

void article_drag(int x, int y)
{
    if (!sel.active || !sel.dragging)
        return;
    const dline_t *d = line_at(y, sel.block);
    if (!d)
        return;
    int pos = hit_char(d, x), ws = pos, we = pos + 1;
    text_layout_word_at(blocks[d->block].text, pos, NULL, &ws, &we);
    if (we <= ws)
        we = ws + 1;
    int s0 = sel.s0, s1 = sel.s1;
    if (sel.moving == 1) {
        s0 = ws < s1 ? ws : s1 - 1;
    } else if (sel.moving == 2) {
        s1 = we > s0 ? we : s0 + 1;
    } else {
        s0 = ws < sel.a0 ? ws : sel.a0;
        s1 = we > sel.a1 ? we : sel.a1;
    }
    if (s0 == sel.s0 && s1 == sel.s1)
        return;
    int y0 = ui_H, y1 = 0;
    range_band(sel.s0, sel.s1, &y0, &y1);
    sel.s0 = s0;
    sel.s1 = s1;
    range_band(sel.s0, sel.s1, &y0, &y1);
    long long t = now_ms();
    if (t - sel.last_ms < 60)
        return; /* at most one fast update every 60 ms; the release shows the rest */
    sel.last_ms = t;
    if (y1 > y0)
        ui_refresh_band(y0 - px(40), y1 + px(40), 1);
}

void article_release(int x, int y)
{
    (void)x, (void)y;
    if (!sel.active || !sel.dragging)
        return;
    sel.dragging = 0;
    sel.moving = 0;
    sel.bar = 1;
    ui_refresh_screen(0); /* grays back, and the bar */
}

/* For the screenshots: the box of the k-th text line on screen. */
int article_test_line(int k, int *x0, int *x1, int *y, int *h, int *rtl)
{
    if (k < 0 || k >= ndl)
        return -1;
    const block_t *b = &blocks[dl[k].block];
    const int m = margin(), cw = ui_W - 2 * m;
    int spans[16];
    int ls = text_layout_line_start(b->text, dl[k].line), le = text_layout_line_end(b->text, dl[k].line);
    int n = text_layout_range_rects(b->text, dl[k].line, ls, le, cw, TALIGN_START, spans, 8);
    *x0 = m + (n ? spans[0] : 0);
    *x1 = m + (n ? spans[2 * n - 1] : cw);
    for (int i = 0; i < n; i++) {
        if (m + spans[2 * i] < *x0)
            *x0 = m + spans[2 * i];
        if (m + spans[2 * i + 1] > *x1)
            *x1 = m + spans[2 * i + 1];
    }
    *y = dl[k].y;
    *h = dl[k].h;
    *rtl = text_layout_line_rtl(b->text, dl[k].line);
    return 0;
}

/* For the screenshots: select [c0, c1) of the first text block on the page. */
void article_select_for_test(int c0, int c1)
{
    for (int d = 0; d < ndl; d++)
        if (blocks[dl[d].block].text && blocks[dl[d].block].base >= 0) {
            const block_t *b = &blocks[dl[d].block];
            int ls = text_layout_line_start(b->text, dl[d].line);
            sel_cancel();
            sel.active = 1;
            sel.block = dl[d].block;
            sel.s0 = ls + c0;
            sel.s1 = ls + c1;
            sel.bar = 1;
            ui_refresh_screen(0);
            return;
        }
}

int article_back(void)
{
    if (!sel.active)
        return 0;
    sel_cancel();
    ui_refresh_screen(0);
    return 1;
}

static int jump_pos = -1; /* open on the page holding this offset (a note) */

void article_open_at(int index, int pos)
{
    article_set_index(index);
    jump_pos = pos;
    ui_goto(SCR_ARTICLE);
}

static void save_highlight(const char *note)
{
    const article_t *a = store_article(index_);
    char *q = selected_text();
    if (a && q && sel.block < nblocks) {
        int base = blocks[sel.block].base;
        if (notes_add(a->id, base + sel.s0, base + sel.s1, q, note) >= 0)
            notes_save();
    }
    free(q);
    sel_cancel();
    ui_refresh_screen(0);
}

static void on_note_text(const char *text, void *ud)
{
    (void)ud;
    if (!text) /* cancelled: the selection and the bar stay */
        return;
    save_highlight(*text ? text : NULL);
}

/* Draws the rows of a page from y; returns the y after them. */
static int draw_rows(int first, int count, int y)
{
    const int m = margin(), cw = ui_W - 2 * m;
    const article_t *a = store_article(index_);
    for (int r = first; r < first + count;) {
        const block_t *b = &blocks[rows[r].block];
        if (r > first)
            y += block_gap(); /* rows of one block are drawn together */
        if (!b->text) {
            gray_t g, s;
            if (a && img_load_inline(a->id, b->img, &g) == 0) {
                if ((g.w != b->w || g.h != b->h) && img_resize(&g, b->w, b->h, &s) == 0) {
                    img_free(&g);
                    g = s;
                }
                draw_gray(m + (cw - g.w) / 2, y, g.w, g.h, g.px);
                img_free(&g);
            }
            y += b->h;
            r++;
            continue;
        }
        int n = 0;
        while (r + n < first + count && rows[r + n].block == rows[r].block)
            n++;
        article_draw_marks(rows[r].block, rows[r].line, n, y); /* highlights, under the text */
        y = text_draw(b->text, rows[r].line, n, m, y, cw, TALIGN_START, GFX_BLACK);
        draw_selection(rows[r].block);
        r += n;
    }
    return y;
}

/* ---- reading position */

/* Source offset of the first text on page p (-1 if it has none). */
static int page_pos(int p)
{
    for (int r = page_first[p]; r < page_first[p] + page_count[p] && r < nrows; r++) {
        const block_t *b = &blocks[rows[r].block];
        if (b->text && b->base >= 0)
            return b->base + text_layout_line_start(b->text, rows[r].line);
    }
    return -1;
}

static int page_of_pos(int pos)
{
    int found = 0;
    for (int p = 0; p < npages; p++) {
        int pp = page_pos(p);
        if (pp >= 0 && pp <= pos)
            found = p;
    }
    return found;
}

static int page_progress(int p) { return npages <= 1 || p >= finish_page ? 100 : (p + 1) * 100 / npages; }

/* Remembers where the reader is, and counts the page's time. */
static void note_page(void)
{
    const article_t *a = store_article(index_);
    if (!a || !nrows)
        return;
    time_t now = time(NULL);
    if (page_since)
        stats_page_view(a->id, a->source_url, (int)(now - page_since), now);
    page_since = now;
    int pos = page_pos(page);
    store_set_position(index_, pos > 0 ? pos : 0, page_progress(page));
    if (page == finish_page)
        stats_finished(a->id, a->source_url, store_article_words(index_), now);
}

void ui_app_background(void)
{
    if (ui_current() != SCR_ARTICLE || !store_article(index_))
        return;
    note_page();
    page_since = 0; /* time away doesn't count as reading */
    store_save_index();
    stats_save();
}

void ui_app_foreground(void)
{
    if (ui_current() == SCR_ARTICLE && store_article(index_))
        page_since = time(NULL);
}

void article_leave(void)
{
    if (!store_article(index_))
        return;
    note_page();
    page_since = 0;
    store_save_index();
    stats_save();
}

static void enter(void)
{
    zen = prefs_zen();
    sel_cancel();
    build();
    const article_t *a = store_article(index_);
    if (!a)
        return;
    int fresh_open = fresh;
    if (fresh) {
        fresh = 0;
        time_t now = time(NULL);
        stats_opened(a->id, a->source_url, now);
        store_set_last_read(index_, now);
        if (!prefs_tip_seen(TIP_HOLD)) { /* once: how to select text */
            prefs_set_tip_seen(TIP_HOLD);
            store_save_settings();
            ui_message(tr(S_HOLD_TIP));
        }
    }
    resumed = 0;
    if (jump_pos >= 0) {
        page = page_of_pos(jump_pos);
        jump_pos = -1;
    } else if (a->pos > 0 && !a->read) {
        page = page_of_pos(a->pos);
        if (page > 0 && fresh_open)
            resumed = page * 100 / (npages ? npages : 1); /* the part before this page */
    }
    page_since = time(NULL);
}

/* Lays the article out again (zen, sizes) and stays on the same text. */
static void relayout(void)
{
    int pos = page_pos(page);
    build();
    if (pos > 0)
        page = page_of_pos(pos);
}


/* Framed box: "Finished reading?" and a Mark as read button, or a check and
 * "Marked as read" once done. Added after the tap zones, so it wins. */
static void draw_finish_box(int y, int read)
{
    const int m = margin(), w = ui_W - 2 * m, h = finish_h();
    gfx_frame(m, y, w, h, px(3), GFX_BLACK);
    int pad = px(28), lh = text_line_height(FS.label + px(2));
    if (read) {
        const char *t = tr(S_MARKED_READ);
        int is = px(48), gap = px(16), tw = text_width(t, FS.label + px(2), TFONT_BOLD);
        int total = is + gap + tw, x0 = (ui_W - total) / 2;
        int ix = i18n_rtl() ? x0 + total - is : x0;
        int tx = i18n_rtl() ? x0 : x0 + is + gap;
        icon_draw(ICON_CHECK, ix, y + (h - is) / 2, is, GFX_BLACK);
        text_draw_simple(t, FS.label + px(2), TFONT_BOLD, tx, y + (h - lh) / 2, tw + px(4), 1, TALIGN_CENTER,
                         GFX_BLACK);
        return;
    }
    int bw = px(330), bh = h - 2 * px(26);
    int tw = w - 2 * pad - bw - pad;
    text_draw_simple(tr(S_FINISHED_Q), FS.label + px(2), TFONT_BOLD, mx(m + pad, tw), y + (h - lh) / 2, tw, 2,
                     align_start(), GFX_BLACK);
    draw_button(m + w - pad - bw, y + (h - bh) / 2, bw, bh, tr(S_MARK_AS_READ), BTN_FILLED, ACT_FINISH_READ, 0);
}

static void set_read(int read)
{
    store_set_read(index_, read);
    const article_t *a = store_article(index_);
    if (read && a)
        stats_finished(a->id, a->source_url, store_article_words(index_), time(NULL));
    store_save_index();
    stats_save();
    ui_refresh_screen(0);
}

static void draw(void)
{
    const article_t *a = store_article(index_);
    char pg[32];
    snprintf(pg, sizeof(pg), tr(S_PAGE_OF), page + 1, npages);
    ndl = 0;
    nhl_hits = 0;
    if (!a) {
        draw_header(NULL, 1, pg);
        return;
    }
    if (zen) {
        /* Only the text and a small page number (the way out is drawn last). */
        text_draw_simple(pg, FS.small, TFONT_REGULAR, 0, ui_H - px(46), ui_W, 1, TALIGN_CENTER, GFX_GRAY);
    } else {
        int nn = notes_count_for(a->id, NULL);
        char ncount[16];
        snprintf(ncount, sizeof(ncount), "%d", nn);
        header_btn_t btns[5] = {{ICON_SHARE, NULL, ACT_SHARE, 0},
                                {a->read ? ICON_CIRCLE : ICON_CHECK, NULL, ACT_TOGGLE_READ, 0},
                                {a->starred ? ICON_STAR : ICON_STAR_OUTLINE, NULL, ACT_STAR, 0},
                                {ICON_EXPAND, NULL, ACT_ZEN, 0},
                                {ICON_NOTE, ncount, ACT_NOTES_ARTICLE, 0}};
        draw_header_buttons(a->source_name, 1, pg, btns, nn ? 5 : 4);
    }

    const int m = margin(), cw = ui_W - 2 * m;
    int y = content_top();
    if (page == 0) {
        if (hero.px) {
            draw_gray(m + (cw - hero.w) / 2, y, hero.w, hero.h, hero.px);
            y += hero.h + px(36);
        }
        if (title_l) {
            y = text_draw(title_l, 0, text_layout_lines(title_l), m, y, cw, TALIGN_START, GFX_BLACK);
            y += px(14);
        }
        y += text_draw_dir(meta, FS.meta, TFONT_REGULAR, m, y, cw, 1, meta_rtl ? TALIGN_RIGHT : TALIGN_LEFT,
                           GFX_DARK, meta_rtl ? TDIR_RTL : TDIR_LTR);
        y += px(18);
        chips_y = y;
        chips_h = tag_chips(y, 1);
        y += chips_h + px(26);
        gfx_hline(m, y, cw, px(3), GFX_BLACK);
        y += px(3) + px(30);
    }
    if (page < npages && page_count[page] > 0)
        y = draw_rows(page_first[page], page_count[page], y);

    /* Tap zones: the start third goes back a page, the end third forward. */
    int zone_y = zen ? 0 : px(116), zone_h = ui_H - zone_y, zw = ui_W / 3;
    hit_add(mx(0, zw), zone_y, zw, zone_h, ACT_PAGE_PREV, 0);
    hit_add(mx(ui_W - zw, zw), zone_y, zw, zone_h, ACT_PAGE_NEXT, 0);
    if (page == 0 && chips_h > 0) /* the tags open the tag picker (over the zones) */
        hit_add(0, chips_y - px(8), ui_W, chips_h + px(16), ACT_TAG_ARTICLE, 0);
    for (int i = 0; i < nhl_hits; i++) /* a highlight opens its card (over the zones) */
        hit_add(hl_hits[i].x, hl_hits[i].y, hl_hits[i].w, hl_hits[i].h, ACT_NOTE_OPEN, hl_hits[i].note);
    if (resumed) { /* a small black note in the page's bottom margin */
        char msg[96];
        snprintf(msg, sizeof(msg), tr(S_CONTINUE_FROM), resumed);
        int tw = text_width(msg, FS.small, TFONT_BOLD) + px(40), th = text_line_height(FS.small) + px(12);
        int nx = (ui_W - tw) / 2, ny = ui_H - th - px(10);
        gfx_fill(nx, ny, tw, th, GFX_BLACK);
        text_draw_simple(msg, FS.small, TFONT_BOLD, nx, ny + px(6), tw, 1, TALIGN_CENTER, GFX_WHITE);
    }
    if (zen) { /* a small framed button in the bottom corner leaves zen */
        int bs = px(52), bx = mx(ui_W - px(24) - bs, bs), by = ui_H - bs - px(6);
        gfx_fill(bx, by, bs, bs, GFX_WHITE);
        gfx_frame(bx, by, bs, bs, px(3), GFX_BLACK);
        icon_draw(ICON_CROSS, bx + px(14), by + px(14), bs - px(28), GFX_BLACK);
        hit_add(bx - px(20), by - px(20), bs + px(40), bs + px(26), ACT_ZEN, 0);
    }

    if (page == finish_page)
        draw_finish_box(y + finish_gap(), a->read);
    draw_sel_bar();
}

static void page_turn(int delta)
{
    int p = page + delta;
    if (p < 0 || p >= npages)
        return;
    note_page(); /* the time of the page left */
    resumed = 0;
    sel_cancel();
    page = p;
    note_page();
    ui_refresh_screen(0);
}

static void action(action_t a, int param)
{
    (void)param;
    const article_t *art = store_article(index_);
    if (a == ACT_SHARE)
        share_open(index_);
    else if (a == ACT_TAG_ARTICLE && art)
        tag_pick_articles(&index_, 1);
    else if (a == ACT_TOGGLE_READ && art)
        set_read(!art->read);
    else if (a == ACT_FINISH_READ && art)
        set_read(1);
    else if (a == ACT_STAR && art) {
        store_set_starred(index_, !art->starred);
        store_save_index();
        ui_refresh_screen(0);
    } else if (a == ACT_SEL_CANCEL) {
        sel_cancel();
        ui_refresh_screen(0);
    } else if (a == ACT_SEL_HIGHLIGHT) {
        save_highlight(NULL);
    } else if (a == ACT_SEL_NOTE) {
        platform_text_input(tr(S_NOTE_INPUT), "", 2000, 0, on_note_text, NULL);
    } else if (a == ACT_SEL_QR) {
        char *q = selected_text();
        sel_cancel();
        if (q)
            qr_show(q);
        free(q);
    } else if (a == ACT_NOTE_OPEN) {
        if (param >= 0 && param < notes_count())
            note_open(notes_get(param)->id, 1);
    } else if (a == ACT_NOTES_ARTICLE && art) {
        notes_open_article(art->id);
    } else if (a == ACT_ZEN) {
        zen = !zen;
        prefs_set_zen(zen);
        store_save_settings();
        relayout();
        ui_refresh_screen(1);
    }
}

const screen_t screen_article = {enter, draw, action, page_turn};
