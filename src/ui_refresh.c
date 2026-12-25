/* Check feeds overlay: one line per source with its state, updated line by
 * line (partial e-ink updates) while a worker thread runs. Two modes: checking
 * the feeds (then the headlines page opens), and downloading the articles
 * picked there. */
#include "icons.h"
#include "platform.h"
#include "store.h"
#include "sync.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define TICK_MS 300

static sync_status_t *st;
static int active, running, page, per_page = 1;
static sync_row_t *shown; /* lines as last drawn */
static int nshown;
static unsigned shown_version;
static int shown_finished, shown_cancel;
static int cancel_requested;
static sync_result_t result;
static int mode; /* 0 checking feeds, 1 downloading picked articles */
static headlines_t hl; /* headlines of the last check, until downloaded or dropped */
static int open_headlines_pending;

headlines_t *refresh_headlines(void) { return &hl; }

void refresh_headlines_drop(void) { headlines_free(&hl); }

int refresh_overlay_active(void) { return active; }

static int pages(void) { return nshown ? (nshown + per_page - 1) / per_page : 1; }

/* ---- layout */
static int header_h(void) { return px(116); }
static int row_h(void) { return px(118); }
static int footer_h(void) { return px(250); }
static int pager_h(void) { return px(84); }
static int rows_y(void) { return header_h() + px(10); }
static int rows_area_h(void) { return ui_H - footer_h() - pager_h() - rows_y(); }

static void compute_per_page(void)
{
    per_page = rows_area_h() / row_h();
    if (per_page < 1)
        per_page = 1;
}

/* ---- text for a line */
static const char *error_text(sync_error_t e)
{
    switch (e) {
    case SE_NO_INTERNET: return tr(S_ERR_NO_INTERNET);
    case SE_TIMEOUT: return tr(S_ERR_TIMEOUT);
    case SE_NOT_FOUND: return tr(S_ERR_NOT_FOUND);
    case SE_INVALID_FEED: return tr(S_ERR_INVALID_FEED);
    case SE_INVALID_SOURCES: return tr(S_ERR_INVALID_SOURCES);
    case SE_SERVER: return tr(S_ERR_SERVER);
    default: return tr(S_ERR_UNKNOWN);
    }
}

static void status_text(const sync_row_t *r, char *buf, size_t n)
{
    switch (r->state) {
    case SS_WAITING: snprintf(buf, n, "%s", tr(S_ST_WAITING)); break;
    case SS_FEED: snprintf(buf, n, "%s", tr(S_ST_LOADING_FEED)); break;
    case SS_ARTICLES: snprintf(buf, n, tr(S_ST_N_OF_M), r->done, r->total); break;
    case SS_DONE: snprintf(buf, n, tr(S_ST_N_OF_M), r->total, r->total); break;
    case SS_HEADLINES: snprintf(buf, n, tr(S_ST_HEADLINES), r->total, r->done); break;
    case SS_NO_NEW: snprintf(buf, n, "%s", tr(S_ST_NO_NEW)); break;
    case SS_PARTIAL: snprintf(buf, n, tr(S_ST_N_OF_M), r->ok, r->total); break;
    case SS_FAILED: snprintf(buf, n, "%s", error_text(r->error)); break;
    case SS_SKIPPED:
        snprintf(buf, n, "%s", tr(S_ST_SKIPPED));
        if (r->done > 0) { /* cancelled half-way: say how far it got */
            size_t k = strlen(buf);
            snprintf(buf + k, n - k, "  \xC2\xB7  ");
            k = strlen(buf);
            snprintf(buf + k, n - k, tr(S_ST_N_OF_M), r->done, r->total);
        }
        break;
    }
}

static icon_t state_icon(sync_state_t s)
{
    switch (s) {
    case SS_WAITING: return ICON_CIRCLE;
    case SS_FEED:
    case SS_ARTICLES: return ICON_HOURGLASS;
    case SS_DONE:
    case SS_HEADLINES:
    case SS_NO_NEW: return ICON_CHECK;
    case SS_PARTIAL: return ICON_WARNING;
    case SS_FAILED: return ICON_CROSS;
    default: return ICON_DASH;
    }
}

/* ---- drawing */
static void draw_row(int k, int i)
{
    const sync_row_t *r = &shown[i];
    const int m = px(40), is = px(50), gap = px(28);
    int y = rows_y() + k * row_h(), h = row_h();
    gfx_fill(0, y, ui_W, h, GFX_WHITE);
    int busy = r->state == SS_FEED || r->state == SS_ARTICLES;
    icon_draw(state_icon(r->state), mx(m, is), y + (h - is) / 2, is, GFX_BLACK);
    int tx = m + is + gap, tw = ui_W - m - tx;
    int lh1 = text_line_height(FS.button), lh2 = text_line_height(FS.meta);
    int ty = y + (h - lh1 - lh2 - px(6)) / 2;
    text_draw_simple(r->name, FS.button, TFONT_BOLD, mx(tx, tw), ty, tw, 1, align_start(), GFX_BLACK);
    char st_text[160];
    status_text(r, st_text, sizeof(st_text));
    text_draw_simple(st_text, FS.meta, busy ? TFONT_BOLD : TFONT_REGULAR, mx(tx, tw), ty + lh1 + px(6), tw, 1,
                     align_start(), r->state == SS_WAITING || r->state == SS_SKIPPED ? GFX_DARK : GFX_BLACK);
    if (i + 1 < nshown && k < per_page - 1)
        gfx_hline(m, y + h - 1, ui_W - 2 * m, px(2), GFX_LIGHT);
}

static void draw_footer(void)
{
    const int m = px(56), w = ui_W - 2 * m, bh = px(100);
    int y = ui_H - footer_h();
    gfx_fill(0, y, ui_W, footer_h(), GFX_WHITE);
    gfx_hline(0, y, ui_W, px(4), GFX_BLACK);
    if (!shown_finished) {
        int bw = px(420);
        const char *label = cancel_requested ? tr(S_STOPPING) : tr(S_CANCEL);
        draw_button((ui_W - bw) / 2, y + (footer_h() - bh) / 2, bw, bh, label, BTN_OUTLINE,
                    cancel_requested ? ACT_NONE : ACT_REFRESH_CANCEL, 0);
        return;
    }
    /* Summary, then Close (or, after a check, Show headlines). */
    char l1[128], l2[256];
    if (mode == 0)
        snprintf(l1, sizeof(l1), tr(S_HEADLINES_FOUND), result.headlines, result.new_headlines);
    else
        snprintf(l1, sizeof(l1), tr(S_NEW_ARTICLES), result.new_articles);
    snprintf(l2, sizeof(l2), tr(S_SOURCES_SUMMARY), result.ok_sources, result.partial_sources, result.failed_sources);
    int ty = y + px(22);
    ty += text_draw_simple(l1, FS.button, TFONT_BOLD, m, ty, w, 1, TALIGN_CENTER, GFX_BLACK);
    ty += px(4);
    text_draw_simple(l2, FS.meta + px(2), TFONT_REGULAR, m, ty, w, 1, TALIGN_CENTER, GFX_BLACK);
    int by = y + footer_h() - bh - px(26);
    if (mode == 0 && hl.n > 0) {
        int bw = px(380), gap = px(30), x0 = (ui_W - 2 * bw - gap) / 2;
        draw_button(x0, by, bw, bh, tr(S_CLOSE), BTN_OUTLINE, ACT_REFRESH_CLOSE, 0);
        draw_button(x0 + bw + gap, by, bw, bh, tr(S_SHOW_HEADLINES), BTN_FILLED, ACT_SHOW_HEADLINES, 0);
        return;
    }
    int bw = px(420);
    draw_button((ui_W - bw) / 2, by, bw, bh, tr(S_CLOSE), BTN_FILLED, ACT_REFRESH_CLOSE, 0);
}

static void draw_pager_area(void)
{
    int y = ui_H - footer_h() - pager_h();
    draw_pager(y, pager_h(), page, pages());
}

static void draw_header_area(void)
{
    char count[64] = "";
    int finished_rows = 0;
    for (int i = 0; i < nshown; i++)
        finished_rows += shown[i].state >= SS_DONE;
    if (nshown)
        snprintf(count, sizeof(count), "%d / %d", finished_rows, nshown);
    draw_header(shown_finished ? tr(S_REFRESH_FINISHED) : tr(mode == 0 ? S_REFRESHING : S_DOWNLOADING), 0, count);
}

/* Draws the whole overlay (called from ui_refresh_screen). */
void refresh_overlay_draw(void)
{
    compute_per_page();
    if (page >= pages())
        page = pages() - 1;
    gfx_fill(0, 0, ui_W, ui_H, GFX_WHITE);
    draw_header_area();
    for (int k = 0; k < per_page; k++) {
        int i = page * per_page + k;
        if (i >= nshown)
            break;
        draw_row(k, i);
    }
    draw_pager_area();
    draw_footer();
}

/* ---- updates */
static int row_changed(const sync_row_t *a, const sync_row_t *b)
{
    return a->state != b->state || a->done != b->done || a->ok != b->ok || a->total != b->total ||
           a->error != b->error || a->name != b->name;
}

/* The line being worked on, or -1. */
static int busy_row(const sync_row_t *rows, int n)
{
    for (int i = 0; i < n; i++)
        if (rows[i].state == SS_FEED || rows[i].state == SS_ARTICLES)
            return i;
    return -1;
}

/* Reads the status. Returns -1 if nothing changed, 1 if the whole overlay
 * must be redrawn, 0 if only some lines changed (*old gets the previous
 * lines, to be freed by the caller). */
static int snapshot(int force, sync_row_t **old, int *nold)
{
    sync_row_t *rows;
    int n, finished;
    sync_result_t res;
    *old = NULL;
    *nold = 0;
    unsigned v = sync_status_get(st, &rows, &n, &finished, &res);
    if (!rows)
        return -1;
    if (!force && v == shown_version && finished == shown_finished && cancel_requested == shown_cancel) {
        free(rows);
        return -1;
    }
    compute_per_page();
    int whole = force || n != nshown || finished != shown_finished || cancel_requested != shown_cancel;
    /* Keep the line being worked on in view. */
    int b = busy_row(rows, n);
    if (b >= 0 && b / per_page != page) {
        page = b / per_page;
        whole = 1;
    }
    *old = shown;
    *nold = nshown;
    shown = rows;
    nshown = n;
    shown_version = v;
    shown_finished = finished;
    shown_cancel = cancel_requested;
    result = res;
    if (finished && running) {
        running = 0;
        if (mode == 1)
            list_reset(); /* new articles are at the top */
        else if (hl.n > 0 && !res.failed_sources && !res.cancelled)
            open_headlines_pending = 1; /* every feed read: straight to the headlines */
    }
    return whole;
}

static void apply(int force)
{
    sync_row_t *old;
    int nold;
    int whole = snapshot(force, &old, &nold);
    if (whole < 0)
        return;
    if (whole) {
        ui_refresh_screen(0);
    } else {
        /* Only the lines that changed, each with its own partial update. */
        for (int k = 0; k < per_page; k++) {
            int i = page * per_page + k;
            if (i >= nshown)
                break;
            if (i >= nold || row_changed(&shown[i], &old[i])) {
                draw_row(k, i);
                gfx_update(0, rows_y() + k * row_h(), ui_W, row_h(), 0);
            }
        }
        /* The "done / total" counter in the header. */
        draw_header_area();
        gfx_update(0, 0, ui_W, header_h(), 0);
    }
    free(old);
}

static void show_headlines(void);

static void tick(void)
{
    if (!active || !st)
        return;
    apply(0);
    if (open_headlines_pending) {
        open_headlines_pending = 0;
        show_headlines();
        return;
    }
    if (running)
        platform_timer(TICK_MS, tick);
}

static void worker(void *ud)
{
    sync_result_t res;
    if (mode == 0)
        sync_check((sync_status_t *)ud, &hl, &res);
    else
        sync_download((sync_status_t *)ud, &hl, &res);
}

static void start(void)
{
    if (!st) {
        ui_message(tr(S_ERR_UNKNOWN));
        return;
    }
    open_headlines_pending = 0;
    active = running = 1;
    page = 0;
    cancel_requested = shown_cancel = 0;
    shown_finished = 0;
    shown_version = 0;
    free(shown);
    shown = NULL;
    nshown = 0;
    memset(&result, 0, sizeof(result));
    sync_row_t *old;
    int nold;
    snapshot(1, &old, &nold);
    free(old);
    ui_refresh_screen(1);
    if (platform_run_async(worker, st)) {
        /* No thread: run here (the screen updates when it ends). */
        worker(st);
    }
    tick();
}

void refresh_overlay_start(void)
{
    headlines_free(&hl);
    mode = 0;
    st = sync_status_new();
    start();
}

void refresh_overlay_start_download(void)
{
    mode = 1;
    st = sync_status_new_download(&hl);
    start();
}

static void close_overlay(void)
{
    if (running)
        return;
    active = 0;
    sync_status_free(st);
    st = NULL;
    free(shown);
    shown = NULL;
    nshown = 0;
    if (mode == 1)
        headlines_free(&hl); /* downloaded: done with them */
    ui_refresh_screen(1);
}

/* After a check: the overlay closes and the headlines page opens. */
static void show_headlines(void)
{
    if (running)
        return;
    active = 0;
    sync_status_free(st);
    st = NULL;
    free(shown);
    shown = NULL;
    nshown = 0;
    if (hl.n > 0)
        ui_goto(SCR_HEADLINES);
    else
        ui_refresh_screen(1);
}

static void cancel(void)
{
    if (!running || cancel_requested)
        return;
    cancel_requested = 1;
    sync_status_cancel(st);
    apply(1);
}

void refresh_overlay_action(action_t a)
{
    switch (a) {
    case ACT_REFRESH_CANCEL:
        cancel();
        break;
    case ACT_REFRESH_CLOSE:
        if (mode == 0)
            headlines_free(&hl); /* closed without looking at them */
        close_overlay();
        break;
    case ACT_SHOW_HEADLINES:
        show_headlines();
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

void refresh_overlay_back(void)
{
    if (running)
        cancel();
    else
        refresh_overlay_action(ACT_REFRESH_CLOSE);
}

int ui_shutdown(void)
{
    if (ui_current() == SCR_ARTICLE)
        article_leave(); /* closing the app on an article keeps the place */
    if (!st || !running)
        return 1;
    sync_status_cancel(st);
    /* Downloads abort at once; give the worker a few seconds to save. */
    for (int i = 0; i < 100; i++) {
        sync_row_t *rows;
        int n, finished;
        sync_status_get(st, &rows, &n, &finished, NULL);
        free(rows);
        if (finished)
            return 1;
        usleep(50 * 1000);
    }
    return 0; /* still running: the caller must not free what it uses */
}

/* ---- test hook: shows the overlay for a staged status, without running */
void refresh_overlay_show(sync_status_t *staged, int download)
{
    mode = download ? 1 : 0;
    st = staged;
    active = 1;
    running = 0;
    page = 0;
    cancel_requested = shown_cancel = 0;
    shown_finished = 0;
    free(shown);
    shown = NULL;
    nshown = 0;
    sync_row_t *old;
    int nold;
    snapshot(1, &old, &nold);
    free(old);
    ui_refresh_screen(0);
}

void refresh_overlay_hide(void)
{
    active = 0;
    st = NULL;
    free(shown);
    shown = NULL;
    nshown = 0;
}
