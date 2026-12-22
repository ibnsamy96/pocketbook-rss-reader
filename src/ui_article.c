/* Article screen: image, title, source and date, then the full text,
 * paginated (no scrolling). */
#include "icons.h"
#include "img.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PAGES 512

static int index_;
static text_layout_t *title_l, *body_l;
static gray_t hero;
static int page, npages;
static int page_first[MAX_PAGES]; /* first body line of each page */
static int page_count[MAX_PAGES]; /* body lines on each page */
static int header_block_h;        /* height of image + title + meta on page 1 */
static char meta[512];
static int meta_rtl;

void article_set_index(int index) { index_ = index; }

static int margin(void) { return px(56); }
static int content_top(void) { return px(116) + px(36); }
static int content_bottom(void) { return ui_H - px(56); }
/* "Finished reading?" box at the end of the text. */
static int finish_h(void) { return px(150); }
static int finish_gap(void) { return px(40); }
static int finish_page; /* page that shows the box */

static void release(void)
{
    text_layout_free(title_l);
    text_layout_free(body_l);
    title_l = body_l = NULL;
    img_free(&hero);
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
    format_meta(a->source_name, a->date ? a->date : a->fetched, meta_rtl, meta, sizeof(meta));

    char *body = store_load_body(a->id);
    if (!body || !*body) {
        free(body);
        body = strdup(tr(S_NO_TEXT));
    }
    body_l = text_layout(body, FS.body, TFONT_REGULAR, cw, 0, TDIR_AUTO, 108);
    free(body);
    if (body_l)
        text_layout_set_paragraph_gap(body_l, px(26));

    /* Page 1 starts with the image, title and meta line. */
    header_block_h = 0;
    if (hero.px)
        header_block_h += hero.h + px(36);
    if (title_l)
        header_block_h += text_layout_height(title_l, 0, text_layout_lines(title_l)) + px(14);
    header_block_h += text_line_height(FS.meta) + px(26) + px(3) + px(30);

    /* Paginate the body by line heights. */
    npages = 0;
    int nl = text_layout_lines(body_l);
    int line = 0;
    while (npages < MAX_PAGES) {
        int avail = content_bottom() - content_top() - (npages == 0 ? header_block_h : 0);
        int start = line, h = 0;
        while (line < nl) {
            int lh = line == start ? text_layout_height(body_l, line, 1) : text_layout_line_height(body_l, line);
            if (h + lh > avail)
                break;
            h += lh;
            line++;
        }
        if (line == start && line < nl && npages > 0)
            line++; /* a line taller than a page: never loop forever */
        page_first[npages] = start;
        page_count[npages] = line - start;
        npages++;
        if (line >= nl)
            break;
    }
    if (npages == 0)
        npages = 1;

    /* Room for the end box after the last line, or a page of its own. */
    {
        int last = npages - 1;
        int used = (last == 0 ? header_block_h : 0);
        if (body_l && page_count[last] > 0)
            used += text_layout_height(body_l, page_first[last], page_count[last]);
        int avail = content_bottom() - content_top();
        if (used + finish_gap() + finish_h() <= avail || npages >= MAX_PAGES) {
            finish_page = last;
        } else {
            page_first[npages] = nl;
            page_count[npages] = 0;
            finish_page = npages++;
        }
    }
    page = 0;
}

static void enter(void)
{
    build();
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
    store_save_index();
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
    header_btn_t btns[2] = {{ICON_SHARE, tr(S_SHARE), ACT_SHARE, 0},
                            {a->read ? ICON_CIRCLE : ICON_CHECK, tr(a->read ? S_MARK_UNREAD : S_MARK_READ),
                             ACT_TOGGLE_READ, 0}};
    draw_header_buttons(a->source_name, 1, pg, btns, 2);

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
    if (body_l && page < npages && page_count[page] > 0)
        y = text_draw(body_l, page_first[page], page_count[page], m, y, cw, TALIGN_START, GFX_BLACK);

    /* Tap zones: the start third goes back a page, the end third forward. */
    int zone_y = px(116), zone_h = ui_H - zone_y, zw = ui_W / 3;
    hit_add(mx(0, zw), zone_y, zw, zone_h, ACT_PAGE_PREV, 0);
    hit_add(mx(ui_W - zw, zw), zone_y, zw, zone_h, ACT_PAGE_NEXT, 0);

    if (page == finish_page)
        draw_finish_box(y + finish_gap(), a->read);
}

static void page_turn(int delta)
{
    int p = page + delta;
    if (p < 0 || p >= npages)
        return;
    page = p;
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
}

const screen_t screen_article = {enter, draw, action, page_turn};
