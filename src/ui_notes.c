/* Notes: every highlight and note, by article (groups ordered by when the
 * article was last read, items in text order) or as one list (newest
 * first). Search, filters (type, article saved or deleted, date, sources),
 * and a select mode to export or delete. Notes of a deleted article stay. */
#include "icons.h"
#include "notes.h"
#include "prefs.h"
#include "search.h"
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    int note;  /* index in notes, or -1 for an article's header */
    int first; /* header: its first note row's note index (for the article) */
    int count; /* header: notes in the group */
    int h;
} nrow_t;

static nrow_t *rows;
static int nrows;
static int *page_start, npages = 1, page;
static char query[128];
static char art_filter[17];
static int selecting;
static char *sel; /* by note index */
static int sel_n;

/* Filters, and their draft in the panel. */
typedef struct {
    int type; /* 0 all, 1 with a note, 2 highlight only */
    int art;  /* 0 any, 1 still saved, 2 deleted */
    int date; /* 0 all, 1 today, 2 7 days, 3 30 days */
    char **src; /* source urls (none: all) */
    int nsrc;
} nfilter_t;
static nfilter_t flt, draft;
static int panel;
static char **src_opts, **src_names;
static int nsrc_opts;

static void free_strs(char **a, int n)
{
    for (int i = 0; i < n; i++)
        free(a[i]);
    free(a);
}

static void filter_copy(nfilter_t *dst, const nfilter_t *src)
{
    free_strs(dst->src, dst->nsrc);
    *dst = *src;
    dst->src = NULL;
    dst->nsrc = 0;
    if (src->nsrc) {
        dst->src = calloc((size_t)src->nsrc, sizeof(char *));
        for (int i = 0; dst->src && i < src->nsrc; i++)
            dst->src[dst->nsrc++] = xstrdup(src->src[i]);
    }
}

static int filter_has_src(const nfilter_t *f, const char *url)
{
    for (int i = 0; i < f->nsrc; i++)
        if (!strcmp(f->src[i], url ? url : ""))
            return 1;
    return 0;
}

static int filter_active(void) { return flt.type || flt.art || flt.date || flt.nsrc; }

/* ---- which notes are shown */

static int passes(const note_t *n, const char *nq, time_t now)
{
    if (art_filter[0] && strcmp(n->article_id, art_filter))
        return 0;
    if (flt.type == 1 && !n->note)
        return 0;
    if (flt.type == 2 && n->note)
        return 0;
    int del = notes_article_deleted(n);
    if ((flt.art == 1 && del) || (flt.art == 2 && !del))
        return 0;
    if (flt.date) {
        static const int days[] = {0, 1, 7, 30};
        time_t since;
        if (flt.date == 1) {
            struct tm tm;
            localtime_r(&now, &tm);
            tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
            since = mktime(&tm);
        } else {
            since = now - (time_t)days[flt.date] * 86400;
        }
        if (n->created < since)
            return 0;
    }
    if (flt.nsrc && !filter_has_src(&flt, n->source_url))
        return 0;
    if (nq && *nq) {
        const char *fields[3] = {n->quote, n->note, n->article_title};
        int hit = 0;
        for (int k = 0; k < 3 && !hit; k++) {
            if (!fields[k])
                continue;
            char *t = search_normalize(fields[k]);
            hit = t && strstr(t, nq);
            free(t);
        }
        if (!hit)
            return 0;
    }
    return 1;
}

static int64_t group_key(const char *article_id)
{
    int ai = store_find_article(article_id);
    if (ai >= 0 && store_article(ai)->last_read)
        return store_article(ai)->last_read;
    int64_t newest = 0; /* deleted or never read: its newest note */
    for (int i = 0; i < notes_count(); i++)
        if (!strcmp(notes_get(i)->article_id, article_id) && notes_get(i)->created > newest)
            newest = notes_get(i)->created;
    return newest;
}

static int cmp_newest(const void *a, const void *b)
{
    int64_t ca = notes_get(*(const int *)a)->created, cb = notes_get(*(const int *)b)->created;
    return ca < cb ? 1 : ca > cb ? -1 : 0;
}

typedef struct {
    int note;
    int64_t key;
} gsort_t;

static int cmp_group(const void *pa, const void *pb)
{
    const gsort_t *a = pa, *b = pb;
    if (a->key != b->key)
        return a->key < b->key ? 1 : -1;
    int c = strcmp(notes_get(a->note)->article_id, notes_get(b->note)->article_id);
    if (c)
        return c;
    return notes_get(a->note)->start - notes_get(b->note)->start;
}

static int quote_lines(void) { return 3; }

static int item_h(const note_t *n)
{
    const int m = px(48), w = ui_W - 2 * m - px(32), qs = FS.summary;
    int h = px(22);
    text_layout_t *l = text_layout(n->quote, qs, TFONT_REGULAR, w - (selecting ? px(84) : 0), quote_lines(),
                                   TDIR_AUTO, 100);
    h += (l ? text_layout_lines(l) : 1) * text_line_height(qs);
    text_layout_free(l);
    if (n->note) {
        text_layout_t *nl = text_layout(n->note, FS.meta + px(2), TFONT_BOLD, w - (selecting ? px(84) : 0), 2,
                                        TDIR_AUTO, 100);
        h += px(14) + (nl ? text_layout_lines(nl) : 1) * text_line_height(FS.meta + px(2));
        text_layout_free(nl);
    }
    h += px(10) + text_line_height(FS.small) + px(22);
    if (prefs_notes_view() == NOTES_ALL)
        h += text_line_height(FS.small) + px(4);
    return h;
}

static void add_row(int note, int first, int count, int h)
{
    nrow_t *nr = realloc(rows, sizeof(nrow_t) * (size_t)(nrows + 1));
    if (!nr)
        return;
    rows = nr;
    rows[nrows++] = (nrow_t){note, first, count, h};
}

static void build(void)
{
    free(rows);
    rows = NULL;
    nrows = 0;
    int n = notes_count();
    int *shown = malloc(sizeof(int) * (size_t)(n ? n : 1));
    if (!shown)
        return;
    int k = 0;
    char *nq = query[0] ? search_normalize(query) : NULL;
    time_t now = time(NULL);
    for (int i = 0; i < n; i++)
        if (passes(notes_get(i), nq, now))
            shown[k++] = i;
    free(nq);
    if (prefs_notes_view() == NOTES_ALL) {
        qsort(shown, (size_t)k, sizeof(int), cmp_newest);
        for (int i = 0; i < k; i++)
            add_row(shown[i], 0, 0, item_h(notes_get(shown[i])));
    } else {
        gsort_t *g = malloc(sizeof(gsort_t) * (size_t)(k ? k : 1));
        if (g) {
            for (int i = 0; i < k; i++)
                g[i] = (gsort_t){shown[i], group_key(notes_get(shown[i])->article_id)};
            qsort(g, (size_t)k, sizeof(gsort_t), cmp_group);
            for (int i = 0; i < k;) {
                int e = i;
                while (e < k && !strcmp(notes_get(g[e].note)->article_id, notes_get(g[i].note)->article_id))
                    e++;
                add_row(-1, g[i].note, e - i, px(118));
                for (int j = i; j < e; j++)
                    add_row(g[j].note, 0, 0, item_h(notes_get(g[j].note)));
                i = e;
            }
            free(g);
        }
    }
    free(shown);
}

/* ---- layout */

static int chip_h(void) { return (art_filter[0] || query[0]) ? px(70) : 0; }

static void layout(int *list_y, int *list_h, int *pager_y, int *bar_y)
{
    int bar_h = px(124), pager_h = px(84);
    *bar_y = ui_H - bar_h;
    *pager_y = *bar_y - pager_h;
    *list_y = px(116) + px(20) + px(84) + px(16) + chip_h() + (selecting ? px(92) : 0);
    *list_h = *pager_y - *list_y;
}

static void paginate(void)
{
    int list_y, list_h, pager_y, bar_y;
    layout(&list_y, &list_h, &pager_y, &bar_y);
    free(page_start);
    page_start = malloc(sizeof(int) * (size_t)(nrows + 1));
    npages = 0;
    if (!page_start)
        return;
    page_start[npages++] = 0;
    int used = 0;
    for (int i = 0; i < nrows; i++) {
        int h = rows[i].h;
        /* A header never ends a page: it moves on with its first note. */
        int need = h + (rows[i].note < 0 && i + 1 < nrows ? rows[i + 1].h : 0);
        if (used + need > list_h && used > 0) {
            page_start[npages++] = i;
            used = 0;
        }
        used += h;
    }
    if (page >= npages)
        page = npages - 1;
}

static void refresh_all(void)
{
    build();
    paginate();
}

static void sel_reset(void)
{
    free(sel);
    sel_n = notes_count();
    sel = calloc((size_t)(sel_n ? sel_n : 1), 1);
}

static int sel_count(void)
{
    int c = 0;
    for (int i = 0; sel && i < sel_n; i++)
        c += sel[i];
    return c;
}

static int all_shown_selected(void)
{
    int any = 0;
    for (int i = 0; i < nrows; i++)
        if (rows[i].note >= 0) {
            any = 1;
            if (rows[i].note >= sel_n || !sel[rows[i].note])
                return 0;
        }
    return any;
}

/* ---- drawing */

static void draw_group(int y, int h, const nrow_t *r)
{
    const int m = px(48), w = ui_W - 2 * m;
    const note_t *n = notes_get(r->first);
    gfx_fill(0, y + px(10), ui_W, h - px(10), GFX_LIGHT);
    char cnt[16];
    snprintf(cnt, sizeof(cnt), "%d", r->count);
    int cw = text_width(cnt, FS.meta, TFONT_BOLD) + px(10);
    int tw = w - cw - px(20);
    int ty = y + px(22);
    ty += text_draw_simple(n->article_title && *n->article_title ? n->article_title : "-", FS.label + px(2),
                           TFONT_BOLD, mx(m, tw), ty, tw, 1, TALIGN_START, GFX_BLACK);
    ty += px(4);
    int sx = m;
    if (notes_article_deleted(n)) {
        const char *t = tr(S_DELETED_ARTICLE);
        int dw = text_width(t, FS.small, TFONT_BOLD) + px(20), dh = text_line_height(FS.small) + px(4);
        gfx_frame(mx(sx, dw), ty, dw, dh, px(2), GFX_DARK);
        text_draw_simple(t, FS.small, TFONT_BOLD, mx(sx, dw), ty + px(2), dw, 1, TALIGN_CENTER, GFX_DARK);
        sx += dw + px(14);
    }
    text_draw_simple(n->source_name ? n->source_name : "", FS.small, TFONT_REGULAR, mx(sx, m + tw - sx), ty + px(2),
                     m + tw - sx, 1, align_start(), GFX_DARK);
    text_draw_simple(cnt, FS.meta, TFONT_BOLD, mx(m + w - cw, cw), y + (h - text_line_height(FS.meta)) / 2, cw, 1,
                     align_end(), GFX_DARK);
}

static void draw_item(int y, int h, int ni)
{
    const note_t *n = notes_get(ni);
    const int m = px(48), w = ui_W - 2 * m;
    int x0 = m;
    if (selecting) {
        int box = px(56);
        draw_checkbox(mx(m, box), y + px(22), box, ni < sel_n && sel[ni]);
        x0 = m + box + px(28);
    }
    const int bar = px(6), qx = x0 + bar + px(26), qw = m + w - qx;
    int ty = y + px(22);
    int qh = text_draw_simple(n->quote, FS.summary, TFONT_REGULAR, mx(qx, qw), ty, qw, quote_lines(), TALIGN_START,
                              GFX_BLACK);
    gfx_fill(mx(x0, bar), ty, bar, qh, GFX_DARK);
    ty += qh;
    if (n->note) {
        ty += px(14);
        ty += text_draw_simple(n->note, FS.meta + px(2), TFONT_BOLD, mx(qx, qw), ty, qw, 2, TALIGN_START, GFX_BLACK);
    }
    ty += px(10);
    if (prefs_notes_view() == NOTES_ALL) { /* the article it belongs to */
        int del = notes_article_deleted(n);
        char art[300];
        snprintf(art, sizeof(art), del ? "%s \xC2\xB7 %s" : "%s", del ? tr(S_DELETED_ARTICLE) : "",
                 n->article_title ? n->article_title : "");
        if (!del)
            snprintf(art, sizeof(art), "%s", n->article_title ? n->article_title : "");
        ty += text_draw_simple(art, FS.small, TFONT_BOLD, mx(qx, qw), ty, qw, 1, TALIGN_START, GFX_DARK) + px(4);
    }
    char when[64], line[256];
    format_date(n->created, when, sizeof(when));
    if (n->edited) {
        char ed[64], e2[96];
        format_date(n->edited, ed, sizeof(ed));
        snprintf(e2, sizeof(e2), tr(S_EDITED_AT), ed);
        snprintf(line, sizeof(line), "%s  \xC2\xB7  %s", when, e2);
    } else {
        snprintf(line, sizeof(line), "%s", when);
    }
    text_draw_simple(line, FS.small, TFONT_REGULAR, mx(qx, qw), ty, qw, 1, align_start(), GFX_DARK);
    hit_add(0, y, ui_W, h, selecting ? ACT_TOGGLE : ACT_NOTE_OPEN, ni);
}

static void draw_chip(int y, int h)
{
    const int m = px(48), w = ui_W - 2 * m;
    char t[300];
    if (art_filter[0]) {
        int ai = store_find_article(art_filter);
        const char *title = ai >= 0 ? store_article(ai)->title : NULL;
        for (int i = 0; !title && i < notes_count(); i++)
            if (!strcmp(notes_get(i)->article_id, art_filter))
                title = notes_get(i)->article_title;
        snprintf(t, sizeof(t), tr(S_NOTES_OF), title ? title : "-");
    } else {
        snprintf(t, sizeof(t), tr(S_SEARCH_FOR), query);
    }
    int xs = px(30), cw = w;
    gfx_frame(mx(m, cw), y + px(6), cw, h - px(16), px(3), GFX_BLACK);
    int lh = text_line_height(FS.meta + px(2));
    text_draw_simple(t, FS.meta + px(2), TFONT_BOLD, mx(m + px(20), cw - xs - px(60)), y + (h - px(10) - lh) / 2,
                     cw - xs - px(60), 1, align_start(), GFX_BLACK);
    icon_draw(ICON_CROSS, mx(m + cw - px(20) - xs, xs), y + (h - px(10) - xs) / 2, xs, GFX_BLACK);
    hit_add(0, y, ui_W, h, ACT_NOTES_CLEAR, 0);
}

/* ---- the filter panel */

static void build_src_opts(void)
{
    free_strs(src_opts, nsrc_opts);
    free_strs(src_names, nsrc_opts);
    src_opts = src_names = NULL;
    nsrc_opts = 0;
    int n = notes_count();
    src_opts = calloc((size_t)(n ? n : 1), sizeof(char *));
    src_names = calloc((size_t)(n ? n : 1), sizeof(char *));
    if (!src_opts || !src_names)
        return;
    for (int i = 0; i < n; i++) {
        const note_t *x = notes_get(i);
        const char *u = x->source_url ? x->source_url : "";
        int seen = 0;
        for (int k = 0; k < nsrc_opts && !seen; k++)
            seen = !strcmp(src_opts[k], u);
        if (!seen) {
            src_opts[nsrc_opts] = xstrdup(u);
            src_names[nsrc_opts++] = xstrdup(x->source_name && *x->source_name ? x->source_name : u);
        }
    }
}

static void draw_segment(int y, const str_id *names, int n, int cur, action_t act)
{
    const int m = px(48), w = ui_W - 2 * m, bh = px(88);
    int q = w / n;
    for (int k = 0; k < n; k++) {
        int lx = m + k * q - (k ? px(3) : 0), bw = (k == n - 1 ? w - k * q : q) + (k ? px(3) : 0);
        draw_button(lx, y, bw, bh, tr(names[k]), cur == k ? BTN_FILLED : BTN_OUTLINE, act, k);
    }
}

static void draw_label(const char *text, int y)
{
    const int m = px(48);
    text_draw_simple(text, FS.label, TFONT_BOLD, mx(m, ui_W - 2 * m), y, ui_W - 2 * m, 1, align_start(), GFX_DARK);
}

static void draw_panel(void)
{
    draw_header(tr(S_FILTERS), 1, NULL);
    int y = px(116) + px(30);
    const int lh = text_line_height(FS.label) + px(14), gap = px(88) + px(30);
    static const str_id types[] = {S_FILTER_ALL, S_ST_NOTES, S_NF_HL_ONLY};
    static const str_id arts[] = {S_NF_ANY, S_NF_SAVED, S_NF_DELETED};
    static const str_id dates[] = {S_FILTER_ALL, S_ST_TODAY, S_NF_7, S_NF_30};
    draw_label(tr(S_NF_TYPE), y);
    draw_segment(y + lh, types, 3, draft.type, ACT_NF_TYPE);
    y += lh + gap;
    draw_label(tr(S_NF_ARTICLE), y);
    draw_segment(y + lh, arts, 3, draft.art, ACT_NF_ART);
    y += lh + gap;
    draw_label(tr(S_NF_DATE), y);
    draw_segment(y + lh, dates, 4, draft.date, ACT_NF_DATE);
    y += lh + gap;
    draw_label(tr(S_FILTER_SOURCES), y);
    y += lh;
    int bar_y = ui_H - px(144);
    int rh = px(84);
    y += draw_check_row(y, tr(S_FILTER_ALL_SOURCES), draft.nsrc == 0, ACT_NF_SRC, -1);
    for (int i = 0; i < nsrc_opts && y + rh <= bar_y; i++)
        y += draw_check_row(y, src_names[i], filter_has_src(&draft, src_opts[i]), ACT_NF_SRC, i);
    const int m = px(48), w = ui_W - 2 * m;
    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    int half = (w - px(24)) / 2, by = bar_y + (px(144) - px(100)) / 2;
    draw_button(m, by, half, px(100), tr(S_RESET), BTN_OUTLINE, ACT_NF_RESET, 0);
    draw_button(m + w - half, by, half, px(100), tr(S_APPLY), BTN_FILLED, ACT_NF_APPLY, 0);
}

static void draw(void)
{
    if (panel) {
        draw_panel();
        return;
    }
    if (!rows && notes_count())
        refresh_all();
    paginate();
    int shown = 0;
    for (int i = 0; i < nrows; i++)
        shown += rows[i].note >= 0;
    char count[48];
    if (selecting) {
        snprintf(count, sizeof(count), tr(S_SELECTED_N), sel_count());
        draw_header(tr(S_SELECT_NOTES), 0, count);
    } else {
        snprintf(count, sizeof(count), tr(S_NOTES_N), shown);
        header_btn_t b[2] = {{ICON_SEARCH, NULL, ACT_NOTES_SEARCH, 0},
                             {filter_active() ? ICON_FILTER_ON : ICON_FILTER, NULL, ACT_NOTES_FILTER, 0}};
        draw_header_buttons(tr(S_NOTES), 1, count, b, 2);
    }
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(20);
    {
        static const str_id views[] = {S_NV_BY_ARTICLE, S_NV_ALL};
        draw_segment(y, views, 2, prefs_notes_view(), ACT_NOTES_VIEW);
        y += px(84) + px(16) + px(4);
    }
    if (chip_h()) {
        draw_chip(y, chip_h());
        y += chip_h();
    }
    int list_y, list_h, pager_y, bar_y;
    layout(&list_y, &list_h, &pager_y, &bar_y);
    if (selecting) {
        int box = px(56), h = px(92);
        draw_checkbox(mx(m, box), y + (h - box) / 2, box, all_shown_selected());
        int tw = w - box - px(28);
        text_draw_simple(tr(S_SELECT_ALL), FS.label + px(2), TFONT_BOLD, mx(m + box + px(28), tw),
                         y + (h - text_line_height(FS.label + px(2))) / 2, tw, 1, align_start(), GFX_BLACK);
        hit_add(0, y, ui_W, h, ACT_SELECT_ALL, 0);
        gfx_hline(0, y + h - px(2), ui_W, px(2), GFX_GRAY);
    }
    if (!nrows) {
        draw_centered_text(tr(notes_count() ? S_NOTES_NONE_MATCH : S_NOTES_EMPTY), list_y, list_h,
                           FS.summary + px(2), GFX_DARK);
    } else {
        int end = page + 1 < npages ? page_start[page + 1] : nrows;
        int ly = list_y;
        for (int i = page_start[page]; i < end; i++) {
            if (rows[i].note < 0)
                draw_group(ly, rows[i].h, &rows[i]);
            else {
                draw_item(ly, rows[i].h, rows[i].note);
                if (i + 1 < end && rows[i + 1].note >= 0)
                    gfx_hline(mx(m, w), ly + rows[i].h - px(1), w, px(2), GFX_LIGHT);
            }
            ly += rows[i].h;
        }
    }
    gfx_hline(px(40), pager_y, ui_W - px(80), px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), px(82), page, npages);

    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    int bh = ui_H - bar_y - px(4);
    if (selecting) {
        char ex[48];
        snprintf(ex, sizeof(ex), tr(S_EXPORT_N), sel_count());
        const char *labels[3] = {ex, tr(S_DELETE), tr(S_DONE)};
        const action_t acts[3] = {ACT_NOTES_EXPORT, ACT_NOTES_DELETE, ACT_SELECT_DONE};
        int q = ui_W / 3;
        for (int i = 0; i < 3; i++) {
            int lx = i * q, bw = i == 2 ? ui_W - lx : q;
            draw_button(lx, bar_y + px(4), bw, bh, labels[i], BTN_PLAIN, acts[i], 0);
            if (i)
                gfx_vline(mx(lx, 1), bar_y + px(26), bh - px(48), px(2), GFX_GRAY);
        }
    } else {
        int half = ui_W / 2;
        draw_button(0, bar_y + px(4), half, bh, tr(S_SELECT), BTN_PLAIN, nrows ? ACT_SELECT_MODE : ACT_NONE, 0);
        draw_button(half, bar_y + px(4), ui_W - half, bh, tr(S_EXPORT_ALL), BTN_PLAIN,
                    nrows ? ACT_NOTES_EXPORT : ACT_NONE, 0);
        gfx_vline(half, bar_y + px(26), bh - px(48), px(2), GFX_GRAY);
    }
}

/* ---- opening */

static void reset_state(void)
{
    page = 0;
    query[0] = 0;
    selecting = 0;
    panel = 0;
    sel_reset();
}

void notes_open(void)
{
    reset_state();
    art_filter[0] = 0;
    ui_goto(SCR_NOTES);
}

void notes_open_article(const char *article_id)
{
    reset_state();
    snprintf(art_filter, sizeof(art_filter), "%s", article_id ? article_id : "");
    ui_goto(SCR_NOTES);
}

/* Back from a note or the export: the notes may have changed. */
static void enter(void)
{
    if (sel_n != notes_count())
        sel_reset();
    refresh_all();
}

/* ---- actions */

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
    refresh_all();
    ui_refresh_screen(1);
}

void notes_search(const char *text) { on_query(text, NULL); }

static void on_delete(int yes, void *ud)
{
    (void)ud;
    if (!yes)
        return;
    for (int i = sel_n - 1; i >= 0; i--) /* from the end: indexes stay valid */
        if (sel[i])
            notes_remove(i);
    notes_save();
    selecting = 0;
    sel_reset();
    refresh_all();
    ui_refresh_screen(1);
}

/* The notes to export: the ticked ones, or every one shown. */
static void open_export(void)
{
    int n = 0;
    char(*ids)[17] = calloc((size_t)(nrows ? nrows : 1), sizeof(*ids));
    if (!ids)
        return;
    int only_sel = selecting && sel_count() > 0;
    for (int i = 0; i < nrows; i++) {
        int ni = rows[i].note;
        if (ni < 0 || (only_sel && (ni >= sel_n || !sel[ni])))
            continue;
        memcpy(ids[n++], notes_get(ni)->id, 17);
    }
    if (n)
        notes_export_open((const char(*)[17])ids, n);
    free(ids);
}

static void action(action_t a, int param)
{
    if (panel) {
        switch (a) {
        case ACT_BACK:
            panel = 0;
            ui_refresh_screen(1);
            return;
        case ACT_NF_TYPE: draft.type = param; break;
        case ACT_NF_ART: draft.art = param; break;
        case ACT_NF_DATE: draft.date = param; break;
        case ACT_NF_SRC:
            if (param < 0) {
                free_strs(draft.src, draft.nsrc);
                draft.src = NULL;
                draft.nsrc = 0;
            } else if (param < nsrc_opts) {
                const char *u = src_opts[param];
                int k = -1;
                for (int i = 0; i < draft.nsrc; i++)
                    if (!strcmp(draft.src[i], u))
                        k = i;
                if (k >= 0) {
                    free(draft.src[k]);
                    draft.src[k] = draft.src[--draft.nsrc];
                } else {
                    char **ns = realloc(draft.src, sizeof(char *) * (size_t)(draft.nsrc + 1));
                    if (ns) {
                        draft.src = ns;
                        draft.src[draft.nsrc++] = xstrdup(u);
                    }
                }
                if (draft.nsrc == nsrc_opts) { /* all ticked: the same as none */
                    free_strs(draft.src, draft.nsrc);
                    draft.src = NULL;
                    draft.nsrc = 0;
                }
            }
            break;
        case ACT_NF_RESET:
            free_strs(draft.src, draft.nsrc);
            memset(&draft, 0, sizeof(draft));
            break;
        case ACT_NF_APPLY:
            filter_copy(&flt, &draft);
            panel = 0;
            page = 0;
            refresh_all();
            ui_refresh_screen(1);
            return;
        default:
            return;
        }
        ui_refresh_screen(0);
        return;
    }
    switch (a) {
    case ACT_BACK:
        if (selecting) {
            selecting = 0;
            sel_reset();
            refresh_all();
            ui_refresh_screen(1);
        } else {
            ui_go_back();
        }
        break;
    case ACT_NOTE_OPEN:
        if (param >= 0 && param < notes_count())
            note_open(notes_get(param)->id, 0);
        break;
    case ACT_NOTES_VIEW:
        if (param != (int)prefs_notes_view()) {
            prefs_set_notes_view((notes_view_t)param);
            store_save_settings();
            page = 0;
            refresh_all();
            ui_refresh_screen(1);
        }
        break;
    case ACT_NOTES_SEARCH:
        platform_text_input(tr(S_NOTES_SEARCH), query, (int)sizeof(query) - 1, 0, on_query, NULL);
        break;
    case ACT_NOTES_CLEAR:
        if (art_filter[0])
            art_filter[0] = 0;
        else
            query[0] = 0;
        page = 0;
        refresh_all();
        ui_refresh_screen(1);
        break;
    case ACT_NOTES_FILTER:
        build_src_opts();
        filter_copy(&draft, &flt);
        panel = 1;
        ui_refresh_screen(1);
        break;
    case ACT_SELECT_MODE:
        selecting = 1;
        sel_reset();
        refresh_all();
        ui_refresh_screen(1);
        break;
    case ACT_SELECT_DONE:
        selecting = 0;
        sel_reset();
        refresh_all();
        ui_refresh_screen(1);
        break;
    case ACT_TOGGLE:
        if (param >= 0 && param < sel_n) {
            sel[param] = !sel[param];
            ui_refresh_screen(0);
        }
        break;
    case ACT_SELECT_ALL: {
        int all = all_shown_selected();
        for (int i = 0; i < nrows; i++)
            if (rows[i].note >= 0 && rows[i].note < sel_n)
                sel[rows[i].note] = !all;
        ui_refresh_screen(0);
        break;
    }
    case ACT_NOTES_DELETE: {
        if (!sel_count()) {
            ui_message(tr(S_SELECT_NOTES_FIRST));
            break;
        }
        char q[160];
        snprintf(q, sizeof(q), tr(S_DELETE_NOTES_Q), sel_count());
        ui_confirm(q, tr(S_DELETE), on_delete, NULL);
        break;
    }
    case ACT_NOTES_EXPORT:
        if (selecting && !sel_count()) {
            ui_message(tr(S_SELECT_NOTES_FIRST));
            break;
        }
        open_export();
        break;
    case ACT_PAGE_PREV:
    case ACT_PAGE_NEXT: {
        int p = page + (a == ACT_PAGE_NEXT ? 1 : -1);
        if (p >= 0 && p < npages) {
            page = p;
            ui_refresh_screen(0);
        }
        break;
    }
    default:
        break;
    }
}

static void page_turn(int delta) { action(delta > 0 ? ACT_PAGE_NEXT : ACT_PAGE_PREV, 0); }

void notes_back(void) { action(ACT_BACK, 0); }

const screen_t screen_notes = {enter, draw, action, page_turn};
