/* Search results: articles matching the query, in the main list's style. */
#include "icons.h"
#include "platform.h"
#include "search.h"
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char query[256];
static int *results, nresults, page, per_page = 1;

static int pages(void) { return nresults ? (nresults + per_page - 1) / per_page : 1; }

/* The query, embedded in its own direction so it never mixes with the
 * surrounding text of the other language. */
static void quoted_query(char *buf, size_t n)
{
    snprintf(buf, n, "%s%s\xE2\x80\xAC", text_is_rtl(query) ? "\xE2\x80\xAB" : "\xE2\x80\xAA", query);
}

static void on_query(const char *text, void *ud)
{
    (void)ud;
    if (!text)
        return;
    char *q = xstrdup(text);
    str_trim(q);
    if (*q) {
        snprintf(query, sizeof(query), "%s", q);
        free(results);
        nresults = search_articles(query, &results);
        if (nresults < 0)
            nresults = 0;
        page = 0;
        if (ui_current() == SCR_SEARCH)
            ui_refresh_screen(1);
        else
            ui_goto(SCR_SEARCH);
    }
    free(q);
}

void search_start(void)
{
    platform_text_input(tr(S_SEARCH_TITLE), query, (int)sizeof(query) - 1, 0, on_query, NULL);
}

static void layout(int *box_y, int *box_h, int *list_y, int *list_h, int *pager_y, int *pager_h)
{
    *box_y = px(116) + px(24);
    *box_h = px(100);
    *pager_h = px(84);
    *pager_y = ui_H - *pager_h - px(20);
    *list_y = *box_y + *box_h + px(16);
    *list_h = *pager_y - *list_y;
    per_page = article_rows_per_page(*list_h);
}

static void enter(void)
{
    int a, b, c, d, e, f;
    layout(&a, &b, &c, &d, &e, &f);
    if (page >= pages())
        page = pages() - 1;
}

static void draw(void)
{
    int box_y, box_h, list_y, list_h, pager_y, pager_h;
    layout(&box_y, &box_h, &list_y, &list_h, &pager_y, &pager_h);
    if (page >= pages())
        page = pages() - 1;

    char count[64];
    snprintf(count, sizeof(count), tr(S_RESULTS_N), nresults);
    draw_header(tr(S_SEARCH), 1, count);

    /* The query in a search box; tapping it searches again. */
    const int m = px(40), w = ui_W - 2 * m, is = px(48);
    gfx_frame(m, box_y, w, box_h, px(3), GFX_BLACK);
    icon_draw(ICON_SEARCH, mx(m + px(24), is), box_y + (box_h - is) / 2, is, GFX_BLACK);
    int tx = m + px(24) + is + px(20), tw = w - (tx - m) - px(24);
    int lh = text_line_height(FS.field);
    text_draw_simple(query, FS.field, TFONT_REGULAR, mx(tx, tw), box_y + (box_h - lh) / 2, tw, 1, align_start(),
                     GFX_BLACK);
    hit_add(m, box_y, w, box_h, ACT_SEARCH, 0);

    if (nresults == 0) {
        char q[300], msg[400];
        quoted_query(q, sizeof(q));
        snprintf(msg, sizeof(msg), tr(S_NO_RESULTS), q);
        draw_centered_text(msg, list_y, list_h, FS.summary + px(4), GFX_DARK);
    }
    int item_h = list_h / per_page;
    for (int k = 0; k < per_page; k++) {
        int i = page * per_page + k;
        if (i >= nresults)
            break;
        int y = list_y + k * item_h;
        draw_article_row(results[i], y, item_h, ACT_OPEN_ARTICLE, results[i], -1);
        if (k < per_page - 1 && i + 1 < nresults)
            gfx_hline(m, y + item_h - 1, ui_W - 2 * m, px(2), GFX_LIGHT);
    }
    gfx_hline(m, pager_y, ui_W - 2 * m, px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), pager_h - px(2), page, pages());
}

static void action(action_t a, int param)
{
    if (a == ACT_OPEN_ARTICLE)
        ui_open_article(param);
    else if (a == ACT_SEARCH)
        search_start();
}

static void page_turn(int delta)
{
    int p = page + delta;
    if (p < 0 || p >= pages())
        return;
    page = p;
    ui_refresh_screen(0);
}

const screen_t screen_search = {enter, draw, action, page_turn};
