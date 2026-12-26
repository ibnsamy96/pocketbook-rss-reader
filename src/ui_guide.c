/* Guide overlay: short instructions drawn over the real screens (on first
 * start and from Settings → How to use), and the "What's new" card shown
 * once after an update.
 *
 * Callouts point at the tap areas the screen registers while drawing
 * (hit_rect), so they follow the real layout in both directions. */
#include "brand.h"
#include "store.h"
#include "ui_internal.h"
#include "update.h"
#include "version.h"
#include "whatsnew.h"

#include <stdio.h>
#include <string.h>

typedef enum {
    BAND_BELOW,  /* box under the target */
    BAND_ABOVE,  /* box over the target */
    BAND_INSIDE, /* box in the middle of a large target */
} band_t;

typedef struct {
    action_t target;  /* tap area pointed at; ACT_NONE = between the page zones */
    action_t target2; /* also part of the target (the pager's two arrows) */
    band_t band;
    str_id text;
} callout_t;

#define MAX_CALLOUTS 5
#define FADE_KEEP 80 /* contrast left on the faded screen, of 256 */

typedef struct {
    screen_id screen; /* drawn underneath */
    str_id title;
    callout_t c[MAX_CALLOUTS];
    int nc;
    int ctrl_pct;     /* center of the step's control box, % of the screen height */
    int card;         /* a centered card with body text instead of callouts (2: with the app's name) */
    str_id body;      /* the card's text (cards only) */
} step_t;

static const step_t step_list = {SCR_LIST, S_GUIDE_T_LIST,
                                 {{ACT_OPEN_ARTICLE, ACT_NONE, BAND_BELOW, S_GUIDE_ROW},
                                  {ACT_PAGE_PREV, ACT_PAGE_NEXT, BAND_ABOVE, S_GUIDE_PAGER}},
                                 2, 58, 0, S_GUIDE_ROW};
static const step_t step_tools = {SCR_LIST, S_GUIDE_T_TOOLS,
                                  {{ACT_SEARCH, ACT_NONE, BAND_BELOW, S_GUIDE_SEARCH},
                                   {ACT_FILTERS, ACT_NONE, BAND_BELOW, S_GUIDE_FILTER},
                                   {ACT_TAGS, ACT_NONE, BAND_BELOW, S_GUIDE_TAGS},
                                   {ACT_STATS, ACT_NONE, BAND_BELOW, S_GUIDE_STATS}},
                                  4, 62, 0, S_GUIDE_ROW};
static const step_t step_bottom = {SCR_LIST, S_GUIDE_T_BOTTOM,
                                   {{ACT_REFRESH, ACT_NONE, BAND_ABOVE, S_GUIDE_REFRESH},
                                    {ACT_SELECT_MODE, ACT_NONE, BAND_ABOVE, S_GUIDE_SELECT},
                                    {ACT_NOTES, ACT_NONE, BAND_ABOVE, S_GUIDE_NOTES},
                                    {ACT_SETTINGS, ACT_NONE, BAND_ABOVE, S_GUIDE_SETTINGS}},
                                   4, 34, 0, S_GUIDE_ROW};
static const step_t step_article = {SCR_ARTICLE, S_GUIDE_T_ARTICLE,
                                    {{ACT_BACK, ACT_NONE, BAND_BELOW, S_GUIDE_BACK},
                                     {ACT_ZEN, ACT_NONE, BAND_BELOW, S_GUIDE_ZEN},
                                     {ACT_STAR, ACT_NONE, BAND_BELOW, S_GUIDE_STAR},
                                     {ACT_TOGGLE_READ, ACT_NONE, BAND_BELOW, S_GUIDE_MARK},
                                     {ACT_SHARE, ACT_NONE, BAND_BELOW, S_GUIDE_SHARE}},
                                    5, 66, 0, S_GUIDE_ROW};
static const step_t step_pages = {SCR_ARTICLE, S_GUIDE_T_PAGES,
                                  {{ACT_PAGE_PREV, ACT_NONE, BAND_INSIDE, S_GUIDE_ZONE_PREV},
                                   {ACT_NONE, ACT_NONE, BAND_INSIDE, S_GUIDE_KEYS},
                                   {ACT_PAGE_NEXT, ACT_NONE, BAND_INSIDE, S_GUIDE_ZONE_NEXT}},
                                  3, 84, 0, S_GUIDE_ROW};
static const step_t step_no_articles = {SCR_LIST, S_GUIDE_T_ARTICLE, {{0}}, 0, 50, 1, S_GUIDE_NO_ARTICLES};
/* First start only: the app's name, what it does, then the tour. */
static const step_t step_welcome = {SCR_LIST, S_GUIDE_WELCOME_TO, {{0}}, 0, 50, 2, S_GUIDE_WELCOME};

static int active;
static const step_t *steps[9];
static int nsteps, cur;
static int article_built; /* the article screen was set up for the guide */
/* What's new: one card with text made at start. */
static int whatsnew;
static char wn_title[128];
static char wn_body[4096];

int guide_active(void) { return active; }

int guide_steps(void) { return active ? nsteps : 0; }

static void start_tour(int welcome)
{
    nsteps = 0;
    if (welcome)
        steps[nsteps++] = &step_welcome;
    if (store_article_count() > 0) {
        steps[nsteps++] = &step_list;
        steps[nsteps++] = &step_tools;
        steps[nsteps++] = &step_bottom;
        steps[nsteps++] = &step_article;
        steps[nsteps++] = &step_pages;
    } else {
        steps[nsteps++] = &step_tools;
        steps[nsteps++] = &step_bottom;
        steps[nsteps++] = &step_no_articles;
    }
    cur = 0;
    whatsnew = 0;
    article_built = 0;
    active = 1;
}

void guide_start_tour(void) { start_tour(0); }

int guide_start_whatsnew(const char *since, const char *current)
{
    if (!whatsnew_collect(since, current, i18n_lang() == LANG_AR, tr(S_VERSION_HEAD), wn_body, sizeof(wn_body)))
        return 0;
    snprintf(wn_title, sizeof(wn_title), tr(S_WHATS_NEW), current);
    nsteps = 1;
    cur = 0;
    whatsnew = 1;
    active = 1;
    return 1;
}

void guide_on_start(void)
{
    if (store_data_damaged()) {
        ui_message(tr(S_DATA_DAMAGED)); /* the tour or What's new waits for the next start */
        return;
    }
    const char *last = store_last_version();
    if (strcmp(last, APP_VERSION) == 0)
        return;
    /* Before 1.1.0 nothing was saved: a fresh install has no settings and no articles. */
    int fresh = !*last && !store_settings_existed() && store_article_count() == 0;
    int older = !*last || !version_valid(last) || version_cmp(last, APP_VERSION) < 0;
    char since[32];
    snprintf(since, sizeof(since), "%s", last);
    store_set_last_version(APP_VERSION);
    store_save_settings();
    if (fresh)
        start_tour(1);
    else if (older)
        guide_start_whatsnew(since, APP_VERSION);
}

void guide_close(void)
{
    active = 0;
    whatsnew = 0;
    ui_refresh_screen(1);
}

static void go(int delta)
{
    int n = cur + delta;
    if (n < 0)
        return;
    if (n >= nsteps) {
        guide_close();
        return;
    }
    cur = n;
    ui_refresh_screen(1);
}

void guide_action(action_t a)
{
    if (a == ACT_GUIDE_NEXT)
        go(1);
    else if (a == ACT_GUIDE_SKIP)
        guide_close();
}

void guide_key(int forward, int back)
{
    if (back)
        guide_close();
    else
        go(forward ? 1 : -1);
}

/* ---- drawing */

typedef struct {
    int x, y, w, h;
} rect_t;

static int find_target(const callout_t *c, rect_t *r)
{
    int found = 0;
    for (int k = 0; k < 2; k++) {
        action_t a = k ? c->target2 : c->target;
        if (a == ACT_NONE)
            continue;
        rect_t t;
        if (hit_rect(a, &t.x, &t.y, &t.w, &t.h))
            continue;
        if (!found) {
            *r = t;
        } else { /* union */
            int x1 = r->x + r->w > t.x + t.w ? r->x + r->w : t.x + t.w;
            int y1 = r->y + r->h > t.y + t.h ? r->y + r->h : t.y + t.h;
            r->x = r->x < t.x ? r->x : t.x;
            r->y = r->y < t.y ? r->y : t.y;
            r->w = x1 - r->x;
            r->h = y1 - r->y;
        }
        found = 1;
    }
    return found;
}

static void draw_base(screen_id s)
{
    if (s == SCR_ARTICLE) {
        if (!article_built) {
            article_set_index(0);
            if (screen_article.enter)
                screen_article.enter();
            article_built = 1;
        }
        screen_article.draw();
    } else {
        screen_list.draw();
    }
}

static int text_size(void) { return FS.label + px(2); }

/* A white box with a black border and centered bold text. */
static void draw_box(const rect_t *b, text_layout_t *l)
{
    gfx_fill(b->x - px(6), b->y - px(6), b->w + px(12), b->h + px(12), GFX_WHITE);
    gfx_frame(b->x, b->y, b->w, b->h, px(4), GFX_BLACK);
    int pad = px(20);
    text_draw(l, 0, text_layout_lines(l), b->x + pad, b->y + pad, b->w - 2 * pad, TALIGN_CENTER, GFX_BLACK);
}

static void draw_callouts(const step_t *st)
{
    const int m = px(28), gap = px(20), pad = px(20), dist = px(64);
    rect_t tgt[MAX_CALLOUTS];
    int ok[MAX_CALLOUTS];
    for (int i = 0; i < st->nc; i++) {
        ok[i] = find_target(&st->c[i], &tgt[i]);
        if (!ok[i] && st->c[i].target == ACT_NONE && st->c[i].band == BAND_INSIDE) {
            /* Between the two page zones. */
            rect_t a, b;
            if (hit_rect(ACT_PAGE_PREV, &a.x, &a.y, &a.w, &a.h) == 0 &&
                hit_rect(ACT_PAGE_NEXT, &b.x, &b.y, &b.w, &b.h) == 0) {
                int l = a.x < b.x ? a.x + a.w : b.x + b.w, r = a.x < b.x ? b.x : a.x;
                tgt[i] = (rect_t){l, a.y, r - l, a.h};
                ok[i] = 2; /* no frame */
            }
        }
    }
    /* Fade the screen so the boxes stand out; the targets keep full contrast. */
    int keep[4 * MAX_CALLOUTS], nk = 0;
    for (int i = 0; i < st->nc; i++)
        if (ok[i] == 1 && st->c[i].band != BAND_INSIDE) {
            memcpy(keep + 4 * nk, &tgt[i], sizeof(int) * 4);
            nk++;
        }
    gfx_fade_except(keep, nk, FADE_KEEP);
    /* Boxes of one band share the width in slots, in the targets' order. */
    for (int band = BAND_BELOW; band <= BAND_INSIDE; band++) {
        int idx[MAX_CALLOUTS], n = 0;
        for (int i = 0; i < st->nc; i++)
            if (ok[i] && (int)st->c[i].band == band)
                idx[n++] = i;
        for (int a = 0; a < n; a++) /* sort by target center */
            for (int b = a + 1; b < n; b++)
                if (tgt[idx[b]].x + tgt[idx[b]].w / 2 < tgt[idx[a]].x + tgt[idx[a]].w / 2) {
                    int t = idx[a];
                    idx[a] = idx[b];
                    idx[b] = t;
                }
        if (!n)
            continue;
        int slot = (ui_W - 2 * m - (n - 1) * gap) / n;
        if (slot > px(760))
            slot = px(760);
        for (int k = 0; k < n; k++) {
            int i = idx[k];
            const rect_t *t = &tgt[i];
            int maxw = band == BAND_INSIDE ? t->w - 2 * px(30) : slot;
            const char *s = tr(st->c[i].text);
            int natural = text_width(s, text_size(), TFONT_BOLD) + 2 * pad + px(4);
            int bw = natural < maxw ? natural : maxw;
            text_layout_t *l = text_layout(s, text_size(), TFONT_BOLD, bw - 2 * pad, 8, TDIR_AUTO, 108);
            if (!l)
                continue;
            int bh = text_layout_height(l, 0, text_layout_lines(l)) + 2 * pad;
            int cx = t->x + t->w / 2;
            rect_t b = {cx - bw / 2, 0, bw, bh};
            if (band != BAND_INSIDE && n > 1) { /* stay inside the slot */
                int sx = m + k * (slot + gap);
                if (b.x < sx)
                    b.x = sx;
                if (b.x + bw > sx + slot)
                    b.x = sx + slot - bw;
            }
            if (b.x < m)
                b.x = m;
            if (b.x + bw > ui_W - m)
                b.x = ui_W - m - bw;
            if (band == BAND_BELOW)
                b.y = t->y + t->h + dist;
            else if (band == BAND_ABOVE)
                b.y = t->y - dist - bh;
            else
                b.y = t->y + t->h * 42 / 100 - bh / 2;

            if (ok[i] == 1) {
                int f = px(6), th = px(6);
                gfx_frame(t->x + f / 2, t->y + f / 2, t->w - f, t->h - f, th, GFX_BLACK);
                if (band != BAND_INSIDE) { /* connector from the frame to the box */
                    int ty = band == BAND_BELOW ? t->y + t->h : t->y;
                    int by = band == BAND_BELOW ? b.y : b.y + bh;
                    int tx = cx < t->x + px(20) ? t->x + px(20) : cx;
                    gfx_line(tx, ty, b.x + bw / 2, by, px(4), GFX_BLACK);
                    gfx_circle(tx, ty, px(9), px(9), GFX_BLACK);
                }
            }
            draw_box(&b, l);
            text_layout_free(l);
        }
    }
}

/* "n of N", then Skip and Next (or Done). */
static void draw_controls(int y, int x, int w, int with_skip)
{
    int bh = px(96), gap = px(24);
    char n[32];
    snprintf(n, sizeof(n), tr(S_GUIDE_STEP), cur + 1, nsteps);
    int last = cur == nsteps - 1;
    int bw = (w - gap) / 2;
    if (nsteps > 1)
        text_draw_simple(n, FS.meta, TFONT_REGULAR, x, y, w, 1, TALIGN_CENTER, GFX_DARK);
    int by = y + text_line_height(FS.meta) + px(16);
    /* Logical order (draw_button mirrors in Arabic): Skip first, then Next. */
    if (with_skip && !last) {
        draw_button(x, by, bw, bh, tr(S_GUIDE_SKIP), BTN_OUTLINE, ACT_GUIDE_SKIP, 0);
        draw_button(x + bw + gap, by, w - bw - gap, bh, tr(S_GUIDE_NEXT), BTN_FILLED, ACT_GUIDE_NEXT, 0);
    } else {
        int dw = w / 2;
        draw_button(x + (w - dw) / 2, by, dw, bh, tr(last ? S_DONE : S_GUIDE_NEXT), BTN_FILLED, ACT_GUIDE_NEXT, 0);
    }
}

static int controls_height(void) { return text_line_height(FS.meta) + px(16) + px(96); }

static void draw_control_box(const step_t *st)
{
    const int m = px(90), pad = px(30), w = ui_W - 2 * m;
    int title_h = text_line_height(FS.header);
    int tap_h = text_line_height(FS.meta);
    int h = pad + title_h + px(10) + tap_h + px(18) + controls_height() + pad;
    int y = ui_H * st->ctrl_pct / 100 - h / 2;
    gfx_fill(m - px(8), y - px(8), w + px(16), h + px(16), GFX_WHITE);
    gfx_frame(m, y, w, h, px(5), GFX_BLACK);
    int ty = y + pad;
    text_draw_simple(tr(st->title), FS.header, TFONT_BOLD, m + pad, ty, w - 2 * pad, 1, TALIGN_CENTER, GFX_BLACK);
    ty += title_h + px(10);
    text_draw_simple(tr(S_GUIDE_TAP), FS.meta, TFONT_REGULAR, m + pad, ty, w - 2 * pad, 1, TALIGN_CENTER, GFX_DARK);
    ty += tap_h + px(18);
    draw_controls(ty, m + pad, w - 2 * pad, 1);
}

/* The welcome card's top: "Welcome to", then the name in the interface
 * language and in the other one. Returns its height (draws when draw). */
static int welcome_head(int x, int y, int w, int draw)
{
    brand_name_t first = i18n_lang() == LANG_AR ? BRAND_NAME_AR : BRAND_NAME_EN;
    brand_name_t second = first == BRAND_NAME_AR ? BRAND_NAME_EN : BRAND_NAME_AR;
    int h = text_line_height(FS.button) + px(6), h1 = brand_height(first, px(84)), h2 = brand_height(second, px(44));
    if (draw) {
        text_draw_simple(tr(S_GUIDE_WELCOME_TO), FS.button, TFONT_REGULAR, x, y, w, 1, TALIGN_CENTER, GFX_DARK);
        brand_draw(first, px(84), x, y + h, w, TALIGN_CENTER, GFX_BLACK);
        brand_draw(second, px(44), x, y + h + h1, w, TALIGN_CENTER, GFX_BLACK);
    }
    return h + h1 + h2;
}

static void draw_card(const char *title, const char *body, int with_name)
{
    gfx_fade_except(NULL, 0, FADE_KEEP);
    const int m = px(64), pad = px(40), w = ui_W - 2 * m;
    int title_h = with_name ? welcome_head(0, 0, w - 2 * pad, 0) : text_line_height(FS.header);
    text_layout_t *l = text_layout(body, FS.button, TFONT_REGULAR, w - 2 * pad, 22, TDIR_AUTO, 118);
    int body_h = l ? text_layout_height(l, 0, text_layout_lines(l)) : 0;
    if (l)
        text_layout_set_paragraph_gap(l, px(14));
    body_h = l ? text_layout_height(l, 0, text_layout_lines(l)) : 0;
    int h = pad + title_h + px(28) + body_h + px(36) + controls_height() + pad;
    if (h > ui_H - px(80))
        h = ui_H - px(80);
    int y = (ui_H - h) / 2;
    gfx_fill(m - px(10), y - px(10), w + px(20), h + px(20), GFX_WHITE);
    gfx_frame(m, y, w, h, px(5), GFX_BLACK);
    int ty = y + pad;
    if (with_name)
        welcome_head(m + pad, ty, w - 2 * pad, 1);
    else
        text_draw_simple(title, FS.header, TFONT_BOLD, m + pad, ty, w - 2 * pad, 2, TALIGN_CENTER, GFX_BLACK);
    ty += title_h + px(14);
    gfx_hline(m + pad, ty, w - 2 * pad, px(3), GFX_BLACK);
    ty += px(14);
    if (l) {
        text_draw(l, 0, text_layout_lines(l), m + pad, ty, w - 2 * pad, align_start(), GFX_BLACK);
        text_layout_free(l);
    }
    draw_controls(y + h - pad - controls_height(), m + pad, w - 2 * pad, with_name); /* welcome: Skip too */
}

void guide_draw(void)
{
    const step_t *st = whatsnew ? NULL : steps[cur];
    draw_base(st ? st->screen : SCR_LIST);
    /* The screen's tap areas place the callouts, then only the guide responds. */
    if (st && !st->card)
        draw_callouts(st);
    hits_clear();
    hit_add(0, 0, ui_W, ui_H, ACT_GUIDE_NEXT, 0);
    if (whatsnew)
        draw_card(wn_title, wn_body, 0);
    else if (st->card)
        draw_card(tr(st->title), tr(st->body), st->card == 2);
    else
        draw_control_box(st);
}
