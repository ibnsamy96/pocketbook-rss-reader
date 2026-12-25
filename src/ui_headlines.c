/* Headlines page (Check feeds, step 2): the new headlines of every checked
 * source, grouped by source, to pick the articles to download. Also the row
 * drawing shared with the examples of the suggested-words page. */
#include "icons.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <string.h>

int headline_row_height(void) { return px(168); }

void headline_row_draw(int lx, int w, int y, int h, const char *title, const char *meta, int checked, int suggested,
                       int excluded, int is_new, action_t action, int param)
{
    const int box = px(52), gap = px(26), bar = px(10);
    /* A suggested headline: a thick bar at the start edge, a star, bold. */
    if (suggested)
        gfx_fill(mx(lx, bar), y + px(14), bar, h - px(28), GFX_BLACK);
    int bx = lx + bar + px(16);
    draw_checkbox(mx(bx, box), y + px(26), box, checked);
    int tx = bx + box + gap, tw = lx + w - tx;
    int cy = y + px(18);
    if (suggested) {
        int ss = px(34);
        icon_draw(ICON_STAR, mx(tx, ss), cy + px(4), ss, GFX_BLACK);
        tx += ss + px(12);
        tw -= ss + px(12);
    }
    cy += text_draw_simple(title && *title ? title : "-", FS.title_list, suggested ? TFONT_BOLD : TFONT_REGULAR,
                           mx(tx, tw), cy, tw, 2, align_start(), excluded ? GFX_GRAY : GFX_BLACK);
    cy += px(8);
    int mxs = tx;
    if (excluded) {
        /* "Excluded": framed, before the source and date. */
        const char *el = tr(S_EXCLUDED_TAG);
        int lw = text_width(el, FS.small, TFONT_BOLD) + px(20), lh = text_line_height(FS.small) + px(4);
        gfx_frame(mx(mxs, lw), cy, lw, lh, px(2), GFX_DARK);
        text_draw_simple(el, FS.small, TFONT_BOLD, mx(mxs, lw), cy + px(2), lw, 1, TALIGN_CENTER, GFX_DARK);
        mxs += lw + px(14);
    }
    if (is_new) {
        /* "New": white on black, before the source and date. */
        const char *nl = tr(S_NEW_TAG);
        int lw = text_width(nl, FS.small, TFONT_BOLD) + px(20), lh = text_line_height(FS.small) + px(4);
        gfx_fill(mx(mxs, lw), cy, lw, lh, GFX_BLACK);
        text_draw_simple(nl, FS.small, TFONT_BOLD, mx(mxs, lw), cy + px(2), lw, 1, TALIGN_CENTER, GFX_WHITE);
        mxs += lw + px(14);
    }
    if (meta && *meta)
        text_draw_simple(meta, FS.small, TFONT_REGULAR, mx(mxs, lx + w - mxs), cy + px(2), lx + w - mxs, 1,
                         align_start(), GFX_DARK);
    if (action != ACT_NONE)
        hit_add(mx(lx, w), y, w, h, action, param);
}

/* ------------------------------------------------------------ the page */

#include "platform.h"
#include "search.h"

#include <stdlib.h>

typedef struct {
    int item;  /* index in the headlines, or -1 for a source header */
    int first; /* source header: first item of its group */
} line_t;

static line_t *lines;
static int nlines;
static int *page_start; /* first line of each page */
static int npages = 1;
static int page;
static char query[128];
static int show_excluded; /* excluded headlines are shown (grayed) */

static headlines_t *H(void) { return refresh_headlines(); }

static int same_source(int a, int b) { return !strcmp(H()->items[a].source_url, H()->items[b].source_url); }

static int matches(int i, const char *nq)
{
    if (!nq || !*nq)
        return 1;
    const headline_t *h = &H()->items[i];
    int hit = 0;
    char *t = search_normalize(h->title);
    hit = t && strstr(t, nq);
    free(t);
    if (!hit && h->summary) {
        char *s = search_normalize(h->summary);
        hit = s && strstr(s, nq);
        free(s);
    }
    return hit;
}

static void add_line(int item, int first)
{
    line_t *n = realloc(lines, sizeof(line_t) * (size_t)(nlines + 1));
    if (!n)
        return;
    lines = n;
    lines[nlines].item = item;
    lines[nlines].first = first;
    nlines++;
}

/* Lines: per source with shown headlines, a header then its headlines. */
static void build(void)
{
    free(lines);
    lines = NULL;
    nlines = 0;
    char *nq = query[0] ? search_normalize(query) : NULL;
    for (int i = 0; i < H()->n;) {
        int end = i;
        while (end < H()->n && same_source(end, i))
            end++;
        int any = 0;
        for (int k = i; k < end; k++) {
            if (!matches(k, nq) || (H()->items[k].excluded && !show_excluded))
                continue;
            if (!any)
                add_line(-1, i);
            any = 1;
            add_line(k, i);
        }
        i = end;
    }
    free(nq);
}

static int excluded_count(void)
{
    int n = 0;
    for (int i = 0; i < H()->n; i++)
        n += H()->items[i].excluded;
    return n;
}

static int header_row_h(void) { return px(88); }
static int line_h(const line_t *l) { return l->item < 0 ? header_row_h() : headline_row_height(); }

static void layout(int *top, int *list_y, int *list_h, int *pager_y, int *bar_y)
{
    int bar_h = px(124), pager_h = px(84);
    *bar_y = ui_H - bar_h;
    *pager_y = *bar_y - pager_h;
    *top = px(116);
    int y = *top;
    if (query[0])
        y += px(64);
    y += px(92); /* Select all */
    if (excluded_count())
        y += px(64); /* "N hidden by excluded words · Show" */
    *list_y = y;
    *list_h = *pager_y - y;
}

static void paginate(void)
{
    int top, list_y, list_h, pager_y, bar_y;
    layout(&top, &list_y, &list_h, &pager_y, &bar_y);
    free(page_start);
    page_start = malloc(sizeof(int) * (size_t)(nlines + 1));
    npages = 0;
    if (!page_start)
        return;
    page_start[npages++] = 0;
    int used = 0;
    for (int i = 0; i < nlines; i++) {
        int h = line_h(&lines[i]);
        /* A source header never ends a page: it moves on with its first headline. */
        int need = h + (lines[i].item < 0 && i + 1 < nlines ? line_h(&lines[i + 1]) : 0);
        if (used + need > list_h && used > 0) {
            page_start[npages++] = i;
            used = 0;
        }
        used += h;
    }
    if (page >= npages)
        page = npages - 1;
}

static int picked_count(void)
{
    int n = 0;
    for (int i = 0; i < H()->n; i++)
        n += H()->items[i].picked;
    return n;
}

/* 1 if every shown headline (of the group starting at first, or all when
 * first < 0) is ticked. */
static int all_picked(int first)
{
    int any = 0;
    for (int i = 0; i < nlines; i++) {
        if (lines[i].item < 0 || (first >= 0 && lines[i].first != first))
            continue;
        if (H()->items[lines[i].item].excluded)
            continue; /* Select all leaves them out */
        any = 1;
        if (!H()->items[lines[i].item].picked)
            return 0;
    }
    return any;
}

static void set_picked(int first, int on)
{
    for (int i = 0; i < nlines; i++)
        if (lines[i].item >= 0 && (first < 0 || lines[i].first == first) && !H()->items[lines[i].item].excluded)
            H()->items[lines[i].item].picked = on;
}

static void mark_seen(void)
{
    /* Every headline shown now is not new next time; ids a feed no longer
     * has are forgotten. */
    for (int k = 0; k < H()->nok; k++) {
        const char *url = H()->ok_sources[k];
        int n = 0;
        for (int i = 0; i < H()->n; i++)
            n += !strcmp(H()->items[i].source_url, url);
        char(*ids)[17] = calloc(n ? (size_t)n : 1, sizeof(*ids));
        if (!ids)
            continue;
        n = 0;
        for (int i = 0; i < H()->n; i++)
            if (!strcmp(H()->items[i].source_url, url))
                memcpy(ids[n++], H()->items[i].id, 17);
        store_seen_prune_source(url, (const char(*)[17])ids, n);
        free(ids);
    }
    for (int i = 0; i < H()->n; i++)
        store_seen_mark(H()->items[i].id, H()->items[i].source_url);
    store_save_seen();
}

static void enter(void)
{
    page = 0;
    query[0] = 0;
    show_excluded = 0;
    build();
    paginate();
    mark_seen();
}

static void draw_source_header(int y, int h, const line_t *l)
{
    const int m = px(40), box = px(48);
    const headline_t *first = &H()->items[l->first];
    int n = 0;
    for (int i = 0; i < nlines; i++)
        n += lines[i].item >= 0 && lines[i].first == l->first;
    gfx_fill(0, y, ui_W, h, GFX_LIGHT);
    draw_checkbox(mx(m, box), y + (h - box) / 2, box, all_picked(l->first));
    char cnt[32];
    snprintf(cnt, sizeof(cnt), "%d", n);
    int cw = text_width(cnt, FS.meta, TFONT_REGULAR) + px(8);
    int tx = m + box + px(26), tw = ui_W - m - tx - cw - px(20);
    int lh = text_line_height(FS.label + px(2));
    text_draw_simple(first->source_name, FS.label + px(2), TFONT_BOLD, mx(tx, tw), y + (h - lh) / 2, tw, 1,
                     align_start(), GFX_BLACK);
    text_draw_simple(cnt, FS.meta, TFONT_REGULAR, mx(ui_W - m - cw, cw), y + (h - text_line_height(FS.meta)) / 2, cw,
                     1, align_end(), GFX_DARK);
    hit_add(0, y, ui_W, h, ACT_HL_SOURCE, l->first);
}

static void draw(void)
{
    if (!lines && H()->n)
        build();
    paginate();
    int top, list_y, list_h, pager_y, bar_y;
    layout(&top, &list_y, &list_h, &pager_y, &bar_y);
    char sel[48];
    snprintf(sel, sizeof(sel), tr(S_SELECTED_N), picked_count());
    header_btn_t btns[2] = {{ICON_SEARCH, NULL, ACT_HL_SEARCH, 0}, {ICON_CROSS, NULL, ACT_HL_SEARCH_CLEAR, 0}};
    draw_header_buttons(tr(S_HEADLINES), 1, sel, btns, query[0] ? 2 : 1);

    const int m = px(40), w = ui_W - 2 * m;
    int y = top;
    int shown = 0;
    for (int i = 0; i < nlines; i++)
        shown += lines[i].item >= 0;
    if (query[0]) {
        char res[256];
        snprintf(res, sizeof(res), tr(S_HL_RESULTS), query, shown);
        text_draw_simple(res, FS.meta + px(2), TFONT_REGULAR, mx(m, w), y + px(16), w, 1, align_start(), GFX_DARK);
        y += px(64);
    }
    /* Select all (the headlines shown). */
    {
        int box = px(52), h = px(92);
        draw_checkbox(mx(m, box), y + (h - box) / 2, box, all_picked(-1));
        int tw = w - box - px(28);
        text_draw_simple(tr(S_SELECT_ALL), FS.label + px(2), TFONT_BOLD, mx(m + box + px(28), tw),
                         y + (h - text_line_height(FS.label + px(2))) / 2, tw, 1, align_start(), GFX_BLACK);
        if (shown)
            hit_add(0, y, ui_W, h, ACT_HL_ALL, 0);
        gfx_hline(0, y + h - px(2), ui_W, px(2), GFX_GRAY);
        y += h;
    }
    /* Hidden by excluded words, with Show / Hide. */
    if (excluded_count()) {
        int h = px(64);
        char hid[128];
        snprintf(hid, sizeof(hid), tr(S_HL_HIDDEN_N), excluded_count());
        const char *btn = tr(show_excluded ? S_HIDE : S_SHOW);
        int bw = text_width(btn, FS.meta + px(2), TFONT_BOLD) + px(40);
        int lh = text_line_height(FS.meta + px(2));
        text_draw_simple(hid, FS.meta + px(2), TFONT_REGULAR, mx(m, w - bw - px(20)), y + (h - lh) / 2,
                         w - bw - px(20), 1, align_start(), GFX_DARK);
        int bx = mx(m + w - bw, bw);
        text_draw_simple(btn, FS.meta + px(2), TFONT_BOLD, bx, y + (h - lh) / 2, bw, 1, TALIGN_CENTER, GFX_BLACK);
        gfx_hline(bx + px(14), y + (h + lh) / 2, bw - px(28), px(2), GFX_BLACK);
        hit_add(0, y, ui_W, h, ACT_HL_EXCLUDED, 0);
        gfx_hline(0, y + h - px(2), ui_W, px(2), GFX_LIGHT);
    }

    if (!nlines) {
        char none[256];
        snprintf(none, sizeof(none), tr(S_HL_NONE), query);
        draw_centered_text(none, list_y, list_h, FS.summary + px(4), GFX_DARK);
    } else {
        int end = page + 1 < npages ? page_start[page + 1] : nlines;
        int ly = list_y;
        for (int i = page_start[page]; i < end; i++) {
            const line_t *l = &lines[i];
            int h = line_h(l);
            if (l->item < 0) {
                draw_source_header(ly, h, l);
            } else {
                const headline_t *hd = &H()->items[l->item];
                char meta[160];
                format_date(hd->date, meta, sizeof(meta));
                /* Checkboxes line up with the source headers (bar + gap before the box). */
                headline_row_draw(m - px(26), ui_W - 2 * m + px(26), ly, h, hd->title, meta, hd->picked, hd->suggested, hd->excluded, hd->is_new,
                                  ACT_HL_TOGGLE, l->item);
                if (i + 1 < end && lines[i + 1].item >= 0)
                    gfx_hline(m, ly + h - 1, w, px(2), GFX_LIGHT);
            }
            ly += h;
        }
    }
    gfx_hline(m, pager_y, w, px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), px(82), page, npages);

    /* Download the ticked ones, or all. */
    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    char b1[64], b2[64];
    snprintf(b1, sizeof(b1), tr(S_HL_DOWNLOAD_N), picked_count());
    snprintf(b2, sizeof(b2), tr(S_HL_DOWNLOAD_ALL_N), H()->n - excluded_count());
    int half = ui_W / 2, bh = ui_H - bar_y - px(4);
    draw_button(0, bar_y + px(4), half, bh, b1, BTN_PLAIN, ACT_HL_DOWNLOAD, 0);
    draw_button(half, bar_y + px(4), ui_W - half, bh, b2, BTN_PLAIN, ACT_HL_DOWNLOAD_ALL, 0);
    gfx_vline(half, bar_y + px(26), bh - px(48), px(2), GFX_GRAY);
}

static void leave(void)
{
    free(lines);
    lines = NULL;
    nlines = 0;
    query[0] = 0;
}

static void start_download(void)
{
    leave();
    ui_go_back(); /* the list stays under the progress overlay */
    refresh_overlay_start_download();
}

static void on_discard(int yes, void *ud)
{
    (void)ud;
    if (!yes)
        return;
    leave();
    refresh_headlines_drop();
    ui_go_back();
}

void headlines_back(void)
{
    if (picked_count() > 0) {
        ui_confirm(tr(S_HL_DISCARD_Q), tr(S_HL_DISCARD), on_discard, NULL);
        return;
    }
    on_discard(1, NULL);
}

static void on_query(const char *text, void *ud)
{
    (void)ud;
    if (!text)
        return;
    snprintf(query, sizeof(query), "%s", text);
    char *t = query;
    while (*t == ' ')
        t++;
    memmove(query, t, strlen(t) + 1);
    page = 0;
    build();
    ui_refresh_screen(1);
}

void headlines_search(const char *text) { on_query(text, NULL); }

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_HL_TOGGLE:
        if (param >= 0 && param < H()->n) {
            H()->items[param].picked = !H()->items[param].picked;
            ui_refresh_screen(0);
        }
        break;
    case ACT_HL_SOURCE:
        set_picked(param, !all_picked(param));
        ui_refresh_screen(0);
        break;
    case ACT_HL_ALL:
        set_picked(-1, !all_picked(-1));
        ui_refresh_screen(0);
        break;
    case ACT_HL_EXCLUDED:
        show_excluded = !show_excluded;
        build();
        ui_refresh_screen(1);
        break;
    case ACT_HL_SEARCH:
        platform_text_input(tr(S_HL_SEARCH_TITLE), query, (int)sizeof(query) - 1, 0, on_query, NULL);
        break;
    case ACT_HL_SEARCH_CLEAR:
        query[0] = 0;
        page = 0;
        build();
        ui_refresh_screen(1);
        break;
    case ACT_HL_DOWNLOAD:
        if (!picked_count()) {
            ui_message(tr(S_TICK_HEADLINES_FIRST));
            return;
        }
        start_download();
        break;
    case ACT_HL_DOWNLOAD_ALL:
        for (int i = 0; i < H()->n; i++) /* all but the excluded ones */
            H()->items[i].picked = !H()->items[i].excluded;
        if (!picked_count()) {
            ui_message(tr(S_TICK_HEADLINES_FIRST));
            return;
        }
        start_download();
        break;
    default:
        break;
    }
}

static void page_turn(int delta)
{
    int p = page + delta;
    if (p < 0 || p >= npages)
        return;
    page = p;
    ui_refresh_screen(0);
}

const screen_t screen_headlines = {enter, draw, action, page_turn};
