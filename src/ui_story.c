/* What is Al-Saheefa? (About & help): what the name means and some of the
 * Arabic newspapers it remembers, in the interface language, in pages.
 *
 * The text (S_STORY_TEXT) is a small markup: paragraphs are separated by a
 * blank line, "## " starts a heading, and a line "@year|name|text" is a
 * newspaper: the year at the start side, the name in bold, then the text.
 * The first page opens with the name in its own fonts, between rules. */
#include "brand.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { B_BRAND, B_RULE, B_HEAD, B_PARA, B_NAME, B_DESC } kind_t;

typedef struct {
    kind_t kind;
    text_layout_t *l;    /* NULL: a rule */
    text_layout_t *year; /* B_NAME: drawn beside its first line */
    int gap;             /* space before it, unless it starts a page */
} block_t;

typedef struct {
    int b, line;
} row_t;

static block_t *blocks;
static int nblocks;
static row_t *rows;
static int nrows;
static int *pfirst; /* first row of each page; pfirst[npages] = nrows */
static int npages, page;
static int year_w; /* the column of the years, gap included */

static int margin(void) { return px(48); }
static int body_size(void) { return FS.body * 86 / 100; }
static int indent_of(kind_t k) { return k == B_NAME || k == B_DESC ? year_w : 0; }
/* Blocks that never end a page: they go to the top of the next one. */
static int keep_with_next(kind_t k) { return k == B_HEAD || k == B_NAME || k == B_RULE; }

static void story_free(void)
{
    for (int i = 0; i < nblocks; i++) {
        text_layout_free(blocks[i].l);
        text_layout_free(blocks[i].year);
    }
    free(blocks);
    free(rows);
    free(pfirst);
    blocks = NULL;
    rows = NULL;
    pfirst = NULL;
    nblocks = nrows = npages = 0;
}

static void add_block(kind_t kind, text_layout_t *l, text_layout_t *year, int gap)
{
    if (kind != B_RULE && (!l || text_layout_lines(l) == 0)) {
        text_layout_free(l);
        text_layout_free(year);
        return;
    }
    block_t *n = realloc(blocks, sizeof(block_t) * (size_t)(nblocks + 1));
    if (!n) {
        text_layout_free(l);
        text_layout_free(year);
        return;
    }
    blocks = n;
    blocks[nblocks++] = (block_t){kind, l, year, gap};
}

static text_layout_t *layout_n(const char *s, size_t n, int size, font_style_t style, int width)
{
    char *t = xstrndup(s, n);
    if (!t)
        return NULL;
    text_layout_t *l = text_layout(t, size, style, width, 0, i18n_rtl() ? TDIR_RTL : TDIR_LTR, 125);
    free(t);
    return l;
}

static void build(void)
{
    const int w = ui_W - 2 * margin(), bs = body_size();
    year_w = text_width("0000", bs, TFONT_BOLD) + px(30);
    /* The masthead: the name in the interface language, then in the other. */
    brand_name_t first = i18n_lang() == LANG_AR ? BRAND_NAME_AR : BRAND_NAME_EN;
    add_block(B_BRAND, brand_layout(first, px(96), w), NULL, 0);
    add_block(B_BRAND, brand_layout(first == BRAND_NAME_AR ? BRAND_NAME_EN : BRAND_NAME_AR, px(50), w), NULL, 0);
    add_block(B_RULE, NULL, NULL, px(16));
    const char *p = tr(S_STORY_TEXT);
    int gap = px(30);
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (n == 0) {
            gap = px(30);
        } else if (n > 3 && !strncmp(p, "## ", 3)) {
            add_block(B_HEAD, layout_n(p + 3, n - 3, FS.body * 96 / 100, TFONT_BOLD, w), NULL, px(52));
            gap = px(20);
        } else if (p[0] == '@') {
            const char *bar1 = memchr(p, '|', n);
            const char *bar2 = bar1 ? memchr(bar1 + 1, '|', (size_t)(p + n - bar1 - 1)) : NULL;
            if (bar1 && bar2) {
                text_layout_t *year = layout_n(p + 1, (size_t)(bar1 - p - 1), bs, TFONT_BOLD, year_w);
                add_block(B_NAME, layout_n(bar1 + 1, (size_t)(bar2 - bar1 - 1), bs, TFONT_BOLD, w - year_w), year,
                          gap);
                add_block(B_DESC, layout_n(bar2 + 1, (size_t)(p + n - bar2 - 1), bs, TFONT_REGULAR, w - year_w),
                          NULL, px(4));
            }
            gap = px(30);
        } else {
            add_block(B_PARA, layout_n(p, n, bs, TFONT_REGULAR, w), NULL, gap);
            gap = px(30);
        }
        p = e ? e + 1 : p + n;
    }
}

static int rule_height(void) { return px(16); }

static int row_height(int r, int first)
{
    const block_t *b = &blocks[rows[r].b];
    int new_block = r == 0 || rows[r - 1].b != rows[r].b;
    int gap = first || !new_block ? 0 : b->gap;
    if (!b->l)
        return gap + rule_height();
    if (first || new_block)
        return gap + text_layout_height(b->l, rows[r].line, 1);
    return text_layout_line_height(b->l, rows[r].line);
}

static void area(int *top, int *bottom, int *pager_y, int *pager_h)
{
    *pager_h = px(104);
    *pager_y = ui_H - *pager_h;
    *top = px(116) + px(34);
    *bottom = *pager_y - px(16);
}

static void paginate(void)
{
    int top, bottom, py, ph;
    area(&top, &bottom, &py, &ph);
    const int avail = bottom - top;
    pfirst = malloc(sizeof(int) * (size_t)(nrows + 2));
    if (!pfirst)
        return;
    npages = 0;
    int r = 0;
    do {
        int start = r, h = 0;
        while (r < nrows) {
            int rh = row_height(r, r == start);
            if (h + rh > avail)
                break;
            h += rh;
            r++;
        }
        if (r == start && r < nrows)
            r++; /* taller than a page: never loop forever */
        /* A newspaper's name and text stay together on one page. */
        if (r < nrows) {
            int nb = rows[r].b, target = -1;
            if (blocks[nb].kind == B_DESC && nb > 0 && blocks[nb - 1].kind == B_NAME)
                target = nb - 1;
            else if (blocks[nb].kind == B_NAME && rows[r].line > 0)
                target = nb;
            if (target >= 0) {
                int k = r;
                while (k > start && rows[k - 1].b >= target)
                    k--;
                if (k > start)
                    r = k;
            }
        }
        while (r < nrows && r - 1 > start && keep_with_next(blocks[rows[r - 1].b].kind))
            r--;
        pfirst[npages++] = start;
    } while (r < nrows);
    pfirst[npages] = nrows;
}

static void story_enter(void)
{
    story_free();
    page = 0;
    build();
    int total = 0;
    for (int k = 0; k < nblocks; k++)
        total += blocks[k].l ? text_layout_lines(blocks[k].l) : 1;
    rows = calloc(total ? (size_t)total : 1, sizeof(row_t));
    for (int k = 0; rows && k < nblocks; k++) {
        int n = blocks[k].l ? text_layout_lines(blocks[k].l) : 1;
        for (int l = 0; l < n; l++)
            rows[nrows++] = (row_t){k, l};
    }
    paginate();
}

static void story_draw(void)
{
    draw_header(tr(S_STORY_TITLE), 1, NULL);
    if (npages == 0)
        return;
    if (page >= npages)
        page = npages - 1;
    int top, bottom, py, ph;
    area(&top, &bottom, &py, &ph);
    const int m = margin(), w = ui_W - 2 * m;
    int y = top;
    for (int r = pfirst[page]; r < pfirst[page + 1]; r++) {
        int rh = row_height(r, r == pfirst[page]);
        const block_t *b = &blocks[rows[r].b];
        if (!b->l) { /* a double rule, like under a masthead */
            int ry = y + rh - rule_height();
            gfx_hline(m, ry, w, px(5), GFX_BLACK);
            gfx_hline(m, ry + px(5) + px(4), w, px(2), GFX_BLACK);
            y += rh;
            continue;
        }
        int ind = indent_of(b->kind), lw = w - ind;
        int ty = y + rh - text_layout_height(b->l, rows[r].line, 1);
        text_align_t al = b->kind == B_BRAND ? TALIGN_CENTER : align_start();
        text_draw(b->l, rows[r].line, 1, mx(m + ind, lw), ty, lw, al, GFX_BLACK);
        if (b->kind == B_NAME && rows[r].line == 0 && b->year)
            text_draw(b->year, 0, 1, mx(m, year_w), ty, year_w, align_start(), GFX_BLACK);
        y += rh;
    }
    draw_pager(py, ph, page, npages);
}

static void story_page(int delta)
{
    int p = page + delta;
    if (p < 0 || p >= npages)
        return;
    page = p;
    ui_refresh_screen(0);
}

const screen_t screen_story = {story_enter, story_draw, NULL, story_page};

/* For the screenshots and checks (tests/ui_shots.c). */
int story_pages(void) { return npages; }
