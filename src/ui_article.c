/* Article screen: image, title, source and date, then the full text,
 * paginated (no scrolling). */
#include "icons.h"
#include "img.h"
#include "prefs.h"
#include "stats.h"
#include "store.h"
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
    for (int i = 0; i < nblocks; i++)
        text_layout_free(blocks[i].text);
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
    free(t);
    if (!l)
        return;
    text_layout_set_paragraph_gap(l, px(26) * r->para / 100);
    int base = body_start && text >= body_start ? cp_count(body_start, (size_t)(text - body_start)) : 0;
    add_block((block_t){l, 0, 0, 0, base});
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
                    add_block((block_t){NULL, k, w, h, 0});
            }
        }
        p = next;
    }
    add_text_block(run, strlen(run), cw);
    body_start = NULL;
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

/* Highlights of the rows drawn (none yet: see the notes code). */
static void article_draw_marks(const block_t *b, int line, int n, int x, int y, int w)
{
    (void)b, (void)line, (void)n, (void)x, (void)y, (void)w;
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
        article_draw_marks(b, rows[r].line, n, m, y, cw); /* highlights, under the text */
        y = text_draw(b->text, rows[r].line, n, m, y, cw, TALIGN_START, GFX_BLACK);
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
    }
    resumed = 0;
    if (a->pos > 0 && !a->read) {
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
    if (!a) {
        draw_header(NULL, 1, pg);
        return;
    }
    if (zen) {
        /* Only the text and a small page number (the way out is drawn last). */
        text_draw_simple(pg, FS.small, TFONT_REGULAR, 0, ui_H - px(46), ui_W, 1, TALIGN_CENTER, GFX_GRAY);
    } else {
        header_btn_t btns[4] = {{ICON_SHARE, NULL, ACT_SHARE, 0},
                                {a->read ? ICON_CIRCLE : ICON_CHECK, NULL, ACT_TOGGLE_READ, 0},
                                {a->starred ? ICON_STAR : ICON_STAR_OUTLINE, NULL, ACT_STAR, 0},
                                {ICON_EXPAND, NULL, ACT_ZEN, 0}};
        draw_header_buttons(a->source_name, 1, pg, btns, 4);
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
        y += px(26);
        gfx_hline(m, y, cw, px(3), GFX_BLACK);
        y += px(3) + px(30);
    }
    if (page < npages && page_count[page] > 0)
        y = draw_rows(page_first[page], page_count[page], y);

    /* Tap zones: the start third goes back a page, the end third forward. */
    int zone_y = zen ? 0 : px(116), zone_h = ui_H - zone_y, zw = ui_W / 3;
    hit_add(mx(0, zw), zone_y, zw, zone_h, ACT_PAGE_PREV, 0);
    hit_add(mx(ui_W - zw, zw), zone_y, zw, zone_h, ACT_PAGE_NEXT, 0);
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
}

static void page_turn(int delta)
{
    int p = page + delta;
    if (p < 0 || p >= npages)
        return;
    note_page(); /* the time of the page left */
    resumed = 0;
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
    else if (a == ACT_TOGGLE_READ && art)
        set_read(!art->read);
    else if (a == ACT_FINISH_READ && art)
        set_read(1);
    else if (a == ACT_STAR && art) {
        store_set_starred(index_, !art->starred);
        store_save_index();
        ui_refresh_screen(0);
    } else if (a == ACT_ZEN) {
        zen = !zen;
        prefs_set_zen(zen);
        store_save_settings();
        relayout();
        ui_refresh_screen(1);
    }
}

const screen_t screen_article = {enter, draw, action, page_turn};
