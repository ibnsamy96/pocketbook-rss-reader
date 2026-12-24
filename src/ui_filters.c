/* Filter panel: over the home list, under its header. Read status (All /
 * Unread / Read), stars (All / Starred / Not starred) and a choice of
 * sources, then Reset or Apply. The filter
 * button or Back closes it without changing anything. */
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *url;
    char *name;
    int count;   /* saved articles */
    int deleted; /* the source is gone, only kept articles are left */
    int off;     /* the source is turned off */
    int on;      /* ticked in the panel */
} option_t;

static int open_;
static int draft_read, draft_star;
static option_t *opts;
static int nopts;
static int page, per_page = 1;

int filters_active(void) { return open_; }

static void free_options(void)
{
    for (int i = 0; i < nopts; i++) {
        free(opts[i].url);
        free(opts[i].name);
    }
    free(opts);
    opts = NULL;
    nopts = 0;
}

static int find_option(const char *url)
{
    for (int i = 0; i < nopts; i++)
        if (strcmp(opts[i].url, url) == 0)
            return i;
    return -1;
}

static void add_option(const char *url, const char *name, int deleted)
{
    option_t *no = realloc(opts, sizeof(option_t) * (size_t)(nopts + 1));
    if (!no)
        return;
    opts = no;
    option_t *o = &opts[nopts++];
    o->url = xstrdup(url);
    o->name = xstrdup(name && *name ? name : url);
    o->count = 0;
    o->deleted = deleted;
    o->off = !deleted && store_source_url_disabled(url);
    o->on = store_filter_has_source(url);
}

/* Every source, then the deleted ones that still have kept articles. */
static void build_options(void)
{
    free_options();
    for (int i = 0; i < store_source_count(); i++)
        add_option(store_source(i)->url, store_source(i)->name, 0);
    for (int i = 0; i < store_article_count(); i++) {
        const article_t *a = store_article(i);
        int k = find_option(a->source_url);
        if (k < 0) {
            add_option(a->source_url, a->source_name, 1);
            k = nopts - 1;
        }
        if (k >= 0 && k < nopts)
            opts[k].count++;
    }
}

static int ticked(void)
{
    int c = 0;
    for (int i = 0; i < nopts; i++)
        c += opts[i].on;
    return c;
}

void filters_open(void)
{
    build_options();
    draft_read = store_filter_read();
    draft_star = store_filter_star();
    page = 0;
    open_ = 1;
    ui_refresh_screen(1);
}

void filters_close(void)
{
    open_ = 0;
    free_options();
    ui_refresh_screen(1);
}

void filters_clear(void)
{
    store_set_filter(FILTER_READ_ALL, NULL, 0);
    store_set_filter_star(FILTER_STAR_ALL);
    store_save_settings();
    list_filters_changed();
    if (open_)
        filters_close();
    else
        ui_refresh_screen(1);
}

static void apply(void)
{
    int n = ticked();
    const char **urls = calloc((size_t)(n ? n : 1), sizeof(char *));
    int k = 0;
    /* Every source ticked is the same as no source filter. */
    for (int i = 0; urls && n < nopts && i < nopts; i++)
        if (opts[i].on)
            urls[k++] = opts[i].url;
    store_set_filter(draft_read, urls, k);
    store_set_filter_star(draft_star);
    free(urls);
    store_save_settings();
    list_filters_changed();
    filters_close();
}

static void draw_label(const char *text, int y)
{
    const int m = px(48);
    text_draw_simple(text, FS.label, TFONT_BOLD, mx(m, ui_W - 2 * m), y, ui_W - 2 * m, 1, align_start(), GFX_DARK);
}

static int pages(void) { return nopts ? (nopts + per_page - 1) / per_page : 1; }

static void draw_option_row(int y, int h, const char *name, const char *note, int checked, action_t act, int param)
{
    const int m = px(48), box = px(52);
    hit_add(0, y, ui_W, h, act, param);
    draw_checkbox(mx(m, box), y + (h - box) / 2, box, checked);
    int nw = note && *note ? text_width(note, FS.meta, TFONT_REGULAR) + px(8) : 0;
    int tx = m + box + px(28), tw = ui_W - tx - m - nw - (nw ? px(20) : 0);
    int lh = text_line_height(FS.label + px(2));
    text_draw_simple(name, FS.label + px(2), TFONT_BOLD, mx(tx, tw), y + (h - lh) / 2, tw, 1, align_start(),
                     GFX_BLACK);
    if (nw) {
        int mh = text_line_height(FS.meta);
        text_draw_simple(note, FS.meta, TFONT_REGULAR, mx(ui_W - m - nw, nw), y + (h - mh) / 2, nw, 1, align_end(),
                         GFX_DARK);
    }
}

void filters_draw(void)
{
    list_draw_header();
    const int m = px(48), w = ui_W - 2 * m;
    const int bar_h = px(144), bar_y = ui_H - bar_h, pager_h = px(84);
    int y = px(116) + px(40);

    /* Read status: a three-way segmented control. */
    draw_label(tr(S_FILTER_READ), y);
    y += text_line_height(FS.label) + px(18);
    static const str_id rl[3] = {S_FILTER_ALL, S_FILTER_UNREAD, S_FILTER_READ_ONLY};
    int bh = px(96), third = w / 3;
    for (int k = 0; k < 3; k++) {
        int lx = m + k * third - (k ? px(3) : 0), bw = (k == 2 ? w - 2 * third : third) + (k ? px(3) : 0);
        draw_button(lx, y, bw, bh, tr(rl[k]), draft_read == k ? BTN_FILLED : BTN_OUTLINE, ACT_FILTER_READ, k);
    }
    y += bh + px(40);

    /* Stars: the same kind of control. */
    draw_label(tr(S_FILTER_STARS), y);
    y += text_line_height(FS.label) + px(18);
    static const str_id sl[3] = {S_FILTER_ALL, S_FILTER_STARRED, S_FILTER_NOT_STARRED};
    for (int k = 0; k < 3; k++) {
        int lx = m + k * third - (k ? px(3) : 0), bw = (k == 2 ? w - 2 * third : third) + (k ? px(3) : 0);
        draw_button(lx, y, bw, bh, tr(sl[k]), draft_star == k ? BTN_FILLED : BTN_OUTLINE, ACT_FILTER_STAR, k);
    }
    y += bh + px(40);

    /* Sources: "All sources", then one row each. */
    draw_label(tr(S_FILTER_SOURCES), y);
    y += text_line_height(FS.label) + px(10);
    const int row_h = px(92);
    draw_option_row(y, row_h, tr(S_FILTER_ALL_SOURCES), NULL, ticked() == 0, ACT_FILTER_ALL_SRC, 0);
    y += row_h;
    gfx_hline(m, y, w, px(2), GFX_GRAY);
    y += px(4);

    int list_h = bar_y - y - pager_h;
    per_page = list_h / row_h;
    if (per_page < 1)
        per_page = 1;
    if (nopts <= (bar_y - y) / row_h) /* fits without a pager */
        per_page = (bar_y - y) / row_h;
    if (page >= pages())
        page = pages() - 1;
    for (int k = 0; k < per_page; k++) {
        int i = page * per_page + k;
        if (i >= nopts)
            break;
        char note[96];
        if (opts[i].deleted || opts[i].off)
            snprintf(note, sizeof(note), "%s  \xC2\xB7  %d", tr(opts[i].deleted ? S_FILTER_DELETED : S_FILTER_OFF_TAG),
                     opts[i].count);
        else
            snprintf(note, sizeof(note), "%d", opts[i].count);
        draw_option_row(y + k * row_h, row_h, opts[i].name, note, opts[i].on, ACT_FILTER_SRC, i);
        if (k < per_page - 1 && i + 1 < nopts)
            gfx_hline(m, y + (k + 1) * row_h - 1, w, px(2), GFX_LIGHT);
    }
    if (pages() > 1) {
        gfx_hline(px(40), bar_y - pager_h, ui_W - px(80), px(2), GFX_GRAY);
        draw_pager(bar_y - pager_h + px(2), pager_h - px(2), page, pages());
    }

    /* Reset and Apply. */
    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    int half = (w - px(24)) / 2, by = bar_y + (bar_h - px(100)) / 2;
    draw_button(m, by, half, px(100), tr(S_RESET), BTN_OUTLINE, ACT_FILTER_RESET, 0);
    draw_button(m + w - half, by, half, px(100), tr(S_APPLY), BTN_FILLED, ACT_FILTER_APPLY, 0);
}

void filters_action(action_t a, int param)
{
    switch (a) {
    case ACT_FILTERS:
    case ACT_BACK:
        filters_close();
        break;
    case ACT_FILTER_CLEAR:
        filters_clear();
        break;
    case ACT_SEARCH:
        open_ = 0;
        free_options();
        search_start();
        break;
    case ACT_FILTER_READ:
        if (param >= FILTER_READ_ALL && param <= FILTER_READ_READ)
            draft_read = param;
        ui_refresh_screen(0);
        break;
    case ACT_FILTER_STAR:
        if (param >= FILTER_STAR_ALL && param <= FILTER_STAR_NOT)
            draft_star = param;
        ui_refresh_screen(0);
        break;
    case ACT_FILTER_ALL_SRC:
        for (int i = 0; i < nopts; i++)
            opts[i].on = 0;
        ui_refresh_screen(0);
        break;
    case ACT_FILTER_SRC:
        if (param >= 0 && param < nopts)
            opts[param].on = !opts[param].on;
        ui_refresh_screen(0);
        break;
    case ACT_FILTER_RESET:
        draft_read = FILTER_READ_ALL;
        draft_star = FILTER_STAR_ALL;
        for (int i = 0; i < nopts; i++)
            opts[i].on = 0;
        ui_refresh_screen(0);
        break;
    case ACT_FILTER_APPLY:
        apply();
        break;
    case ACT_PAGE_PREV:
    case ACT_PAGE_NEXT: {
        int p = page + (a == ACT_PAGE_NEXT ? 1 : -1);
        if (p >= 0 && p < pages()) {
            page = p;
            ui_refresh_screen(0);
        }
        break;
    }
    default:
        break;
    }
}
