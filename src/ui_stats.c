/* Statistics: four tabs. Overview (counts, time, streaks, speed), Time
 * (the last 14 days and 12 weeks), Sources (time and reading per source)
 * and Habits (by hour, by weekday, downloads). Bar charts are drawn here
 * and follow the reading direction: the newest bar is at the end side. */
#include "notes.h"
#include "stats.h"
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { TAB_OVERVIEW, TAB_TIME, TAB_SOURCES, TAB_HABITS, TAB_COUNT };

static int tab, page, npages = 1;
static stats_summary_t S;
static time_t now_;

/* ---- formatting */

static void fmt_dur(int64_t sec, char *buf, int n)
{
    int m = (int)((sec + 30) / 60);
    if (m < 60)
        format_minutes(m, buf, n);
    else if (m % 60)
        snprintf(buf, (size_t)n, tr(S_DUR_HM), m / 60, m % 60);
    else
        snprintf(buf, (size_t)n, tr(S_DUR_H), m / 60);
}

static int top_y(void) { return px(116) + px(20) + px(84) + px(26); }

/* ---- tiles: a label, a big value and a small line */

static void draw_tile(int col, int y, int h, int full, const char *label, const char *value, const char *sub)
{
    const int m = px(48), gap = px(24), w = ui_W - 2 * m;
    int tw = full ? w : (w - gap) / 2, lx = m + (full ? 0 : col * ((w - gap) / 2 + gap));
    int x = mx(lx, tw);
    gfx_frame(x, y, tw, h - px(16), px(2), GFX_GRAY);
    int ix = lx + px(22), iw = tw - px(44), ty = y + px(14);
    /* The small line sits at the end of the label's row. */
    int sw = sub && *sub ? text_width(sub, FS.small, TFONT_REGULAR) + px(8) : 0;
    if (sw > iw / 2)
        sw = iw / 2;
    if (sw)
        text_draw_simple(sub, FS.small, TFONT_REGULAR, mx(ix + iw - sw, sw),
                         ty + text_line_height(FS.meta) - text_line_height(FS.small), sw, 1, align_end(), GFX_DARK);
    ty += text_draw_simple(label, FS.meta, TFONT_REGULAR, mx(ix, iw - sw - px(10)), ty, iw - sw - px(10), 1,
                           align_start(), GFX_DARK);
    ty += px(2);
    int vs = full ? FS.button + px(2) : FS.header - px(4);
    text_draw_simple(value, vs, TFONT_BOLD, mx(ix, iw), ty, iw, 1, align_start(), GFX_BLACK);
}

/* ---- bar charts */

/* vals in seconds, shown in minutes; labels may be NULL (none under a bar). */
static void draw_chart(int y, int h, const char *title, const int *vals, int n, const char *const *labels, int mark)
{
    const int m = px(48), w = ui_W - 2 * m;
    y += text_draw_simple(title, FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_DARK) + px(10);
    int lab_h = text_line_height(FS.small) + px(8), val_h = text_line_height(FS.small) + px(6);
    int base = y + h - lab_h - px(40);
    int area = base - y - val_h;
    int maxv = 0, maxi = -1;
    for (int i = 0; i < n; i++)
        if (vals[i] > maxv)
            maxv = vals[i], maxi = i;
    gfx_hline(mx(m, w), base, w, px(3), GFX_BLACK);
    int slot = w / n, bw = slot * 62 / 100;
    if (bw < px(4))
        bw = px(4);
    for (int i = 0; i < n; i++) {
        int lx = m + i * slot + (slot - bw) / 2;
        int bh = maxv ? (int)((int64_t)vals[i] * area / maxv) : 0;
        if (vals[i] > 0 && bh < px(4))
            bh = px(4);
        if (bh)
            gfx_fill(mx(lx, bw), base - bh, bw, bh, i == mark ? GFX_BLACK : GFX_DARK);
        if (labels && labels[i])
            text_draw_dir(labels[i], FS.small, i == mark ? TFONT_BOLD : TFONT_REGULAR, mx(m + i * slot, slot),
                          base + px(8), slot, 1, TALIGN_CENTER, GFX_DARK, TDIR_AUTO);
        if (i == maxi && maxv) { /* the value of the tallest bar */
            char v[16];
            snprintf(v, sizeof(v), "%d", (maxv + 30) / 60);
            int vw = px(120);
            text_draw_dir(v, FS.small, TFONT_BOLD, mx(lx + bw / 2 - vw / 2, vw), base - bh - val_h, vw, 1,
                          TALIGN_CENTER, GFX_BLACK, TDIR_LTR);
        }
    }
    if (!maxv)
        draw_centered_text(tr(S_ST_NONE_YET), y, base - y, FS.meta, GFX_GRAY);
}

/* ---- tabs */

static void draw_overview(int y)
{
    int total = store_article_count(), read = 0, starred = 0;
    for (int i = 0; i < total; i++) {
        read += store_article(i)->read;
        starred += store_article(i)->starred;
    }
    int with_note = 0, hl = notes_count();
    for (int i = 0; i < hl; i++)
        with_note += notes_get(i)->note != NULL;
    const int th = px(126);
    char a[64], b[64], c[64];

    snprintf(a, sizeof(a), "%d", total);
    snprintf(b, sizeof(b), "%d", starred);
    draw_tile(0, y, th, 0, tr(S_ST_SAVED), a, NULL);
    draw_tile(1, y, th, 0, tr(S_FILTER_STARRED), b, NULL);
    y += th;
    snprintf(a, sizeof(a), "%d", read);
    snprintf(b, sizeof(b), "%d", total - read);
    draw_tile(0, y, th, 0, tr(S_ST_READ), a, NULL);
    draw_tile(1, y, th, 0, tr(S_ST_UNREAD), b, NULL);
    y += th;
    snprintf(a, sizeof(a), "%d", hl);
    snprintf(b, sizeof(b), "%d", with_note);
    draw_tile(0, y, th, 0, tr(S_ST_HIGHLIGHTS), a, NULL);
    draw_tile(1, y, th, 0, tr(S_ST_NOTES), b, NULL);
    y += th;
    snprintf(a, sizeof(a), "%d", S.deleted);
    snprintf(b, sizeof(b), "%d", S.reading_days);
    draw_tile(0, y, th, 0, tr(S_ST_DELETED), a, NULL);
    draw_tile(1, y, th, 0, tr(S_ST_DAYS), b, NULL);
    y += th;
    fmt_dur(S.total_sec, a, sizeof(a));
    fmt_dur(S.today_sec, b, sizeof(b));
    draw_tile(0, y, th, 0, tr(S_ST_TOTAL), a, NULL);
    draw_tile(1, y, th, 0, tr(S_ST_TODAY), b, NULL);
    y += th;
    fmt_dur(S.week_sec, a, sizeof(a));
    snprintf(b, sizeof(b), "%d", S.streak);
    snprintf(c, sizeof(c), tr(S_ST_BEST), S.best_streak);
    draw_tile(0, y, th, 0, tr(S_ST_WEEK), a, NULL);
    draw_tile(1, y, th, 0, tr(S_ST_STREAK), b, c);
    y += th;
    snprintf(a, sizeof(a), "%lld", (long long)S.words_read);
    if (S.wpm)
        snprintf(b, sizeof(b), tr(S_ST_WPM), S.wpm);
    else
        snprintf(b, sizeof(b), "%s", tr(S_ST_NONE_YET));
    draw_tile(0, y, th, 0, tr(S_ST_WORDS), a, NULL);
    draw_tile(1, y, th, 0, tr(S_ST_SPEED), b, NULL);
    y += th;
    /* The longest article read: its title if it is still saved. */
    const char *title = NULL;
    for (int i = 0; S.longest_id[0] && i < total; i++)
        if (!strcmp(store_article(i)->id, S.longest_id))
            title = store_article(i)->title;
    format_words(S.longest_words, c, sizeof(c));
    draw_tile(0, y, th, 1, tr(S_ST_LONGEST), S.longest_words ? (title && *title ? title : c) : tr(S_ST_NONE_YET),
              S.longest_words && title ? c : NULL);
}

/* "24" for each of the last 14 days, "17/12" for the first day of each week. */
static void day_label(time_t t, int with_month, char *buf, int n)
{
    struct tm tm;
    localtime_r(&t, &tm);
    if (with_month)
        snprintf(buf, (size_t)n, "%d/%d", tm.tm_mday, tm.tm_mon + 1);
    else
        snprintf(buf, (size_t)n, "%d", tm.tm_mday);
}

static void draw_time(int y)
{
    char lab[14][8], wlab[12][24];
    const char *l14[14], *l12[12];
    for (int i = 0; i < 14; i++) {
        day_label(now_ - (time_t)(13 - i) * 86400, 0, lab[i], sizeof(lab[i]));
        l14[i] = lab[i];
    }
    for (int i = 0; i < 12; i++) {
        day_label(now_ - (time_t)(11 - i) * 7 * 86400 - 6 * 86400, 1, wlab[i], sizeof(wlab[i]));
        l12[i] = i % 2 == 1 ? wlab[i] : NULL; /* every other one: they would touch */
    }
    const int ch = px(420);
    draw_chart(y, ch, tr(S_ST_LAST14), S.last14, 14, l14, 13);
    y += ch + px(20);
    draw_chart(y, ch, tr(S_ST_WEEKS12), S.weeks12, 12, l12, 11);
    y += ch + px(20);
    char a[64], b[64];
    fmt_dur(S.avg_day_sec, a, sizeof(a));
    fmt_dur(S.avg_article_sec, b, sizeof(b));
    draw_tile(0, y, px(126), 0, tr(S_ST_AVG_DAY), a, NULL);
    draw_tile(1, y, px(126), 0, tr(S_ST_AVG_ARTICLE), b, NULL);
}

typedef struct {
    const char *url, *name;
    int saved, read, finished, sec;
} src_row_t;

static int cmp_src(const void *pa, const void *pb)
{
    const src_row_t *a = pa, *b = pb;
    if (a->sec != b->sec)
        return b->sec - a->sec;
    if (a->finished != b->finished)
        return b->finished - a->finished;
    return b->saved - a->saved;
}

static int src_rows(src_row_t **out)
{
    int n = store_source_count();
    src_row_t *r = calloc((size_t)(n ? n : 1), sizeof(*r));
    if (!r)
        return 0;
    for (int i = 0; i < n; i++) {
        r[i].url = store_source(i)->url;
        r[i].name = store_source(i)->name;
        r[i].sec = stats_source_seconds(r[i].url);
        r[i].finished = stats_source_finished(r[i].url);
    }
    for (int k = 0; k < store_article_count(); k++) {
        const article_t *a = store_article(k);
        for (int i = 0; i < n; i++)
            if (!strcmp(a->source_url, r[i].url)) {
                r[i].saved++;
                r[i].read += a->read;
                break;
            }
    }
    qsort(r, (size_t)n, sizeof(*r), cmp_src);
    *out = r;
    return n;
}

static int src_row_h(void) { return px(132); }

static int src_per_page(void)
{
    int top = top_y() + text_line_height(FS.meta) + px(20);
    int k = (ui_H - px(90) - top) / src_row_h();
    return k < 1 ? 1 : k;
}

static void draw_sources(int y)
{
    const int m = px(48), w = ui_W - 2 * m;
    y += text_draw_simple(tr(S_ST_SRC_INTRO), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 1, align_start(), GFX_DARK);
    y += px(20);
    src_row_t *r = NULL;
    int n = src_rows(&r);
    int per = src_per_page();
    npages = n ? (n + per - 1) / per : 1;
    if (page >= npages)
        page = npages - 1;
    int maxs = 0;
    for (int i = 0; i < n; i++)
        if (r[i].sec > maxs)
            maxs = r[i].sec;
    const int rh = src_row_h();
    for (int k = 0; k < per; k++) {
        int i = page * per + k;
        if (i >= n)
            break;
        int ty = y + px(10);
        ty += text_draw_simple(r[i].name, FS.button, TFONT_BOLD, mx(m, w), ty, w, 1, align_start(), GFX_BLACK);
        ty += px(8);
        int bw = maxs ? (int)((int64_t)r[i].sec * w / maxs) : 0, bh = px(16);
        gfx_fill(mx(m, w), ty, w, bh, GFX_LIGHT);
        if (bw)
            gfx_fill(mx(m, bw), ty, bw, bh, GFX_DARK);
        ty += bh + px(8);
        char d[48], line[256];
        fmt_dur(r[i].sec, d, sizeof(d));
        snprintf(line, sizeof(line), tr(S_ST_SRC_LINE), d, r[i].finished, r[i].read, r[i].saved);
        text_draw_simple(line, FS.meta, TFONT_REGULAR, mx(m, w), ty, w, 1, align_start(), GFX_DARK);
        gfx_hline(mx(m, w), y + rh - px(2), w, px(2), GFX_LIGHT);
        y += rh;
    }
    free(r);
    if (npages > 1)
        draw_pager(ui_H - px(86), px(82), page, npages);
}

static void draw_habits(int y)
{
    char hl[24][4];
    const char *hlab[24];
    for (int i = 0; i < 24; i++) {
        snprintf(hl[i], sizeof(hl[i]), "%d", i);
        hlab[i] = i % 6 == 0 ? hl[i] : NULL;
    }
    const int ch = px(300);
    draw_chart(y, ch, tr(S_ST_BY_HOUR), S.hours, 24, hlab, -1);
    y += ch + px(14);
    /* Weekdays from the week's first day: Saturday in Arabic, Monday in English. */
    int first = i18n_rtl() ? 6 : 1, wv[7];
    const char *wl[7];
    for (int i = 0; i < 7; i++) {
        int d = (first + i) % 7;
        wv[i] = S.weekdays[d];
        wl[i] = tr((str_id)(S_WD_0 + d));
    }
    draw_chart(y, ch, tr(S_ST_BY_WEEKDAY), wv, 7, wl, -1);
    y += ch + px(14);
    /* Downloads: counts, not minutes; shown with the same bars (x60). */
    int dl[12];
    for (int i = 0; i < 12; i++)
        dl[i] = S.downloads12[i] * 60;
    draw_chart(y, px(250), tr(S_ST_DOWNLOADS), dl, 12, NULL, 11);
    y += px(250) + px(14);
    char a[48], b[48], c[48], d[48];
    snprintf(a, sizeof(a), "%d", S.finished);
    snprintf(b, sizeof(b), tr(S_ST_FINISH_RATE), S.opened ? S.finished * 100 / S.opened : 0);
    snprintf(c, sizeof(c), "%d", S.suggested_downloaded);
    snprintf(d, sizeof(d), tr(S_ST_OF_N), S.downloaded);
    draw_tile(0, y, px(126), 0, tr(S_ST_FINISHED), a, b);
    draw_tile(1, y, px(126), 0, tr(S_ST_SUGGESTED_DL), c, d);
}

static void draw(void)
{
    now_ = time(NULL);
    stats_compute(&S, now_);
    draw_header(tr(S_STATISTICS), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(20), th = px(84);
    static const str_id names[TAB_COUNT] = {S_TAB_OVERVIEW, S_TAB_TIME, S_SOURCES, S_TAB_HABITS};
    int q = w / TAB_COUNT;
    for (int i = 0; i < TAB_COUNT; i++) {
        int lx = m + i * q - (i ? px(3) : 0), bw = (i == TAB_COUNT - 1 ? w - i * q : q) + (i ? px(3) : 0);
        draw_button(lx, y, bw, th, tr(names[i]), tab == i ? BTN_FILLED : BTN_OUTLINE, ACT_STATS_TAB, i);
    }
    y = top_y();
    npages = 1;
    switch (tab) {
    case TAB_OVERVIEW: draw_overview(y); break;
    case TAB_TIME: draw_time(y); break;
    case TAB_SOURCES: draw_sources(y); break;
    default: draw_habits(y); break;
    }
}

static void enter(void) {}

void stats_open(void)
{
    tab = TAB_OVERVIEW;
    page = 0;
    ui_goto(SCR_STATS);
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_STATS_TAB:
        if (param >= 0 && param < TAB_COUNT && param != tab) {
            tab = param;
            page = 0;
            ui_refresh_screen(1);
        }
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

/* Page keys: pages of sources, otherwise the next or previous tab. */
static void page_turn(int delta)
{
    if (tab == TAB_SOURCES && npages > 1 && page + delta >= 0 && page + delta < npages) {
        page += delta;
        ui_refresh_screen(0);
        return;
    }
    int t = tab + delta;
    if (t >= 0 && t < TAB_COUNT)
        action(ACT_STATS_TAB, t);
}

const screen_t screen_stats = {enter, draw, action, page_turn};
