/* Main screen: all articles, newest first, one page at a time. */
#include "icons.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>

static int page;
static int per_page = 4;

static void layout(int *list_y, int *list_h, int *item_h, int *pager_y, int *pager_h, int *bar_y, int *bar_h)
{
    *bar_h = px(124);
    *pager_h = px(84);
    *bar_y = ui_H - *bar_h;
    *pager_y = *bar_y - *pager_h;
    *list_y = px(116);
    *list_h = *pager_y - *list_y;
    per_page = article_rows_per_page(*list_h);
    *item_h = *list_h / per_page;
}

static int pages(void)
{
    int n = store_article_count();
    return n ? (n + per_page - 1) / per_page : 1;
}

int list_page_of(int index) { return per_page > 0 ? index / per_page : 0; }

void list_reset(void) { page = 0; }

static void enter(void)
{
    int a, b, c, d, e, f, g;
    layout(&a, &b, &c, &d, &e, &f, &g);
    if (page >= pages())
        page = pages() - 1;
}

static void draw_toolbar(int y, int h)
{
    gfx_hline(0, y, ui_W, px(4), GFX_BLACK);
    static const str_id labels[4] = {S_REFRESH, S_MANAGE, S_IMPORT, S_SETTINGS};
    static const action_t acts[4] = {ACT_REFRESH, ACT_SOURCES, ACT_IMPORT, ACT_SETTINGS};
    int bw = ui_W / 4;
    for (int i = 0; i < 4; i++) {
        int lx = i * bw, w = i == 3 ? ui_W - lx : bw;
        draw_button(lx, y + px(4), w, h - px(4), tr(labels[i]), BTN_PLAIN, acts[i], 0);
        if (i > 0)
            gfx_vline(mx(lx, 1), y + px(26), h - px(52), px(2), GFX_GRAY);
    }
}

static void draw(void)
{
    int list_y, list_h, item_h, pager_y, pager_h, bar_y, bar_h;
    layout(&list_y, &list_h, &item_h, &pager_y, &pager_h, &bar_y, &bar_h);
    if (page >= pages())
        page = pages() - 1;

    char count[64] = "";
    if (store_article_count())
        snprintf(count, sizeof(count), tr(S_ARTICLES_COUNT), store_article_count());
    draw_header_button(tr(S_APP_TITLE), 0, count, ICON_SEARCH, NULL, ACT_SEARCH);

    int n = store_article_count();
    if (n == 0) {
        draw_centered_text(tr(S_EMPTY_LIST), list_y, list_h, FS.summary + px(4), GFX_DARK);
    } else {
        const int m = px(40);
        for (int k = 0; k < per_page; k++) {
            int idx = page * per_page + k;
            if (idx >= n)
                break;
            int y = list_y + k * item_h;
            draw_article_row(idx, y, item_h, ACT_OPEN_ARTICLE, idx);
            if (k < per_page - 1 && idx + 1 < n)
                gfx_hline(m, y + item_h - 1, ui_W - 2 * m, px(2), GFX_LIGHT);
        }
    }
    gfx_hline(px(40), pager_y, ui_W - px(80), px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), pager_h - px(2), page, pages());
    draw_toolbar(bar_y, bar_h);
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
    case ACT_SOURCES:
        ui_goto(SCR_SOURCES);
        break;
    case ACT_IMPORT:
        ui_goto(SCR_IMPORT);
        break;
    case ACT_SETTINGS:
        ui_goto(SCR_SETTINGS);
        break;
    case ACT_SEARCH:
        search_start();
        break;
    default:
        break;
    }
}

static void page_turn(int delta)
{
    int p = page + delta;
    if (p < 0 || p >= pages())
        return;
    page = p;
    ui_refresh_screen(0);
}

const screen_t screen_list = {enter, draw, action, page_turn};
