/* Sources screen: view and delete sources. */
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>

static int page, per_page = 6;
static int pending_delete = -1;

static int pages(void)
{
    int n = store_source_count();
    return n ? (n + per_page - 1) / per_page : 1;
}

static void enter(void)
{
    if (page >= pages())
        page = pages() - 1;
}

static void draw(void)
{
    draw_header(tr(S_SOURCES), 1, NULL);
    const int m = px(40);
    int bar_h = px(124), pager_h = px(84);
    int bar_y = ui_H - bar_h, pager_y = bar_y - pager_h;
    int list_y = px(116), list_h = pager_y - list_y;
    per_page = list_h / px(168);
    if (per_page < 1)
        per_page = 1;
    int row_h = list_h / per_page;
    if (page >= pages())
        page = pages() - 1;

    int n = store_source_count();
    if (n == 0)
        draw_centered_text(tr(S_NO_SOURCES), list_y, list_h, FS.summary + px(4), GFX_DARK);

    int del_w = px(190), del_h = px(80);
    for (int k = 0; k < per_page; k++) {
        int i = page * per_page + k;
        if (i >= n)
            break;
        const source_t *s = store_source(i);
        int y = list_y + k * row_h;
        int tw = ui_W - 2 * m - del_w - px(30);
        int cy = y + px(24);
        cy += text_draw_simple(s->name, FS.title_list, TFONT_BOLD, mx(m, tw), cy, tw, 1, align_start(), GFX_BLACK);
        cy += px(4);
        /* URLs are always left-to-right. */
        cy += text_draw_dir(s->url, FS.small, TFONT_REGULAR, mx(m, tw), cy, tw, 1, align_start(), GFX_DARK, TDIR_LTR);
        if (s->imported)
            text_draw_simple(tr(S_IMPORTED_TAG), FS.small, TFONT_REGULAR, mx(m, tw), cy + px(4), tw, 1, align_start(),
                             GFX_DARK);
        draw_button(ui_W - m - del_w, y + (row_h - del_h) / 2, del_w, del_h, tr(S_DELETE), BTN_OUTLINE,
                    ACT_DELETE_SOURCE, i);
        if (k < per_page - 1 && i + 1 < n)
            gfx_hline(m, y + row_h - 1, ui_W - 2 * m, px(2), GFX_LIGHT);
    }
    gfx_hline(m, pager_y, ui_W - 2 * m, px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), pager_h - px(2), page, pages());

    /* Add / import from here too. */
    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    draw_button(0, bar_y + px(4), ui_W / 2, bar_h - px(4), tr(S_ADD_SOURCE), BTN_PLAIN, ACT_ADD_SOURCE, 0);
    gfx_vline(ui_W / 2, bar_y + px(26), bar_h - px(52), px(2), GFX_GRAY);
    draw_button(ui_W / 2, bar_y + px(4), ui_W - ui_W / 2, bar_h - px(4), tr(S_IMPORT), BTN_PLAIN, ACT_IMPORT, 0);
}

static void on_delete(int yes, void *ud)
{
    (void)ud;
    if (yes && pending_delete >= 0 && pending_delete < store_source_count()) {
        store_remove_source(pending_delete);
        store_save_sources();
        store_save_settings(); /* remembers ignored imported sources */
        store_prune(STORE_MAX_PER_SOURCE);
        store_save_index();
        list_reset();
    }
    pending_delete = -1;
}

static void action(action_t a, int param)
{
    if (a == ACT_DELETE_SOURCE) {
        const source_t *s = store_source(param);
        if (!s)
            return;
        pending_delete = param;
        char msg[512];
        snprintf(msg, sizeof(msg), "%s\n%s", tr(S_DELETE_SOURCE_Q), s->name);
        ui_confirm(msg, tr(S_DELETE), on_delete, NULL);
    } else if (a == ACT_ADD_SOURCE) {
        ui_goto(SCR_ADD);
    } else if (a == ACT_IMPORT) {
        ui_goto(SCR_IMPORT);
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

const screen_t screen_sources = {enter, draw, action, page_turn};
