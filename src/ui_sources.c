/* Manage sources: every source with a checkbox for bulk deletion; tapping a
 * row opens its details. Bottom bar: Add, Delete, Import, Export. */
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int page, per_page = 5;

/* ---- selection, kept by URL so it survives edits and reordering */
static char **sel;
static int nsel;

static int sel_find(const char *url)
{
    for (int k = 0; k < nsel; k++)
        if (strcmp(sel[k], url) == 0)
            return k;
    return -1;
}

static void sel_clear(void)
{
    for (int k = 0; k < nsel; k++)
        free(sel[k]);
    free(sel);
    sel = NULL;
    nsel = 0;
}

static void sel_remove_at(int k)
{
    free(sel[k]);
    sel[k] = sel[--nsel];
}

static void sel_add(const char *url)
{
    if (sel_find(url) >= 0)
        return;
    char **ns = realloc(sel, sizeof(char *) * (nsel + 1));
    if (!ns)
        return;
    sel = ns;
    sel[nsel++] = xstrdup(url);
}

/* Drops selected URLs that are no longer sources. */
static void sel_prune(void)
{
    for (int k = nsel - 1; k >= 0; k--) {
        int found = 0;
        for (int i = 0; i < store_source_count() && !found; i++)
            found = strcmp(store_source(i)->url, sel[k]) == 0;
        if (!found)
            sel_remove_at(k);
    }
}

static int pages(void)
{
    int n = store_source_count();
    return n ? (n + per_page - 1) / per_page : 1;
}

static void enter(void)
{
    sel_prune();
    if (page >= pages())
        page = pages() - 1;
}

static void draw(void)
{
    char head_end[48] = "";
    if (nsel)
        snprintf(head_end, sizeof(head_end), tr(S_SELECTED_N), nsel);
    draw_header(tr(S_SOURCES), 1, head_end);

    const int m = px(40), box = px(52);
    int bar_h = px(124), pager_h = px(84), all_h = px(96);
    int bar_y = ui_H - bar_h, pager_y = bar_y - pager_h;
    int all_y = px(116), list_y = all_y + all_h, list_h = pager_y - list_y;
    per_page = list_h / px(176);
    if (per_page < 1)
        per_page = 1;
    int row_h = list_h / per_page;
    if (page >= pages())
        page = pages() - 1;
    int n = store_source_count();

    /* "Select all" row. */
    if (n) {
        int all = nsel == n;
        draw_checkbox(mx(m, box), all_y + (all_h - box) / 2, box, all);
        int lw = ui_W - 2 * m - box - px(28);
        text_draw_simple(tr(S_SELECT_ALL), FS.label + px(2), TFONT_BOLD, mx(m + box + px(28), lw),
                         all_y + (all_h - text_line_height(FS.label + px(2))) / 2, lw, 1, align_start(), GFX_BLACK);
        hit_add(0, all_y, ui_W, all_h, ACT_SELECT_ALL, 0);
        gfx_hline(m, list_y - px(2), ui_W - 2 * m, px(2), GFX_GRAY);
    } else {
        draw_centered_text(tr(S_NO_SOURCES), list_y, list_h, FS.summary + px(4), GFX_DARK);
    }

    const char *chev = i18n_rtl() ? "\xE2\x80\xB9" : "\xE2\x80\xBA";
    int chev_w = px(40);
    for (int k = 0; k < per_page; k++) {
        int i = page * per_page + k;
        if (i >= n)
            break;
        const source_t *s = store_source(i);
        int y = list_y + k * row_h;
        int tx = m + box + px(28), tw = ui_W - tx - m - chev_w - px(10);

        /* The row opens the details; the checkbox column toggles selection
         * (hits are matched last-added first). */
        hit_add(0, y, ui_W, row_h, ACT_OPEN_SOURCE, i);
        hit_add(mx(0, m + box + px(20)), y, m + box + px(20), row_h, ACT_TOGGLE, i);
        draw_checkbox(mx(m, box), y + (row_h - box) / 2, box, sel_find(s->url) >= 0);

        int cy = y + px(22);
        cy += text_draw_simple(s->name, FS.title_list, TFONT_BOLD, mx(tx, tw), cy, tw, 1, align_start(), GFX_BLACK);
        cy += px(4);
        /* URLs are always left-to-right. */
        cy += text_draw_dir(s->url, FS.small, TFONT_REGULAR, mx(tx, tw), cy, tw, 1, align_start(), GFX_DARK, TDIR_LTR);
        char info[256];
        int na = store_source_articles(s->url, NULL);
        int k2 = snprintf(info, sizeof(info), "%s", s->imported ? tr(S_IMPORTED_TAG) : tr(S_TYPE_MANUAL));
        snprintf(info + k2, sizeof(info) - k2, "  \xC2\xB7  ");
        k2 = (int)strlen(info);
        snprintf(info + k2, sizeof(info) - k2, tr(S_SAVED_ARTICLES), na);
        text_draw_dir(info, FS.small, TFONT_REGULAR, mx(tx, tw), cy + px(4), tw, 1, align_start(), GFX_DARK,
                      i18n_rtl() ? TDIR_RTL : TDIR_LTR);

        int ch = text_line_height(FS.title_list);
        text_draw_simple(chev, FS.title_list, TFONT_BOLD, mx(ui_W - m - chev_w, chev_w), y + (row_h - ch) / 2, chev_w, 1,
                         align_end(), GFX_GRAY);
        if (k < per_page - 1 && i + 1 < n)
            gfx_hline(m, y + row_h - 1, ui_W - 2 * m, px(2), GFX_LIGHT);
    }
    gfx_hline(m, pager_y, ui_W - 2 * m, px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), pager_h - px(2), page, pages());

    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    static const str_id labels[4] = {S_ADD, S_DELETE, S_IMPORT, S_EXPORT};
    static const action_t acts[4] = {ACT_ADD_SOURCE, ACT_DELETE_SELECTED, ACT_IMPORT, ACT_EXPORT};
    int w = ui_W / 4;
    for (int b = 0; b < 4; b++) {
        int lx = b * w, bw = b == 3 ? ui_W - lx : w;
        draw_button(lx, bar_y + px(4), bw, bar_h - px(4), tr(labels[b]), BTN_PLAIN, acts[b], 0);
        if (b)
            gfx_vline(mx(lx, 0), bar_y + px(26), bar_h - px(52), px(2), GFX_GRAY);
    }
}

static void on_delete(int yes, void *ud)
{
    (void)ud;
    if (!yes)
        return;
    for (int i = store_source_count() - 1; i >= 0; i--)
        if (sel_find(store_source(i)->url) >= 0)
            store_remove_source(i);
    sel_clear();
    store_save_sources();
    store_save_settings(); /* remembers deleted imported sources */
    store_prune(STORE_MAX_PER_SOURCE);
    store_save_index();
    list_reset();
}

static void action(action_t a, int param)
{
    const source_t *s;
    switch (a) {
    case ACT_TOGGLE:
        if ((s = store_source(param)) != NULL) {
            int k = sel_find(s->url);
            if (k >= 0)
                sel_remove_at(k);
            else
                sel_add(s->url);
            ui_refresh_screen(0);
        }
        break;
    case ACT_SELECT_ALL:
        if (nsel == store_source_count()) {
            sel_clear();
        } else {
            for (int i = 0; i < store_source_count(); i++)
                sel_add(store_source(i)->url);
        }
        ui_refresh_screen(0);
        break;
    case ACT_OPEN_SOURCE:
        if (store_source(param))
            source_edit_open(param);
        break;
    case ACT_ADD_SOURCE:
        source_edit_open(-1);
        break;
    case ACT_DELETE_SELECTED:
        if (!nsel) {
            ui_message(tr(S_SELECT_FIRST));
        } else {
            char msg[512];
            snprintf(msg, sizeof(msg), tr(S_DELETE_N_Q), nsel);
            ui_confirm(msg, tr(S_DELETE), on_delete, NULL);
        }
        break;
    case ACT_IMPORT:
        ui_goto(SCR_IMPORT);
        break;
    case ACT_EXPORT:
        ui_do_export();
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

const screen_t screen_sources = {enter, draw, action, page_turn};
