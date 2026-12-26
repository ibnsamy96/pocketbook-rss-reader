/* Main screen: the articles that pass the filters, newest first, one page
 * at a time. */
#include "export.h"
#include "icons.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int page;
static int per_page = 4;

/* Store indices of the articles shown (those passing the filters). */
static int *view;
static int nview, capview;

static void rebuild_view(void)
{
    int n = store_article_count();
    if (n > capview) {
        int *nv = realloc(view, sizeof(int) * (size_t)n);
        if (!nv)
            return;
        view = nv;
        capview = n;
    }
    nview = 0;
    for (int i = 0; i < n; i++)
        if (store_article_matches(i))
            view[nview++] = i;
}

/* Select mode: a tick per article (by index; the list cannot change while
 * selecting, because Refresh is hidden). */
static int selecting;
static unsigned char *sel;
static int sel_n;

static int sel_count(void)
{
    int c = 0;
    for (int i = 0; i < sel_n; i++)
        c += sel[i];
    return c;
}

/* Every shown article is ticked. */
static int sel_all_shown(void)
{
    for (int k = 0; k < nview; k++)
        if (view[k] >= sel_n || !sel[view[k]])
            return 0;
    return nview > 0;
}

static void keep_in_view(int first);
static int first_visible(void);

static void select_begin(void)
{
    int first = first_visible();
    free(sel);
    sel_n = store_article_count();
    sel = calloc(sel_n ? (size_t)sel_n : 1, 1);
    selecting = 1;
    keep_in_view(first); /* the "Select all" row leaves room for fewer rows */
}

static void select_end(void)
{
    int first = first_visible();
    free(sel);
    sel = NULL;
    sel_n = 0;
    selecting = 0;
    keep_in_view(first);
}

int list_selecting(void) { return selecting; }

void list_select_cancel(void)
{
    select_end();
    ui_refresh_screen(1);
}

static int all_h(void) { return selecting && nview ? px(96) : 0; }

static void layout(int *list_y, int *list_h, int *item_h, int *pager_y, int *pager_h, int *bar_y, int *bar_h)
{
    *bar_h = px(124);
    *pager_h = px(84);
    *bar_y = ui_H - *bar_h;
    *pager_y = *bar_y - *pager_h;
    *list_y = px(116) + all_h();
    *list_h = *pager_y - *list_y;
    per_page = article_rows_per_page(*list_h);
    *item_h = *list_h / per_page;
}

static int pages(void) { return nview ? (nview + per_page - 1) / per_page : 1; }

/* The store index of the first article on the page, or -1. */
static int first_visible(void)
{
    int k = page * per_page;
    return k >= 0 && k < nview ? view[k] : -1;
}

int list_first_visible(void) { return first_visible(); }

/* Recomputes the rows per page and turns to the page showing article first. */
static void keep_in_view(int first)
{
    int a, b, c, d, e, f, g;
    layout(&a, &b, &c, &d, &e, &f, &g);
    if (first >= 0)
        page = list_page_of(first);
}

int list_page_of(int index)
{
    for (int k = 0; k < nview; k++)
        if (view[k] == index)
            return per_page > 0 ? k / per_page : 0;
    return 0;
}

void list_reset(void) { page = 0; }

void list_filters_changed(void)
{
    page = 0;
    rebuild_view();
}

void list_draw_header(void)
{
    char count[64] = "";
    int total = store_article_count();
    if (store_filter_active())
        snprintf(count, sizeof(count), tr(S_ARTICLES_FILTERED), nview, total);
    else if (total)
        snprintf(count, sizeof(count), tr(S_ARTICLES_COUNT), total);
    header_btn_t b[5] = {{ICON_SEARCH, NULL, ACT_SEARCH, 0},
                         {store_filter_active() ? ICON_FILTER_ON : ICON_FILTER, NULL, ACT_FILTERS, 0},
                         {ICON_TAG, NULL, ACT_TAGS, 0},
                         {ICON_CHART, NULL, ACT_STATS, 0},
                         {ICON_CROSS, NULL, ACT_FILTER_CLEAR, 0}};
    draw_header_buttons(HEADER_BRAND, 0, count, b, store_filter_active() ? 5 : 4);
}

static void enter(void)
{
    if (store_filter_prune())
        store_save_settings();
    rebuild_view();
    int a, b, c, d, e, f, g;
    layout(&a, &b, &c, &d, &e, &f, &g);
    if (page >= pages())
        page = pages() - 1;
}

static void draw_toolbar(int y, int h)
{
    gfx_hline(0, y, ui_W, px(4), GFX_BLACK);
    static const str_id labels[4] = {S_REFRESH, S_SELECT, S_NOTES, S_SETTINGS};
    static const action_t acts[4] = {ACT_REFRESH, ACT_SELECT_MODE, ACT_NOTES, ACT_SETTINGS};
    /* Select mode: Mark read or unread, and Star or Unstar, by what is ticked
     * (unread or unstarred ones first). */
    int any_unread = 0, any_unstarred = 0, any = 0;
    for (int i = 0; selecting && i < sel_n; i++)
        if (sel[i]) {
            const article_t *a = store_article(i);
            any = 1;
            any_unread |= a && !a->read;
            any_unstarred |= a && !a->starred;
        }
    int to_read = !any || any_unread, to_star = !any || any_unstarred;
    const str_id sel_labels[5] = {to_read ? S_MARK_READ : S_MARK_UNREAD, to_star ? S_STAR : S_UNSTAR, S_TAG_BTN,
                                  S_DELETE, S_DONE};
    const action_t sel_acts[5] = {to_read ? ACT_MARK_READ : ACT_MARK_UNREAD, to_star ? ACT_STAR : ACT_UNSTAR,
                                  ACT_TAG_SELECTED, ACT_DELETE_SELECTED, ACT_SELECT_DONE};
    int n = selecting ? 5 : 4;
    int bw = ui_W / n;
    for (int i = 0; i < n; i++) {
        int lx = i * bw, w = i == n - 1 ? ui_W - lx : bw;
        draw_button(lx, y + px(4), w, h - px(4), tr(selecting ? sel_labels[i] : labels[i]), BTN_PLAIN,
                    selecting ? sel_acts[i] : acts[i], 0);
        if (i > 0)
            gfx_vline(mx(lx, 1), y + px(26), h - px(52), px(2), GFX_GRAY);
    }
}

static void draw(void)
{
    int list_y, list_h, item_h, pager_y, pager_h, bar_y, bar_h;
    rebuild_view();
    layout(&list_y, &list_h, &item_h, &pager_y, &pager_h, &bar_y, &bar_h);
    if (page >= pages())
        page = pages() - 1;

    int n = nview;
    char count[64] = "";
    if (selecting) {
        snprintf(count, sizeof(count), tr(S_SELECTED_N), sel_count());
        draw_header_button(tr(S_SELECT_ARTICLES), 0, count, ICON_BOOKS, tr(S_BOOK_BTN), ACT_MAKE_BOOK);
        if (n) {
            /* "Select all" row, as in Manage sources: the shown articles. */
            const int m = px(40), box = px(56), ay = px(116), ah = all_h();
            draw_checkbox(mx(m, box), ay + (ah - box) / 2, box, sel_all_shown());
            int lw = ui_W - 2 * m - box - px(28);
            text_draw_simple(tr(S_SELECT_ALL), FS.label + px(2), TFONT_BOLD, mx(m + box + px(28), lw),
                             ay + (ah - text_line_height(FS.label + px(2))) / 2, lw, 1, align_start(), GFX_BLACK);
            hit_add(0, ay, ui_W, ah, ACT_SELECT_ALL, 0);
            gfx_hline(m, list_y - px(2), ui_W - 2 * m, px(2), GFX_GRAY);
        }
    } else {
        list_draw_header();
    }

    if (n == 0 && store_article_count() > 0) {
        /* Nothing passes the filters. */
        int bw = px(460), bh = px(104), th = text_line_height(FS.summary + px(4));
        int ty = list_y + list_h / 2 - th - px(40);
        draw_centered_text(tr(S_FILTER_NONE), ty, th, FS.summary + px(4), GFX_DARK);
        draw_button((ui_W - bw) / 2, ty + th + px(40), bw, bh, tr(S_FILTER_CLEAR), BTN_OUTLINE, ACT_FILTER_CLEAR, 0);
    } else if (n == 0) {
        draw_centered_text(tr(S_EMPTY_LIST), list_y, list_h, FS.summary + px(4), GFX_DARK);
    } else {
        const int m = px(40);
        for (int k = 0; k < per_page; k++) {
            int pos = page * per_page + k;
            if (pos >= n)
                break;
            int idx = view[pos];
            int y = list_y + k * item_h;
            if (selecting)
                draw_article_row(idx, y, item_h, ACT_TOGGLE, idx, idx < sel_n && sel[idx]);
            else
                draw_article_row(idx, y, item_h, ACT_OPEN_ARTICLE, idx, -1);
            if (k < per_page - 1 && pos + 1 < n)
                gfx_hline(m, y + item_h - 1, ui_W - 2 * m, px(2), GFX_LIGHT);
        }
    }
    gfx_hline(px(40), pager_y, ui_W - px(80), px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), pager_h - px(2), page, pages());
    draw_toolbar(bar_y, bar_h);
}

static void on_delete(int yes, void *ud)
{
    (void)ud;
    if (!yes)
        return;
    int n = 0;
    char **ids = malloc(sizeof(char *) * (size_t)(sel_n ? sel_n : 1));
    for (int i = 0; ids && i < sel_n; i++)
        if (sel[i] && store_article(i))
            ids[n++] = strdup(store_article(i)->id);
    store_delete_articles(ids, n);
    for (int i = 0; i < n; i++)
        free(ids[i]);
    free(ids);
    select_end();
    rebuild_view();
    if (page >= pages())
        page = pages() - 1;
}

static void mark_selected(int read)
{
    for (int i = 0; i < sel_n; i++)
        if (sel[i])
            store_set_read(i, read);
    store_save_index();
    memset(sel, 0, (size_t)sel_n);
    rebuild_view(); /* with a read filter, marked articles leave the list */
    ui_refresh_screen(0);
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_OPEN_ARTICLE:
        ui_open_article(param);
        break;
    case ACT_REFRESH:
        ui_do_refresh();
        break;
    case ACT_SELECT_MODE:
        if (nview == 0)
            break;
        select_begin();
        ui_refresh_screen(1);
        break;
    case ACT_SELECT_DONE:
        list_select_cancel();
        break;
    case ACT_TOGGLE:
        if (param >= 0 && param < sel_n) {
            sel[param] = !sel[param];
            ui_refresh_screen(0);
        }
        break;
    case ACT_SELECT_ALL: {
        int all = sel_all_shown();
        memset(sel, 0, (size_t)sel_n);
        for (int k = 0; !all && k < nview; k++)
            if (view[k] < sel_n)
                sel[view[k]] = 1;
        ui_refresh_screen(0);
        break;
    }
    case ACT_MARK_READ:
    case ACT_MARK_UNREAD:
        if (sel_count() == 0)
            ui_message(tr(S_SELECT_ARTICLES_FIRST));
        else
            mark_selected(a == ACT_MARK_READ);
        break;
    case ACT_STAR:
    case ACT_UNSTAR:
        if (sel_count() == 0) {
            ui_message(tr(S_SELECT_ARTICLES_FIRST));
            break;
        }
        for (int i = 0; i < sel_n; i++)
            if (sel[i])
                store_set_starred(i, a == ACT_STAR);
        store_save_index();
        memset(sel, 0, (size_t)sel_n);
        rebuild_view(); /* with a star filter, they may leave the list */
        ui_refresh_screen(0);
        break;
    case ACT_TAG_SELECTED: {
        if (sel_count() == 0) {
            ui_message(tr(S_SELECT_ARTICLES_FIRST));
            break;
        }
        int *idx = malloc(sizeof(int) * (size_t)sel_count()), k = 0;
        for (int i = 0; idx && i < sel_n; i++)
            if (sel[i])
                idx[k++] = i;
        tag_pick_articles(idx, k);
        free(idx);
        break;
    }
    case ACT_MAKE_BOOK: {
        int n = sel_count();
        if (n == 0) {
            ui_message(tr(S_SELECT_ARTICLES_FIRST));
            break;
        }
        if (n > BOOK_MAX_ARTICLES) {
            char msg[256];
            snprintf(msg, sizeof(msg), tr(S_BOOK_TOO_MANY), BOOK_MAX_ARTICLES, n);
            ui_message(msg);
            break;
        }
        /* In the list's order; any chosen article not shown (a filter
         * changed) after them. */
        int *idx = malloc(sizeof(int) * (size_t)n), k = 0;
        char *done = calloc((size_t)(sel_n ? sel_n : 1), 1);
        for (int v = 0; idx && done && v < nview; v++)
            if (view[v] < sel_n && sel[view[v]] && !done[view[v]]) {
                idx[k++] = view[v];
                done[view[v]] = 1;
            }
        for (int i = 0; idx && done && i < sel_n && k < n; i++)
            if (sel[i] && !done[i])
                idx[k++] = i;
        if (k)
            book_open(idx, k);
        free(idx);
        free(done);
        break;
    }
    case ACT_DELETE_SELECTED: {
        if (sel_count() == 0) {
            ui_message(tr(S_SELECT_ARTICLES_FIRST));
            break;
        }
        char q[256];
        snprintf(q, sizeof(q), tr(S_DELETE_ARTICLES_Q), sel_count());
        ui_confirm(q, tr(S_DELETE), on_delete, NULL);
        break;
    }
    case ACT_SETTINGS:
        ui_goto(SCR_SETTINGS);
        break;
    case ACT_SEARCH:
        search_start();
        break;
    case ACT_TAGS:
        tags_open();
        break;
    case ACT_STATS:
        stats_open();
        break;
    case ACT_NOTES:
        notes_open();
        break;
    case ACT_FILTERS:
        filters_open();
        break;
    case ACT_FILTER_CLEAR:
        filters_clear();
        break;
    default:
        break;
    }
}

static void page_turn(int delta)
{
    rebuild_view();
    int p = page + delta;
    if (p < 0 || p >= pages())
        return;
    page = p;
    ui_refresh_screen(0);
}

const screen_t screen_list = {enter, draw, action, page_turn};
