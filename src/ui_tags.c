/* Tags: the Tags page (every tag with its article count), one tag's
 * articles, the tag editor (name and color) and the tag picker used by an
 * article, select mode and a source. */
#include "icons.h"
#include "platform.h"
#include "store.h"
#include "tags.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HEADER_H px(116)

static const int COLOR_NAMES[TAG_COLORS] = {S_COLOR_RED,  S_COLOR_ORANGE, S_COLOR_YELLOW, S_COLOR_GREEN,
                                            S_COLOR_TEAL, S_COLOR_BLUE,   S_COLOR_PURPLE, S_COLOR_PINK,
                                            S_COLOR_BROWN, S_COLOR_GRAY};

const char *tag_color_name(int c) { return tr((str_id)COLOR_NAMES[c >= 0 && c < TAG_COLORS ? c : TAG_GRAY]); }

/* Height of a full-width button bar at the bottom, and its top. */
static int bottom_bar(int *y)
{
    int h = px(96);
    *y = ui_H - h - px(28);
    return h;
}

/* A pager in a list's bottom bar, or nothing for one page. Returns the width it took. */
static int small_pager(int lx, int y, int h, int page, int pages)
{
    if (pages <= 1)
        return 0;
    int pw = px(300);
    char pg[32];
    snprintf(pg, sizeof(pg), tr(S_PAGE_OF), page + 1, pages);
    draw_button(lx, y, px(90), h, i18n_rtl() ? "\xE2\x80\xBA" : "\xE2\x80\xB9", BTN_PLAIN, ACT_PAGE_PREV, 0);
    text_draw_dir(pg, FS.button, TFONT_REGULAR, mx(lx + px(90), pw - px(180)), y + (h - text_line_height(FS.button)) / 2,
                  pw - px(180), 1, TALIGN_CENTER, GFX_BLACK, TDIR_LTR);
    draw_button(lx + pw - px(90), y, px(90), h, i18n_rtl() ? "\xE2\x80\xB9" : "\xE2\x80\xBA", BTN_PLAIN, ACT_PAGE_NEXT,
                0);
    return pw;
}

/* ================================================================ Tags page */

static int list_page, list_pages = 1;

static int row_h(void) { return px(118); }

static void list_layout(int *y0, int *per)
{
    int by;
    bottom_bar(&by);
    *y0 = HEADER_H + px(12);
    *per = (by - px(20) - *y0) / row_h();
    if (*per < 1)
        *per = 1;
    list_pages = tags_count() ? (tags_count() + *per - 1) / *per : 1;
    if (list_page >= list_pages)
        list_page = list_pages - 1;
}

static void tags_draw(void)
{
    char count[48];
    snprintf(count, sizeof(count), tr(S_TAGS_COUNT), tags_count());
    draw_header(tr(S_TAGS), 1, count);
    const int m = px(48), w = ui_W - 2 * m;
    int y0, per;
    list_layout(&y0, &per);
    int by, bh = bottom_bar(&by);
    if (!tags_count())
        draw_centered_text(tr(S_TAGS_EMPTY), y0, by - y0 - px(20), FS.summary + px(2), GFX_DARK);
    int rh = row_h(), sw = px(64), pen = px(48);
    for (int k = 0; k < per; k++) {
        const tag_t *t = tags_get(list_page * per + k);
        if (!t)
            break;
        int y = y0 + k * rh;
        tag_swatch(mx(m, sw), y + (rh - sw) / 2, sw, sw, t->color);
        /* Name, then its count under it. */
        int tx = m + sw + px(28), tw = w - (tx - m) - pen - px(110);
        int lh = text_line_height(FS.title_list), ml = text_line_height(FS.meta);
        int ty = y + (rh - lh - ml - px(4)) / 2;
        text_draw_simple(t->name, FS.title_list, TFONT_BOLD, mx(tx, tw), ty, tw, 1, align_start(), GFX_BLACK);
        char n[48];
        snprintf(n, sizeof(n), tr(S_TAG_ARTICLES_N), store_tag_article_count(t->id));
        text_draw_simple(n, FS.meta, TFONT_REGULAR, mx(tx, tw), ty + lh + px(4), tw, 1, align_start(), GFX_DARK);
        hit_add(0, y, ui_W, rh, ACT_TAG_OPEN, t->id);
        /* The pencil (edit) and the chevron (open). */
        int px0 = m + w - px(40) - px(36) - pen;
        icon_draw(ICON_PEN, mx(px0, pen), y + (rh - pen) / 2, pen, GFX_BLACK);
        draw_chevron_forward(m + w - px(36), y + (rh - px(36)) / 2, px(36), GFX_DARK);
        hit_add(mx(px0 - px(30), pen + px(60)), y, pen + px(60), rh, ACT_TAG_EDIT, t->id);
        if (k < per - 1 && list_page * per + k + 1 < tags_count())
            gfx_hline(m, y + rh - 1, w, px(2), GFX_LIGHT);
    }
    int pw = small_pager(m + w - px(300), by, bh, list_page, list_pages);
    draw_button(m, by, w - (pw ? pw + px(20) : 0), bh, tr(S_TAG_NEW), BTN_FILLED, ACT_TAG_NEW, 0);
}

static void tags_enter(void) {}

static int articles_tag; /* the tag whose articles are shown */
static int art_page;

static void tags_action(action_t a, int param)
{
    switch (a) {
    case ACT_TAG_OPEN:
        articles_tag = param;
        art_page = 0;
        ui_goto(SCR_TAG_ARTICLES);
        break;
    case ACT_TAG_EDIT:
        tag_edit_open(param, NULL);
        break;
    case ACT_TAG_NEW:
        tag_edit_open(0, NULL);
        break;
    case ACT_PAGE_PREV:
    case ACT_PAGE_NEXT: {
        int p = list_page + (a == ACT_PAGE_NEXT ? 1 : -1);
        if (p >= 0 && p < list_pages) {
            list_page = p;
            ui_refresh_screen(0);
        }
        break;
    }
    default:
        break;
    }
}

static void tags_page(int d) { tags_action(d > 0 ? ACT_PAGE_NEXT : ACT_PAGE_PREV, 0); }

void tags_open(void)
{
    list_page = 0;
    ui_goto(SCR_TAGS);
}

const screen_t screen_tags = {tags_enter, tags_draw, tags_action, tags_page};

/* ========================================================== a tag's articles */

static int *arts, narts, art_per = 1;

static int art_pages(void) { return narts ? (narts + art_per - 1) / art_per : 1; }

#define STRIP_H px(96) /* the tag's chip and count, under the header */

static void art_layout(int *y0, int *list_h, int *pager_y, int *pager_h)
{
    *y0 = HEADER_H + STRIP_H;
    *pager_h = px(84);
    *pager_y = ui_H - *pager_h - px(20);
    *list_h = *pager_y - *y0;
    art_per = article_rows_per_page(*list_h);
}

static void art_enter(void)
{
    /* Again on every return: an article may have lost the tag meanwhile. */
    free(arts);
    arts = NULL;
    narts = 0;
    int n = store_tag_article_count(articles_tag);
    arts = n ? malloc(sizeof(int) * (size_t)n) : NULL;
    for (int i = 0; arts && i < store_article_count(); i++)
        if (store_article_has_tag(i, articles_tag) && narts < n)
            arts[narts++] = i;
    int a, b, c, d;
    art_layout(&a, &b, &c, &d);
    if (art_page >= art_pages())
        art_page = art_pages() - 1;
}

static void art_draw(void)
{
    const tag_t *t = tags_by_id(articles_tag);
    int y0, list_h, pager_y, pager_h;
    art_layout(&y0, &list_h, &pager_y, &pager_h);
    draw_header(tr(S_TAGS), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    /* The tag as a chip, its count at the end side. */
    char count[48];
    snprintf(count, sizeof(count), tr(S_TAG_ARTICLES_N), narts);
    int cw = text_width(count, FS.meta, TFONT_REGULAR), chh = px(64), sy = HEADER_H + (STRIP_H - chh) / 2;
    if (t)
        tag_chip(m, sy, chh, t, NULL, FS.button, w - cw - px(40));
    text_draw_simple(count, FS.meta, TFONT_REGULAR, mx(m + w - cw, cw), sy + (chh - text_line_height(FS.meta)) / 2, cw,
                     1, align_end(), GFX_DARK);
    gfx_hline(m, HEADER_H + STRIP_H - px(2), w, px(2), GFX_LIGHT);
    if (!narts)
        draw_centered_text(tr(S_TAG_NO_ARTICLES), y0, list_h, FS.summary + px(4), GFX_DARK);
    int item_h = list_h / art_per;
    for (int k = 0; k < art_per; k++) {
        int i = art_page * art_per + k;
        if (i >= narts)
            break;
        int y = y0 + k * item_h;
        draw_article_row(arts[i], y, item_h, ACT_OPEN_ARTICLE, arts[i], -1);
        if (k < art_per - 1 && i + 1 < narts)
            gfx_hline(m, y + item_h - 1, ui_W - 2 * m, px(2), GFX_LIGHT);
    }
    gfx_hline(m, pager_y, ui_W - 2 * m, px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), pager_h - px(2), art_page, art_pages());
}

static void art_action(action_t a, int param)
{
    if (a == ACT_OPEN_ARTICLE)
        ui_open_article(param);
}

static void art_turn(int d)
{
    int p = art_page + d;
    if (p < 0 || p >= art_pages())
        return;
    art_page = p;
    ui_refresh_screen(0);
}

const screen_t screen_tag_articles = {art_enter, art_draw, art_action, art_turn};

/* ================================================================ editor */

static int ed_id; /* 0: a new tag */
static char ed_name[TAG_NAME_MAX * 4 + 1];
static int ed_color;
static void (*ed_done)(int id);

void tag_edit_open(int id, void (*done)(int id))
{
    const tag_t *t = id ? tags_by_id(id) : NULL;
    if (!t && !id && tags_count() >= TAGS_MAX) {
        char msg[200];
        snprintf(msg, sizeof(msg), tr(S_TAG_FULL), TAGS_MAX);
        ui_message(msg);
        return;
    }
    ed_id = t ? t->id : 0;
    snprintf(ed_name, sizeof(ed_name), "%s", t ? t->name : "");
    /* New tags start with the first color not used yet. */
    ed_color = t ? (int)t->color : 0;
    for (int c = 0; !t && c < TAG_COLORS; c++) {
        int used = 0;
        for (int i = 0; i < tags_count() && !used; i++)
            used = (int)tags_get(i)->color == c;
        if (!used) {
            ed_color = c;
            break;
        }
    }
    ed_done = done;
    ui_goto(SCR_TAG_EDIT);
}

static void ed_draw(void)
{
    draw_header(tr(ed_id ? S_TAG_EDIT : S_TAG_NEW), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = HEADER_H + px(30);

    /* Name field. */
    text_draw_simple(tr(S_TAG_NAME), FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_BLACK);
    y += text_line_height(FS.label) + px(12);
    int fh = px(96);
    gfx_fill(m, y, w, fh, GFX_WHITE);
    gfx_frame(m, y, w, fh, px(3), GFX_BLACK);
    int lh = text_line_height(FS.field), fw = w - px(48);
    text_draw_simple(ed_name[0] ? ed_name : tr(S_TAG_NAME_HINT), FS.field, TFONT_REGULAR, mx(m + px(24), fw),
                     y + (fh - lh) / 2, fw, 1, align_start(), ed_name[0] ? GFX_BLACK : GFX_GRAY);
    hit_add(m, y, w, fh, ACT_TAG_NAME, 0);
    y += fh + px(40);

    /* Colors: 5 x 2 swatches with their names; the chosen one framed thick. */
    text_draw_simple(tr(S_TAG_COLOR), FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_BLACK);
    y += text_line_height(FS.label) + px(16);
    int cw = w / 5, sw = px(112), nl = text_line_height(FS.meta), ch = sw + px(28) + nl + px(16);
    for (int c = 0; c < TAG_COLORS; c++) {
        int lx = m + (c % 5) * cw, cy = y + (c / 5) * ch;
        int sx = lx + (cw - sw) / 2;
        if (c == ed_color)
            gfx_frame(mx(sx - px(12), sw + px(24)), cy, sw + px(24), sw + px(24), px(6), GFX_BLACK);
        tag_swatch(mx(sx, sw), cy + px(12), sw, sw, c);
        text_draw_simple(tag_color_name(c), FS.meta, c == ed_color ? TFONT_BOLD : TFONT_REGULAR, mx(lx, cw),
                         cy + sw + px(30), cw, 1, TALIGN_CENTER, GFX_BLACK);
        hit_add(mx(lx, cw), cy, cw, ch, ACT_TAG_COLOR, c);
    }
    y += 2 * ch + px(10);
    y += text_draw_simple(tr(S_TAG_COLOR_NOTE), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 3, align_start(), GFX_DARK);
    y += px(36);

    /* How the tag will look. */
    if (ed_name[0]) {
        text_draw_simple(tr(S_TAG_PREVIEW), FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_BLACK);
        y += text_line_height(FS.label) + px(16);
        tag_t t = {ed_id, ed_name, (tag_color_t)ed_color};
        tag_chip(m, y, px(64), &t, NULL, FS.meta, w);
    }

    int by, bh = bottom_bar(&by);
    if (ed_id) {
        int half = (w - px(24)) / 2;
        draw_button(m, by, half, bh, tr(S_DELETE), BTN_OUTLINE, ACT_TAG_DELETE, 0);
        draw_button(m + half + px(24), by, half, bh, tr(S_SAVE), BTN_FILLED, ACT_TAG_SAVE, 0);
    } else {
        draw_button(m, by, w, bh, tr(S_SAVE), BTN_FILLED, ACT_TAG_SAVE, 0);
    }
}

static void on_name(const char *text, void *ud)
{
    (void)ud;
    if (!text)
        return;
    snprintf(ed_name, sizeof(ed_name), "%s", text);
    utf8_truncate(ed_name, sizeof(ed_name) - 1);
    ui_refresh_screen(0);
}

static void tag_error(tag_result_t r)
{
    char msg[200];
    if (r == TAG_TOO_MANY)
        snprintf(msg, sizeof(msg), tr(S_TAG_FULL), TAGS_MAX);
    else
        snprintf(msg, sizeof(msg), "%s", tr(r == TAG_DUPLICATE ? S_TAG_DUP : S_TAG_EMPTY_NAME));
    ui_message(msg);
}

static void on_delete(int yes, void *ud)
{
    (void)ud;
    if (!yes)
        return;
    tags_delete(ed_id);
    tags_save();
    store_save_index();
    store_save_sources();
    store_save_settings();
    ui_go_back();
}

static void ed_action(action_t a, int param)
{
    switch (a) {
    case ACT_TAG_NAME:
        platform_text_input(tr(S_TAG_NAME_TITLE), ed_name, TAG_NAME_MAX * 2, 0, on_name, NULL);
        break;
    case ACT_TAG_COLOR:
        ed_color = param;
        ui_refresh_screen(0);
        break;
    case ACT_TAG_SAVE: {
        tag_result_t r;
        int id = ed_id;
        if (ed_id) {
            r = tags_rename(ed_id, ed_name);
            if (r == TAG_OK)
                tags_set_color(ed_id, (tag_color_t)ed_color);
        } else {
            r = tags_add(ed_name, (tag_color_t)ed_color, &id);
        }
        if (r != TAG_OK) {
            tag_error(r);
            break;
        }
        tags_save();
        void (*done)(int) = ed_done;
        ed_done = NULL;
        ui_go_back();
        if (done)
            done(id);
        break;
    }
    case ACT_TAG_DELETE: {
        const tag_t *t = tags_by_id(ed_id);
        if (!t)
            break;
        char msg[400];
        snprintf(msg, sizeof(msg), tr(S_TAG_DELETE_Q), t->name, store_tag_article_count(ed_id),
                 store_tag_source_count(ed_id));
        ui_confirm(msg, tr(S_DELETE), on_delete, NULL);
        break;
    }
    default:
        break;
    }
}

static void ed_enter(void) {}

const screen_t screen_tag_edit = {ed_enter, ed_draw, ed_action, NULL};

/* ================================================================ picker */

typedef enum { PICK_ARTICLES, PICK_SOURCE } pick_mode_t;
static pick_mode_t pk_mode;
static char (*pk_ids)[17]; /* the articles, by id: indices move when the list changes */
static int pk_n;
static int pk_source, pk_tag;
static void (*pk_done)(int tag);
static int pk_page, pk_pages = 1;

void tag_pick_articles(const int *idx, int n)
{
    free(pk_ids);
    pk_ids = n > 0 ? calloc((size_t)n, sizeof(*pk_ids)) : NULL;
    pk_n = 0;
    for (int i = 0; pk_ids && i < n; i++) {
        const article_t *a = store_article(idx[i]);
        if (a)
            memcpy(pk_ids[pk_n++], a->id, 17);
    }
    if (!pk_n)
        return;
    pk_mode = PICK_ARTICLES;
    pk_page = 0;
    ui_goto(SCR_TAG_PICK);
}

void tag_pick_source(int source, int current, void (*done)(int tag))
{
    pk_mode = PICK_SOURCE;
    pk_source = source;
    pk_tag = current;
    pk_done = done;
    pk_page = 0;
    ui_goto(SCR_TAG_PICK);
}

/* For articles: how many of the chosen ones have the tag. */
static int pk_count(int tag)
{
    int n = 0;
    for (int i = 0; i < pk_n; i++)
        n += store_article_has_tag(store_find_article(pk_ids[i]), tag);
    return n;
}

/* Rows: in source mode "No tag" first (id 0), then every tag. */
static int pk_rows(void) { return tags_count() + (pk_mode == PICK_SOURCE); }
static int pk_row_tag(int r)
{
    if (pk_mode == PICK_SOURCE)
        return r == 0 ? 0 : tags_get(r - 1) ? tags_get(r - 1)->id : -1;
    return tags_get(r) ? tags_get(r)->id : -1;
}

static void pk_draw(void)
{
    const char *title = tr(pk_mode == PICK_SOURCE ? S_TAG_PICK_SOURCE : pk_n == 1 ? S_TAG_PICK_ONE : S_TAG_PICK_MANY);
    char count[48] = "";
    if (pk_mode == PICK_ARTICLES && pk_n > 1)
        snprintf(count, sizeof(count), tr(S_TAG_PICK_N), pk_n);
    draw_header(title, 1, count[0] ? count : NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = HEADER_H + px(24);
    const char *note = tr(pk_mode == PICK_SOURCE ? S_TAG_SOURCE_NOTE : pk_n == 1 ? S_TAG_PICK_NOTE : S_TAG_MANY_NOTE);
    y += text_draw_simple(note, FS.meta, TFONT_REGULAR, mx(m, w), y, w, 2, align_start(), GFX_DARK);
    y += px(16);

    int by, bh = bottom_bar(&by);
    int rh = px(104), per = (by - px(20) - y) / rh;
    if (per < 1)
        per = 1;
    pk_pages = pk_rows() ? (pk_rows() + per - 1) / per : 1;
    if (pk_page >= pk_pages)
        pk_page = pk_pages - 1;
    if (!tags_count())
        draw_centered_text(tr(S_TAG_NO_TAGS_PICK), y + (pk_mode == PICK_SOURCE ? rh : 0), px(300), FS.summary,
                           GFX_DARK);
    int box = px(52), sw = px(56);
    for (int k = 0; k < per; k++) {
        int r = pk_page * per + k;
        if (r >= pk_rows())
            break;
        int tag = pk_row_tag(r), ry = y + k * rh;
        const tag_t *t = tag > 0 ? tags_by_id(tag) : NULL;
        int state; /* 0 no, 1 yes, 2 some of the chosen articles */
        if (pk_mode == PICK_SOURCE) {
            state = pk_tag == tag;
        } else {
            int c = pk_count(tag);
            state = c == 0 ? 0 : c == pk_n ? 1 : 2;
        }
        int bx = m;
        if (pk_mode == PICK_SOURCE) { /* one choice: a radio mark */
            int rr = box / 2;
            gfx_circle(mx(bx, box) + rr, ry + rh / 2, rr, px(4), GFX_BLACK);
            if (state)
                gfx_circle(mx(bx, box) + rr, ry + rh / 2, rr - px(11), 0, GFX_BLACK);
        } else {
            draw_checkbox(mx(bx, box), ry + (rh - box) / 2, box, state == 1);
            if (state == 2) /* some: a dash */
                gfx_fill(mx(bx + box / 4, box / 2), ry + rh / 2 - px(3), box / 2, px(6), GFX_BLACK);
        }
        int tx = bx + box + px(28);
        if (t) {
            tag_swatch(mx(tx, sw), ry + (rh - sw) / 2, sw, sw, t->color);
            tx += sw + px(24);
        }
        int tw = m + w - tx, lh = text_line_height(FS.title_list);
        text_draw_simple(t ? t->name : tr(S_TAG_NONE), FS.title_list, state == 1 ? TFONT_BOLD : TFONT_REGULAR,
                         mx(tx, tw), ry + (rh - lh) / 2, tw, 1, align_start(), GFX_BLACK);
        hit_add(0, ry, ui_W, rh, ACT_TAG_PICK, tag);
        if (k < per - 1 && r + 1 < pk_rows())
            gfx_hline(m, ry + rh - 1, w, px(2), GFX_LIGHT);
    }

    int pw = small_pager(m + w - px(300), by, bh, pk_page, pk_pages);
    int left = w - (pw ? pw + px(20) : 0);
    if (pk_mode == PICK_ARTICLES) {
        int half = (left - px(24)) / 2;
        draw_button(m, by, half, bh, tr(S_TAG_NEW), BTN_OUTLINE, ACT_TAG_NEW, 0);
        draw_button(m + half + px(24), by, half, bh, tr(S_DONE), BTN_FILLED, ACT_BACK, 0);
    } else {
        draw_button(m, by, left, bh, tr(S_TAG_NEW), BTN_OUTLINE, ACT_TAG_NEW, 0);
    }
}

/* Adds (on) or takes off a tag for every chosen article. */
static void pk_apply(int tag, int on)
{
    int full = 0;
    for (int i = 0; i < pk_n; i++) {
        int a = store_find_article(pk_ids[i]);
        if (a < 0)
            continue;
        if (on && !store_article_has_tag(a, tag) && store_article(a)->ntags >= ARTICLE_TAGS_MAX)
            full++;
        store_article_set_tag(a, tag, on);
    }
    store_save_index();
    if (full) {
        char msg[160];
        snprintf(msg, sizeof(msg), tr(S_TAG_MAX_ART), ARTICLE_TAGS_MAX);
        ui_message(msg);
    }
}

static void pk_choose_source(int tag)
{
    void (*done)(int) = pk_done;
    pk_done = NULL;
    ui_go_back();
    if (done)
        done(tag);
}

static void on_new_tag(int id)
{
    /* Back on the picker: the new tag is chosen for the articles or the source. */
    if (pk_mode == PICK_ARTICLES) {
        pk_apply(id, 1);
        ui_refresh_screen(0);
    } else {
        pk_choose_source(id);
    }
}

static void pk_action(action_t a, int param)
{
    switch (a) {
    case ACT_TAG_PICK:
        if (pk_mode == PICK_SOURCE) {
            pk_choose_source(param);
        } else if (param > 0) {
            pk_apply(param, pk_count(param) < pk_n); /* not on all of them: add */
            if (!ui_dialog_active())
                ui_refresh_screen(0);
        }
        break;
    case ACT_TAG_NEW:
        tag_edit_open(0, on_new_tag);
        break;
    case ACT_BACK:
        ui_go_back();
        break;
    case ACT_PAGE_PREV:
    case ACT_PAGE_NEXT: {
        int p = pk_page + (a == ACT_PAGE_NEXT ? 1 : -1);
        if (p >= 0 && p < pk_pages) {
            pk_page = p;
            ui_refresh_screen(0);
        }
        break;
    }
    default:
        break;
    }
}

static void pk_turn(int d) { pk_action(d > 0 ? ACT_PAGE_NEXT : ACT_PAGE_PREV, 0); }
static void pk_enter(void) {}

const screen_t screen_tag_pick = {pk_enter, pk_draw, pk_action, pk_turn};
