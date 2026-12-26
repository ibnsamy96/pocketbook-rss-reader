#include "brand.h"
#include "icons.h"
#include "img.h"
#include "net.h"
#include "notes.h"
#include "platform.h"
#include "prefs.h"
#include "store.h"
#include "tags.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int ui_W, ui_H;
font_sizes_t FS;

/* Partial e-ink updates leave ghosting; force a full refresh now and then. */
#define PARTIALS_BEFORE_FULL 6
static int partial_count;

/* ------------------------------------------------------------ layout */

int px(int v) { return (v * ui_W + 536) / 1072; }

int mx(int x, int w) { return i18n_rtl() ? ui_W - x - w : x; }

text_align_t align_start(void) { return i18n_rtl() ? TALIGN_RIGHT : TALIGN_LEFT; }
text_align_t align_end(void) { return i18n_rtl() ? TALIGN_LEFT : TALIGN_RIGHT; }

/* ------------------------------------------------------------ hits */

typedef struct {
    int x, y, w, h;
    action_t action;
    int param;
} hit_t;

#define MAX_HITS 96
static hit_t hits[MAX_HITS];
static int nhits;

void hits_clear(void) { nhits = 0; }

int hit_rect(action_t a, int *x, int *y, int *w, int *h)
{
    for (int i = 0; i < nhits; i++)
        if (hits[i].action == a) {
            *x = hits[i].x;
            *y = hits[i].y;
            *w = hits[i].w;
            *h = hits[i].h;
            return 0;
        }
    return -1;
}

void hit_add(int x, int y, int w, int h, action_t action, int param)
{
    if (nhits < MAX_HITS)
        hits[nhits++] = (hit_t){x, y, w, h, action, param};
}

/* ------------------------------------------------------------ drawing */

const char HEADER_BRAND[] = "Al-Saheefa";

int draw_header_buttons(const char *title, int with_back, const char *end_text, const header_btn_t *btns, int nbtns)
{
    const int h = px(116), m = px(40);
    gfx_fill(0, 0, ui_W, h, GFX_WHITE);
    int start_w = 0;
    if (with_back) {
        /* A drawn chevron pointing to the start edge, then the word: text
         * arrows would be reordered by the bidi algorithm in Arabic. */
        const char *label = tr(S_BACK);
        int is = px(30), gap = px(10);
        start_w = is + gap + text_width(label, FS.button, TFONT_BOLD) + 2 * m;
        int bx = mx(0, start_w);
        int lh = text_line_height(FS.button);
        int ix = mx(m, is), iy = (h - is) / 2;
        icon_draw(i18n_rtl() ? ICON_CHEVRON_RIGHT : ICON_CHEVRON_LEFT, ix, iy, is, GFX_BLACK);
        int tw = start_w - 2 * m - is - gap;
        text_draw_simple(label, FS.button, TFONT_BOLD, mx(m + is + gap, tw), (h - lh) / 2, tw + px(4), 1,
                         align_start(), GFX_BLACK);
        hit_add(bx, 0, start_w, h, ACT_BACK, 0);
    }
    /* Buttons at the end side, the first one outermost: an icon, with a
     * label after it. Neighbouring buttons share their margin. */
    int btn_w = 0;
    for (int b = 0; b < nbtns; b++) {
        const header_btn_t *hb = &btns[b];
        if (hb->icon < 0)
            continue;
        int is = hb->icon == ICON_CROSS ? px(34) : px(52), gap = px(14), pad = b == 0 ? m : m / 2;
        const char *lab = hb->label;
        int lw = lab && *lab ? text_width(lab, FS.button, TFONT_BOLD) + gap : 0;
        int w = is + lw + pad + m / 2;
        int lx = ui_W - btn_w - w; /* logical x */
        int bx = mx(lx, w);
        /* Logical order icon, label; in Arabic the icon sits on the right. */
        int inner = bx + (i18n_rtl() ? pad : m / 2);
        int ix = i18n_rtl() ? inner + lw : inner;
        icon_draw((icon_t)hb->icon, ix, (h - is) / 2, is, GFX_BLACK);
        if (lw) {
            int tx = i18n_rtl() ? inner : inner + is + gap;
            text_draw_simple(lab, FS.button, TFONT_BOLD, tx, (h - text_line_height(FS.button)) / 2, lw - gap, 1,
                             TALIGN_CENTER, GFX_BLACK);
        }
        hit_add(bx, 0, w, h, hb->action, hb->param);
        btn_w += w;
    }
    int end_w = btn_w;
    if (end_text && *end_text) {
        int tw = text_width(end_text, FS.meta, TFONT_REGULAR) + 2 * m;
        int ex = mx(ui_W - btn_w - tw + (btn_w ? m : 0), tw);
        text_draw_simple(end_text, FS.meta, TFONT_REGULAR, ex + m, (h - text_line_height(FS.meta)) / 2, tw - 2 * m, 1,
                         TALIGN_CENTER, GFX_DARK);
        end_w = btn_w + tw - (btn_w ? m : 0);
    }
    if (title && *title) {
        if (with_back) {
            /* Centred between the back button and the end text, or just
             * after the back button when the end side is wide. */
            int side = start_w > end_w ? start_w : end_w;
            int tw = ui_W - 2 * side, tx = side;
            if (tw < ui_W / 4) {
                tx = i18n_rtl() ? end_w : start_w;
                tw = ui_W - start_w - end_w;
            }
            text_draw_simple(title, FS.header * 3 / 4, TFONT_BOLD, tx, (h - text_line_height(FS.header * 3 / 4)) / 2,
                             tw, 1, tw == ui_W - 2 * side ? TALIGN_CENTER : align_start(), GFX_BLACK);
        } else if (title == HEADER_BRAND) {
            /* The name like a newspaper's masthead, a little larger than a title. */
            int tw = ui_W - 2 * m - end_w, size = FS.header * 112 / 100;
            brand_draw_middle(BRAND_UI, size, mx(m, tw), h / 2, tw, align_start(), GFX_BLACK);
        } else {
            int tw = ui_W - 2 * m - end_w;
            text_draw_simple(title, FS.header, TFONT_BOLD, mx(m, tw), (h - text_line_height(FS.header)) / 2, tw, 1,
                             align_start(), GFX_BLACK);
        }
    }
    gfx_hline(0, h - px(4), ui_W, px(4), GFX_BLACK);
    return h;
}

void draw_chevron_forward(int lx, int y, int size, uint8_t color)
{
    icon_draw(i18n_rtl() ? ICON_CHEVRON_LEFT : ICON_CHEVRON_RIGHT, mx(lx, size), y, size, color);
}

int draw_header_button(const char *title, int with_back, const char *end_text, int icon, const char *btn_label,
                       action_t btn_action)
{
    header_btn_t b = {icon, btn_label, btn_action, 0};
    return draw_header_buttons(title, with_back, end_text, &b, icon >= 0 ? 1 : 0);
}

int draw_header(const char *title, int with_back, const char *end_text)
{
    return draw_header_button(title, with_back, end_text, -1, NULL, ACT_NONE);
}

void draw_button(int lx, int y, int w, int h, const char *label, btn_style_t style, action_t action, int param)
{
    int x = mx(lx, w);
    int border = px(3);
    uint8_t fg = GFX_BLACK;
    if (style == BTN_FILLED) {
        gfx_fill(x, y, w, h, GFX_BLACK);
        fg = GFX_WHITE;
    } else if (style == BTN_OUTLINE) {
        gfx_fill(x, y, w, h, GFX_WHITE);
        gfx_frame(x, y, w, h, border, GFX_BLACK);
    }
    int lh = text_line_height(FS.button);
    text_draw_simple(label, FS.button, TFONT_BOLD, x + px(12), y + (h - lh) / 2, w - px(24), 1, TALIGN_CENTER, fg);
    if (action != ACT_NONE)
        hit_add(x, y, w, h, action, param);
}

void draw_pager(int y, int h, int page, int pages)
{
    gfx_fill(0, y, ui_W, h, GFX_WHITE);
    if (pages <= 1)
        return;
    char buf[32];
    snprintf(buf, sizeof(buf), tr(S_PAGE_OF), page + 1, pages);
    int lh = text_line_height(FS.button);
    text_draw_dir(buf, FS.button, TFONT_REGULAR, 0, y + (h - lh) / 2, ui_W, 1, TALIGN_CENTER, GFX_BLACK, TDIR_LTR);
    /* Arrows point the way pages move in the reading direction. */
    const char *prev = i18n_rtl() ? "\xE2\x80\xBA" : "\xE2\x80\xB9";
    const char *next = i18n_rtl() ? "\xE2\x80\xB9" : "\xE2\x80\xBA";
    int bw = px(200), size = FS.header;
    int alh = text_line_height(size);
    if (page > 0) {
        int x = mx(px(24), bw);
        text_draw_simple(prev, size, TFONT_BOLD, x, y + (h - alh) / 2, bw, 1, TALIGN_CENTER, GFX_BLACK);
        hit_add(x, y, bw, h, ACT_PAGE_PREV, 0);
    }
    if (page < pages - 1) {
        int x = mx(ui_W - px(24) - bw, bw);
        text_draw_simple(next, size, TFONT_BOLD, x, y + (h - alh) / 2, bw, 1, TALIGN_CENTER, GFX_BLACK);
        hit_add(x, y, bw, h, ACT_PAGE_NEXT, 0);
    }
}

void draw_centered_text(const char *text, int y, int h, int size, uint8_t color)
{
    int m = px(80);
    text_layout_t *l = text_layout(text, size, TFONT_REGULAR, ui_W - 2 * m, 0, TDIR_AUTO, 140);
    if (!l)
        return;
    text_layout_set_paragraph_gap(l, px(16));
    int th = text_layout_height(l, 0, text_layout_lines(l));
    text_draw(l, 0, text_layout_lines(l), m, y + (h - th) / 2, ui_W - 2 * m, TALIGN_CENTER, color);
    text_layout_free(l);
}

void draw_gray(int x, int y, int w, int h, const uint8_t *data)
{
    gfx_blit(x, y, data, w, h, w);
}

void tag_swatch(int x, int y, int w, int h, int color)
{
    if (w <= 2 || h <= 2)
        return;
    uint8_t tone, ink;
    tag_pattern_t pat;
    tag_gray((tag_color_t)color, &tone, &pat, &ink);
    uint8_t *buf = malloc((size_t)w * (size_t)h);
    if (!buf)
        return;
    int p = h / 3 > px(8) ? h / 3 : px(8); /* pattern period */
    if (p < 4)
        p = 4;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int on = 0;
            switch (pat) {
            case TAGPAT_DIAGONAL: on = (i + j) % p < p / 2; break;
            case TAGPAT_HSTRIPES: on = j % p < p / 2; break;
            case TAGPAT_CROSS: on = i % p < p / 4 + 1 || j % p < p / 4 + 1; break;
            case TAGPAT_DOTS: {
                int dx = i % p - p / 2, dy = j % p - p / 2;
                on = dx * dx + dy * dy <= (p * p) / 10;
                break;
            }
            default: break;
            }
            buf[(size_t)j * w + i] = on ? ink : tone;
        }
    gfx_blit(x, y, buf, w, h, w); /* a picture area: keeps its tones in every theme */
    free(buf);
    int t = px(2) > 1 ? px(2) : 1;
    gfx_frame(x, y, w, h, t, GFX_BLACK);
    gfx_color_rect(x + t, y + t, w - 2 * t, h - 2 * t, tag_color_rgb((tag_color_t)color));
}

static void chip_metrics(int h, const tag_t *tag, const char *text, int size, int max_w, int *sw, int *tw, int *w)
{
    const char *label = tag ? tag->name : text ? text : "";
    int pad = h / 4;
    *sw = tag ? h - 2 * px(6) : 0;
    int room = max_w - 2 * pad - (*sw ? *sw + pad : 0);
    *tw = text_width(label, size, TFONT_REGULAR);
    if (*tw > room)
        *tw = room > 0 ? room : 0;
    *w = 2 * pad + (*sw ? *sw + pad : 0) + *tw;
}

int tag_chip_width(int h, const tag_t *tag, const char *text, int size, int max_w)
{
    int sw, tw, w;
    chip_metrics(h, tag, text, size, max_w, &sw, &tw, &w);
    return w;
}

int tag_chip(int lx, int y, int h, const tag_t *tag, const char *text, int size, int max_w)
{
    int sw, tw, w;
    chip_metrics(h, tag, text, size, max_w, &sw, &tw, &w);
    if (w <= 0)
        return 0;
    int pad = h / 4;
    int x = mx(lx, w);
    gfx_fill(x, y, w, h, GFX_WHITE);
    gfx_frame(x, y, w, h, px(2), tag ? GFX_DARK : GFX_GRAY);
    int tx = lx + pad;
    if (tag) {
        tag_swatch(mx(lx + pad, sw), y + px(6), sw, sw, tag->color);
        tx += sw + pad;
    }
    const char *label = tag ? tag->name : text ? text : "";
    int lh = text_line_height(size);
    if (!tag && label[0] == '+' && label[1] >= '0' && label[1] <= '9') /* "+3": left to right */
        text_draw_dir(label, size, TFONT_REGULAR, mx(tx, tw), y + (h - lh) / 2, tw, 1, TALIGN_CENTER, GFX_BLACK,
                      TDIR_LTR);
    else
        text_draw_simple(label, size, TFONT_REGULAR, mx(tx, tw), y + (h - lh) / 2, tw, 1, align_start(), GFX_BLACK);
    return w;
}

void format_date(int64_t t, char *buf, int n)
{
    if (t <= 0) {
        buf[0] = 0;
        return;
    }
    time_t tt = (time_t)t, now = time(NULL);
    struct tm tm, tn;
    localtime_r(&tt, &tm);
    localtime_r(&now, &tn);
    if (tm.tm_year == tn.tm_year)
        snprintf(buf, (size_t)n, i18n_rtl() ? "%d %s، %02d:%02d" : "%d %s, %02d:%02d", tm.tm_mday,
                 tr_month(tm.tm_mon), tm.tm_hour, tm.tm_min);
    else
        snprintf(buf, (size_t)n, "%d %s %d", tm.tm_mday, tr_month(tm.tm_mon), tm.tm_year + 1900);
}

/* "4 min", with the Arabic number forms. */
void format_minutes(int minutes, char *buf, int n)
{
    if (i18n_rtl() && minutes == 1)
        snprintf(buf, (size_t)n, "%s", tr(S_MIN_ONE));
    else if (i18n_rtl() && minutes == 2)
        snprintf(buf, (size_t)n, "%s", tr(S_MIN_TWO));
    else
        snprintf(buf, (size_t)n, tr(i18n_rtl() && minutes <= 10 ? S_MIN_FEW : S_MIN_SHORT), minutes);
}

void format_words(int words, char *buf, int n)
{
    int few = i18n_rtl() && words % 100 >= 3 && words % 100 <= 10;
    snprintf(buf, (size_t)n, tr(few ? S_WORDS_FEW : S_WORDS_N), words);
}

void format_meta(const char *source, int64_t t, int rtl, const char *extra, char *buf, int n)
{
    char date[64];
    format_date(t, date, sizeof(date));
    /* RLM/LRM closes the source name; RLE/LRE ... PDF keeps each part in the
     * interface's direction. */
    const char *close = rtl ? "\xE2\x80\x8F" : "\xE2\x80\x8E";
    const char *embed = i18n_rtl() ? "\xE2\x80\xAB" : "\xE2\x80\xAA";
    int k = snprintf(buf, (size_t)n, "%s%s", source, close);
    if (date[0] && k < n)
        k += snprintf(buf + k, (size_t)(n - k), "  \xC2\xB7  %s%s\xE2\x80\xAC%s", embed, date, close);
    if (extra && *extra && k < n)
        snprintf(buf + k, (size_t)(n - k), "  \xC2\xB7  %s%s\xE2\x80\xAC", embed, extra);
}

int article_rows_per_page(int list_h)
{
    int n = list_h / px(262);
    return n < 1 ? 1 : n;
}

void draw_article_row(int idx, int y, int h, action_t action, int param, int checkbox)
{
    const article_t *art = store_article(idx);
    if (!art)
        return;
    const int m = px(40), gap = px(28);
    int tx = m, tw = ui_W - 2 * m;
    int x0 = m; /* logical start of the row's content */
    if (checkbox >= 0) {
        int box = px(56);
        draw_checkbox(mx(m, box), y + (h - box) / 2, box, checkbox);
        x0 = m + box + px(28);
        tx = x0;
        tw = ui_W - m - tx;
    }

    gray_t th = {0};
    if (art->has_image && img_load_thumb(art->id, &th) == 0) {
        int ts = th.w;
        int ty = y + (h - ts) / 2;
        draw_gray(mx(x0, ts), ty, th.w, th.h, th.px);
        tx = x0 + ts + gap;
        tw = ui_W - m - tx;
        img_free(&th);
    }

    /* Article text follows the article's own language, not the interface's. */
    int rtl = text_is_rtl(art->title[0] ? art->title : art->summary);
    text_align_t al = rtl ? TALIGN_RIGHT : TALIGN_LEFT;

    /* Read articles: gray regular title, and a check mark before the meta. */
    int cy = y + px(26);
    cy += text_draw_simple(art->title, FS.title_list, art->read ? TFONT_REGULAR : TFONT_BOLD, mx(tx, tw), cy, tw, 2, al,
                           art->read ? 0x70 : GFX_BLACK);
    cy += px(6);

    char meta[512];
    char extra[96];
    format_minutes(reading_minutes(store_article_words(idx)), extra, sizeof(extra));
    int started = !art->read && art->progress > 0 && art->progress < 100;
    if (started) { /* how far the reader got */
        size_t el = strlen(extra);
        snprintf(extra + el, sizeof(extra) - el, "  \xC2\xB7  %d%%", art->progress);
    }
    int with_note = 0, nnotes = notes_count_for(art->id, &with_note);
    if (nnotes) {
        size_t el = strlen(extra);
        snprintf(extra + el, sizeof(extra) - el, "  \xC2\xB7  ");
        el = strlen(extra);
        snprintf(extra + el, sizeof(extra) - el, tr(S_N_HIGHLIGHTS), nnotes);
    }
    format_meta(art->source_name, art->date ? art->date : art->fetched, rtl, extra, meta, sizeof(meta));
    int mtx = mx(tx, tw), mtw = tw;
    /* Marks before the meta: starred, read. */
    int marks[2] = {art->starred ? ICON_STAR : -1, art->read ? ICON_CHECK : -1};
    for (int k = 0; k < 2; k++) {
        if (marks[k] < 0)
            continue;
        int is = text_line_height(FS.meta) * 8 / 10, ig = px(12);
        int ix = rtl ? mtx + mtw - is : mtx;
        icon_draw((icon_t)marks[k], ix, cy + (text_line_height(FS.meta) - is) / 2, is, GFX_DARK);
        mtw -= is + ig;
        if (!rtl)
            mtx += is + ig;
    }
    cy += text_draw_dir(meta, FS.meta, TFONT_REGULAR, mtx, cy, mtw, 1, al, GFX_DARK, rtl ? TDIR_RTL : TDIR_LTR);
    cy += px(6);
    if (started) { /* a thin bar: the part read */
        int bw = tw / 3, bh = px(6), bx = mx(tx, tw);
        int lx = rtl ? bx + tw - bw : bx;
        gfx_fill(lx, cy, bw, bh, GFX_LIGHT);
        int fw = bw * art->progress / 100;
        gfx_fill(rtl ? lx + bw - fw : lx, cy, fw, bh, GFX_DARK);
        cy += bh + px(8);
    }
    if (art->ntags) { /* up to 3 small tag chips, then "+N", in the article's direction */
        int ch = px(42), cur = 0, shown = 0, same = rtl == i18n_rtl();
        cy += px(4);
        for (int k = 0; k < art->ntags; k++) {
            const tag_t *t = tags_by_id(art->tags[k]);
            if (!t)
                continue;
            char more[32];
            int rest = art->ntags - k;
            if (shown == 3 && rest > 0) {
                snprintf(more, sizeof(more), "+%d", rest);
                int w = tag_chip_width(ch, NULL, more, FS.small, tw);
                tag_chip(same ? tx + cur : tx + tw - cur - w, cy, ch, NULL, more, FS.small, tw);
                break;
            }
            int w = tag_chip_width(ch, t, NULL, FS.small, tw / 3);
            if (cur + w > tw)
                break;
            tag_chip(same ? tx + cur : tx + tw - cur - w, cy, ch, t, NULL, FS.small, tw / 3);
            cur += w + px(12);
            shown++;
        }
        cy += ch + px(10);
    }

    int remaining = y + h - px(18) - cy;
    int lines = remaining / text_line_height(FS.summary);
    if (lines > 2)
        lines = 2;
    if (lines > 0 && art->summary && *art->summary)
        text_draw_simple(art->summary, FS.summary, TFONT_REGULAR, mx(tx, tw), cy, tw, lines, al, 0x30);

    hit_add(0, y, ui_W, h, action, param);
}

void draw_nav_row(int y, int h, int icon, const char *title, const char *summary, action_t action, int param)
{
    const int m = px(48), is = px(56), cs = px(30);
    int tx = m, tw = ui_W - 2 * m - px(60);
    if (icon >= 0) {
        icon_draw((icon_t)icon, mx(m, is), y + (h - is) / 2, is, GFX_BLACK);
        tx = m + is + px(32);
        tw = ui_W - m - px(60) - tx;
    }
    int lt = text_line_height(FS.button + px(4)), ls = text_line_height(FS.meta);
    int ty = y + (h - lt - (summary ? ls + px(6) : 0)) / 2;
    text_draw_simple(title, FS.button + px(4), TFONT_BOLD, mx(tx, tw), ty, tw, 1, align_start(), GFX_BLACK);
    if (summary)
        text_draw_simple(summary, FS.meta, TFONT_REGULAR, mx(tx, tw), ty + lt + px(6), tw, 1, align_start(), GFX_DARK);
    draw_chevron_forward(ui_W - m - cs, y + (h - cs) / 2, cs, GFX_BLACK);
    gfx_hline(mx(m, ui_W - 2 * m), y + h - px(2), ui_W - 2 * m, px(2), GFX_LIGHT);
    hit_add(0, y, ui_W, h, action, param);
}

/* A box that opens another page: its name, what is chosen (a few lines, in
 * gray) and a chevron at the end side. */
#define TILE_TOP px(22)
#define TILE_BOTTOM px(16)
/* The height of a tile with a one-line name and one line of value. */
int tile_height_1(void)
{
    return TILE_TOP + text_line_height(FS.button) + px(10) + text_line_height(FS.small + px(1)) + TILE_BOTTOM;
}

void draw_link_tile(int lx, int y, int w, int h, const char *name, const char *value, action_t act)
{
    const int pad = px(24), cs = px(26), tw = w - 2 * pad - cs - px(16);
    int vs = FS.small + px(1), vlh = text_line_height(vs);
    int ty = y + TILE_TOP;
    ty += text_draw_simple(name, FS.button, TFONT_BOLD, mx(lx + pad, tw), ty, tw, 2, align_start(), GFX_BLACK) +
          px(10);
    int lines = (y + h - TILE_BOTTOM - ty) / vlh;
    if (lines > 0)
        text_draw_simple(value, vs, TFONT_REGULAR, mx(lx + pad, tw), ty, tw, lines, align_start(), GFX_DARK);
    draw_chevron_forward(lx + w - pad - cs, y + (h - cs) / 2, cs, GFX_BLACK);
    int x = mx(lx, w);
    gfx_frame(x, y, w, h, px(2), GFX_BLACK);
    hit_add(x, y, w, h, act, 0);
}

int draw_segmented(int y, const str_id *names, int n, int cur, action_t act)
{
    const int m = px(40), w = ui_W - 2 * m, bh = px(84);
    int q = w / n;
    for (int k = 0; k < n; k++) {
        int lx = m + k * q - (k ? px(3) : 0), bw = (k == n - 1 ? w - k * q : q) + (k ? px(3) : 0);
        draw_button(lx, y, bw, bh, tr(names[k]), cur == k ? BTN_FILLED : BTN_OUTLINE, act, k);
    }
    return bh;
}

int draw_check_row(int y, const char *label, int checked, action_t action, int param)
{
    const int m = px(48), box = px(56), w = ui_W - 2 * m, tw = w - box - px(28);
    int lh = text_line_height(FS.button);
    int lines = 1;
    text_layout_t *l = text_layout(label, FS.button, TFONT_REGULAR, tw, 2, TDIR_AUTO, 100);
    if (l) {
        lines = text_layout_lines(l);
        text_layout_free(l);
    }
    int rh = lines > 1 ? px(40) + lines * lh : px(84);
    draw_checkbox(mx(m, box), y + (rh - box) / 2, box, checked);
    text_draw_simple(label, FS.button, TFONT_REGULAR, mx(m + box + px(28), tw), y + (rh - lines * lh) / 2, tw, 2,
                     align_start(), GFX_BLACK);
    hit_add(0, y, ui_W, rh, action, param);
    return rh;
}

void draw_checkbox(int x, int y, int s, int checked)
{
    int b = px(3) > 2 ? px(3) : 2;
    if (!checked) {
        gfx_fill(x, y, s, s, GFX_WHITE);
        gfx_frame(x, y, s, s, b, GFX_BLACK);
        return;
    }
    gfx_fill(x, y, s, s, GFX_BLACK);
    /* White tick: a short stroke down-right, then a long one up-right. */
    int t = s / 8 > 2 ? s / 8 : 2;
    int x0 = x + s * 22 / 100, y0 = y + s * 50 / 100;
    int x1 = x + s * 42 / 100, y1 = y + s * 70 / 100;
    int x2 = x + s * 80 / 100, y2 = y + s * 28 / 100;
    for (int i = 0; i <= x1 - x0; i++)
        gfx_fill(x0 + i, y0 + i * (y1 - y0) / (x1 - x0) - t / 2, t, t, GFX_WHITE);
    for (int i = 0; i <= x2 - x1; i++)
        gfx_fill(x1 + i, y1 - i * (y1 - y2) / (x2 - x1) - t / 2, t, t, GFX_WHITE);
}

static void pill(int x, int y, int w, int h, uint8_t c)
{
    int r = h / 2;
    gfx_circle(x + r, y + r, r, 0, c);
    gfx_circle(x + w - r, y + r, r, 0, c);
    gfx_fill(x + r, y, w - 2 * r, h, c);
}

void draw_switch(int x, int y, int w, int h, int on)
{
    int b = px(4) > 2 ? px(4) : 2;
    pill(x, y, w, h, GFX_BLACK);
    if (!on)
        pill(x + b, y + b, w - 2 * b, h - 2 * b, GFX_WHITE);
    /* The knob sits at the end side when on (mirrored in Arabic). */
    int r = h / 2, kr = r - b - px(4);
    int at_end = on ? !i18n_rtl() : i18n_rtl();
    int cx = at_end ? x + w - r : x + r;
    if (on)
        gfx_circle(cx, y + r, kr, 0, GFX_WHITE);
    else
        gfx_circle(cx, y + r, kr, 0, GFX_BLACK);
}

/* ------------------------------------------------------------ dialogs */

typedef enum { DLG_NONE, DLG_MESSAGE, DLG_CONFIRM, DLG_CHOICE3 } dlg_type;
static struct {
    dlg_type type;
    char *text;
    char *yes;
    char *no; /* NULL: Cancel */
    char *alt; /* DLG_CHOICE3: the middle button */
    confirm_fn fn;
    void *ud;
} dlg;

int ui_dialog_active(void) { return dlg.type != DLG_NONE; }

static void draw_dialog(void)
{
    hits_clear(); /* only the dialog's buttons respond */
    int m = px(70), pad = px(44);
    int w = ui_W - 2 * m;
    text_layout_t *l = text_layout(dlg.text, FS.summary + px(3), TFONT_REGULAR, w - 2 * pad, 0, TDIR_AUTO, 140);
    if (!l)
        return;
    text_layout_set_paragraph_gap(l, px(10));
    int th = text_layout_height(l, 0, text_layout_lines(l));
    int bh = px(96);
    int h = pad + th + pad + bh + pad;
    int y = (ui_H - h) / 2;
    gfx_fill(m - px(8), y - px(8), w + px(16), h + px(16), GFX_WHITE);
    gfx_frame(m, y, w, h, px(5), GFX_BLACK);
    text_draw(l, 0, text_layout_lines(l), m + pad, y + pad, w - 2 * pad, TALIGN_CENTER, GFX_BLACK);
    text_layout_free(l);
    int by = y + pad + th + pad;
    if (dlg.type == DLG_MESSAGE) {
        int bw = px(320);
        draw_button((ui_W - bw) / 2, by, bw, bh, tr(S_OK), BTN_FILLED, ACT_DIALOG_OK, 0);
    } else if (dlg.type == DLG_CHOICE3) {
        int gap = px(24), bw = (w - 2 * pad - 2 * gap) / 3;
        draw_button(m + pad, by, bw, bh, tr(S_CANCEL), BTN_OUTLINE, ACT_DIALOG_CANCEL, 0);
        draw_button(m + pad + bw + gap, by, bw, bh, dlg.alt, BTN_OUTLINE, ACT_DIALOG_ALT, 0);
        draw_button(m + pad + 2 * (bw + gap), by, bw, bh, dlg.yes, BTN_FILLED, ACT_DIALOG_OK, 0);
    } else {
        int gap = px(32), bw = (w - 2 * pad - gap) / 2;
        draw_button(m + pad, by, bw, bh, dlg.no ? dlg.no : tr(S_CANCEL), BTN_OUTLINE, ACT_DIALOG_CANCEL, 0);
        draw_button(m + pad + bw + gap, by, bw, bh, dlg.yes, BTN_FILLED, ACT_DIALOG_OK, 0);
    }
}

static void dlg_free(void)
{
    free(dlg.text);
    free(dlg.yes);
    free(dlg.no);
    free(dlg.alt);
    memset(&dlg, 0, sizeof(dlg));
}

void ui_message(const char *text)
{
    dlg_free();
    dlg.type = DLG_MESSAGE;
    dlg.text = xstrdup(text);
    ui_refresh_screen(0);
}

void ui_message_then(const char *text, confirm_fn fn, void *ud)
{
    ui_message(text);
    dlg.fn = fn;
    dlg.ud = ud;
}

void ui_confirm(const char *text, const char *yes_label, confirm_fn fn, void *ud)
{
    dlg_free();
    dlg.type = DLG_CONFIRM;
    dlg.text = xstrdup(text);
    dlg.yes = xstrdup(yes_label);
    dlg.fn = fn;
    dlg.ud = ud;
    ui_refresh_screen(0);
}

void ui_choice(const char *text, const char *no_label, const char *yes_label, confirm_fn fn, void *ud)
{
    ui_confirm(text, yes_label, fn, ud);
    dlg.no = xstrdup(no_label);
    ui_refresh_screen(0);
}

void ui_choice3(const char *text, const char *alt_label, const char *yes_label, confirm_fn fn, void *ud)
{
    ui_confirm(text, yes_label, fn, ud);
    dlg.type = DLG_CHOICE3;
    dlg.alt = xstrdup(alt_label);
    ui_refresh_screen(0);
}

/* yes: 1 for OK (2 in a three-way choice), 1 for its middle button, 0 for Cancel. */
static void dialog_close(int yes)
{
    confirm_fn fn = dlg.fn;
    void *ud = dlg.ud;
    dlg_free();
    if (fn) /* a message's callback runs whichever way it is closed */
        fn(yes, ud); /* may open another dialog or change screens */
    if (!ui_dialog_active())
        ui_refresh_screen(1);
}

void ui_progress(const char *title, const char *line, int done, int total)
{
    ui_progress_note(title, line, NULL, done, total);
}

void ui_progress_note(const char *title, const char *line, const char *note, int done, int total)
{
    ui_progress_box(title, line, note, done, total, NULL, ACT_NONE, 1);
}

/* The progress box, with a button under it when btn is not NULL (action
 * ACT_NONE draws it as plain text: nothing to tap). update: 1 shows it now
 * (partial update); 0 only draws, as part of a whole screen. */
void ui_progress_box(const char *title, const char *line, const char *note, int done, int total, const char *btn,
                     action_t action, int update)
{
    int m = px(90), pad = px(44), w = ui_W - 2 * m;
    int bth = px(84), btgap = px(36);
    text_layout_t *nl = NULL;
    int h = px(330);
    if (note && *note) {
        nl = text_layout(note, FS.summary, TFONT_BOLD, w - 2 * pad, 6, TDIR_AUTO, 110);
        if (nl) /* title, line and bar as below, then the note */
            h = pad + text_line_height(FS.button + px(4)) + px(16) + text_line_height(FS.summary) + px(28) + px(34) +
                px(32) + text_layout_height(nl, 0, text_layout_lines(nl)) + pad;
    }
    if (btn)
        h += btgap + bth;
    int y = (ui_H - h) / 2;
    gfx_fill(m - px(8), y - px(8), w + px(16), h + px(16), GFX_WHITE);
    gfx_frame(m, y, w, h, px(5), GFX_BLACK);
    int ty = y + pad;
    text_draw_simple(title, FS.button + px(4), TFONT_BOLD, m + pad, ty, w - 2 * pad, 1, TALIGN_CENTER, GFX_BLACK);
    ty += text_line_height(FS.button + px(4)) + px(16);
    text_draw_simple(line ? line : "", FS.summary, TFONT_REGULAR, m + pad, ty, w - 2 * pad, 1, TALIGN_CENTER,
                     GFX_DARK);
    ty += text_line_height(FS.summary) + px(28);
    /* Progress bar, filling in the reading direction. */
    int bx = m + pad, bw = w - 2 * pad, bh = px(34);
    gfx_frame(bx, ty, bw, bh, px(3), GFX_BLACK);
    if (total > 0) {
        int fw = (bw - px(12)) * (done > total ? total : done) / total;
        gfx_fill(i18n_rtl() ? bx + bw - px(6) - fw : bx + px(6), ty + px(6), fw, bh - px(12), GFX_BLACK);
    }
    if (nl) {
        text_draw(nl, 0, text_layout_lines(nl), m + pad, ty + bh + px(32), w - 2 * pad, TALIGN_CENTER, GFX_BLACK);
        text_layout_free(nl);
    }
    if (btn) {
        int btw = px(360);
        draw_button((ui_W - btw) / 2, y + h - pad - bth, btw, bth, btn,
                    action == ACT_NONE ? BTN_PLAIN : BTN_OUTLINE, action, 0);
    }
    if (update)
        gfx_update(m - px(8), y - px(8), w + px(16), h + px(16), 0);
}

/* ------------------------------------------------------------ navigation */

static const screen_t *screens[SCR_COUNT] = {&screen_list, &screen_article, &screen_sources, &screen_settings,
                                             &screen_edit, &screen_add_sources,  &screen_files, &screen_fonts,
                                             &screen_font_help, &screen_search, &screen_share, &screen_export,
                                             &screen_report, &screen_keywords, &screen_headlines, &screen_section,
                                             &screen_display, &screen_reading, &screen_stats, &screen_qr,
                                             &screen_note, &screen_notes, &screen_notes_export,
                                             &screen_tags, &screen_tag_articles, &screen_tag_edit, &screen_tag_pick,
                                             &screen_licenses, &screen_license, &screen_story, &screen_pdf_page,
                                             &screen_book};
static screen_id stack[16];
static int depth = 1; /* stack[0] = SCR_LIST */

screen_id ui_current(void) { return stack[depth - 1]; }

void ui_refresh_screen(int full)
{
    gfx_reset_clip();
    gfx_clear(GFX_WHITE);
    hits_clear();
    if (refresh_overlay_active())
        refresh_overlay_draw(); /* the screen below may be changing: not drawn */
    else if (guide_active())
        guide_draw();
    else if (filters_active())
        filters_draw();
    else
        screens[ui_current()]->draw();
    if (settings_update_active() && dlg.type == DLG_NONE)
        settings_update_draw(0); /* the update's progress, over the screen */
    if (dlg.type != DLG_NONE)
        draw_dialog();
    /* Dark backgrounds ghost sooner on e-ink. */
    if (!full && ++partial_count >= (ui_dark() ? PARTIALS_BEFORE_FULL / 2 : PARTIALS_BEFORE_FULL))
        full = 1;
    if (full)
        partial_count = 0;
    gfx_update_all(full);
}

/* The article saves its position before another screen covers or replaces it. */
static void leaving(void)
{
    if (ui_current() == SCR_ARTICLE)
        article_leave();
}

void ui_goto(screen_id s)
{
    leaving();
    if (depth < (int)(sizeof(stack) / sizeof(stack[0])))
        stack[depth++] = s;
    else
        stack[depth - 1] = s;
    if (screens[s]->enter)
        screens[s]->enter();
    ui_refresh_screen(1);
}

void ui_go_back_n(int n)
{
    if (n <= 0)
        return;
    if (depth - n < 1) {
        platform_exit();
        return;
    }
    leaving();
    depth -= n;
    if (screens[ui_current()]->enter)
        screens[ui_current()]->enter();
    ui_refresh_screen(1);
}

/* Back to the main list (the Menu key). Does nothing on the list itself. */
void ui_go_home(void)
{
    if (depth <= 1)
        return;
    leaving();
    depth = 1;
    if (screens[SCR_LIST]->enter)
        screens[SCR_LIST]->enter();
    ui_refresh_screen(1);
}

void ui_go_back(void)
{
    if (depth <= 1) {
        platform_exit();
        return;
    }
    depth--;
    if (screens[ui_current()]->enter)
        screens[ui_current()]->enter();
    ui_refresh_screen(1);
}

void ui_init(void)
{
    ui_W = gfx_width();
    ui_H = gfx_height();
    ui_apply_reading();
    ui_apply_theme();
    depth = 1;
    stack[0] = SCR_LIST;
    dlg_free();
    list_reset();
    if (screen_list.enter)
        screen_list.enter();
}

void ui_redraw_full(void) { ui_refresh_screen(1); }

/* ---- reading sizes and display theme */

static int pct(int base, int p) { return (base * p + 50) / 100; }

void ui_apply_reading(void)
{
    const reading_prefs_t *r = prefs_reading();
    FS.header = pct(px(46), r->ui);
    FS.title_list = pct(px(33), r->list_title);
    FS.meta = pct(px(24), r->meta);
    FS.summary = pct(px(27), r->summary);
    FS.button = pct(px(29), r->ui);
    FS.body = pct(px(36), r->body);
    FS.article_title = pct(px(48), r->title);
    FS.small = pct(px(23), r->ui);
    FS.label = pct(px(26), r->ui);
    FS.field = pct(px(31), r->ui);
}

static int theme_bg = 255, theme_fg = 0;

int ui_dark(void) { return theme_bg < theme_fg; }

void ui_theme_colors(int *bg, int *fg)
{
    switch (prefs_theme_mode()) {
    case THEME_DARK:
        *bg = 0, *fg = 255;
        break;
    case THEME_CUSTOM:
        *bg = prefs_custom_bg(), *fg = prefs_custom_fg();
        break;
    case THEME_DEVICE: /* light when the reader has no dark mode */
        *bg = platform_device_dark() ? 0 : 255;
        *fg = 255 - *bg;
        break;
    default:
        *bg = 255, *fg = 0;
    }
}

void ui_apply_theme(void)
{
    ui_theme_colors(&theme_bg, &theme_fg);
    int contrast = prefs_reading()->bold; /* High contrast */
    uint8_t map[256], pic[256];
    for (int v = 0; v < 256; v++) {
        int c = v;
        if (contrast) /* gray text and anti-aliasing pushed toward black */
            c = v < 0x70 ? 0 : (v - 0x70) * 255 / (255 - 0x70);
        map[v] = (uint8_t)(theme_fg + (theme_bg - theme_fg) * c / 255);
        pic[v] = (uint8_t)(ui_dark() && prefs_invert_pictures() ? 255 - v : v);
    }
    gfx_set_palette(map, pic);
}

void ui_open_article(int index)
{
    article_set_index(index);
    ui_goto(SCR_ARTICLE);
}

void ui_open_screen(int screen)
{
    if (screen == SCR_LIST) {
        depth = 1;
        if (screen_list.enter)
            screen_list.enter();
        ui_refresh_screen(1);
    } else if (screen > 0 && screen < SCR_COUNT) {
        ui_goto((screen_id)screen);
    }
}

/* ------------------------------------------------------------ input */

static void dispatch(action_t a, int param)
{
    const screen_t *s = screens[ui_current()];
    if (guide_active() && !ui_dialog_active()) {
        guide_action(a);
        return;
    }
    int dialog_button = a == ACT_DIALOG_OK || a == ACT_DIALOG_CANCEL || a == ACT_DIALOG_ALT;
    if (refresh_overlay_active() && !dialog_button) {
        refresh_overlay_action(a);
        return;
    }
    if (filters_active() && !dialog_button) {
        filters_action(a, param);
        return;
    }
    switch (a) {
    case ACT_DIALOG_OK:
        dialog_close(dlg.type == DLG_CHOICE3 ? 2 : 1);
        break;
    case ACT_DIALOG_ALT:
        dialog_close(1);
        break;
    case ACT_DIALOG_CANCEL:
        dialog_close(0);
        break;
    case ACT_BACK:
        if (ui_current() == SCR_SOURCES && sources_deleting())
            sources_delete_cancel(); /* the header Back leaves delete mode first */
        else if (ui_current() == SCR_HEADLINES)
            headlines_back();
        else if (ui_current() == SCR_NOTES)
            notes_back();
        else if (ui_current() == SCR_ARTICLE && article_back())
            ;
        else
            ui_go_back();
        break;
    case ACT_PAGE_PREV:
        if (s->page)
            s->page(-1);
        break;
    case ACT_PAGE_NEXT:
        if (s->page)
            s->page(1);
        break;
    default:
        if (s->action)
            s->action(a, param);
    }
}

void ui_tap(int x, int y)
{
    int updating = settings_update_active() && !ui_dialog_active();
    for (int i = nhits - 1; i >= 0; i--) {
        const hit_t *h = &hits[i];
        if (updating && h->action != ACT_UPDATE_CANCEL)
            continue; /* the screen below can't be used while updating */
        if (x >= h->x && x < h->x + h->w && y >= h->y && y < h->y + h->h) {
            if (h->action == ACT_UPDATE_CANCEL) {
                settings_update_cancel();
                return;
            }
            dispatch(h->action, h->param);
            return;
        }
    }
}

int ui_hold(int x, int y)
{
    if (ui_dialog_active() || guide_active() || filters_active() || refresh_overlay_active() ||
        settings_update_active())
        return 0;
    if (ui_current() == SCR_ARTICLE)
        return article_hold(x, y);
    return 0;
}

void ui_drag(int x, int y)
{
    if (ui_current() == SCR_ARTICLE)
        article_drag(x, y);
}

void ui_release(int x, int y)
{
    if (ui_current() == SCR_ARTICLE)
        article_release(x, y);
}

/* Draws the screen again but shows only rows [y0, y1): fast (black and
 * white, while a finger moves) or a normal partial update. */
void ui_refresh_band(int y0, int y1, int fast)
{
    gfx_reset_clip();
    gfx_clear(GFX_WHITE);
    hits_clear();
    screens[ui_current()]->draw();
    if (dlg.type != DLG_NONE)
        draw_dialog();
    if (y0 < 0)
        y0 = 0;
    if (y1 > ui_H)
        y1 = ui_H;
    if (y1 <= y0)
        return;
    if (fast)
        gfx_update_fast(0, y0, ui_W, y1 - y0);
    else
        gfx_update(0, y0, ui_W, y1 - y0, 0);
}

void ui_swipe(int dir)
{
    if (ui_dialog_active() || settings_update_active())
        return;
    if (guide_active()) {
        guide_key(i18n_rtl() ? dir > 0 : dir < 0, 0);
        return;
    }
    /* Pages move with the finger: in LTR a leftward swipe shows the next page. */
    int next = i18n_rtl() ? dir > 0 : dir < 0;
    dispatch(next ? ACT_PAGE_NEXT : ACT_PAGE_PREV, 0);
}

void ui_key(ui_key_t key)
{
    if (ui_dialog_active()) {
        if (key == UIK_BACK || key == UIK_MENU)
            dialog_close(0);
        else if (dlg.type == DLG_MESSAGE)
            dialog_close(1);
        return;
    }
    if (settings_update_active()) {
        if (key == UIK_BACK || key == UIK_MENU)
            settings_update_cancel(); /* the keys do what Cancel does */
        return;
    }
    if (ui_current() == SCR_REPORT && (key == UIK_BACK || key == UIK_MENU)) {
        platform_exit(); /* the report screen is all this run shows */
        return;
    }
    if (guide_active()) {
        int fwd = i18n_rtl() ? key == UIK_PREV : key == UIK_NEXT;
        guide_key(fwd, key == UIK_BACK || key == UIK_MENU);
        return;
    }
    if (refresh_overlay_active() && (key == UIK_BACK || key == UIK_MENU)) {
        refresh_overlay_back();
        return;
    }
    if (filters_active() && (key == UIK_BACK || key == UIK_MENU)) {
        filters_close(); /* drops the choices not applied */
        return;
    }
    if (ui_current() == SCR_SOURCES && sources_deleting() && (key == UIK_BACK || key == UIK_MENU)) {
        sources_delete_cancel(); /* leaves delete mode, stays on the page */
        return;
    }
    if (ui_current() == SCR_HEADLINES && (key == UIK_BACK || key == UIK_MENU)) {
        headlines_back(); /* asks first when some are ticked */
        return;
    }
    if (ui_current() == SCR_NOTES && key == UIK_BACK) {
        notes_back(); /* closes the filters or select mode first */
        return;
    }
    if (ui_current() == SCR_ARTICLE && key == UIK_BACK && article_back())
        return; /* a selection was cancelled */
    if (ui_current() == SCR_LIST && list_selecting() && (key == UIK_BACK || key == UIK_MENU)) {
        list_select_cancel(); /* leaves select mode, never the app */
        return;
    }
    switch (key) {
    case UIK_NEXT: /* right-hand button: forward in LTR, backward in RTL */
        dispatch(i18n_rtl() ? ACT_PAGE_PREV : ACT_PAGE_NEXT, 0);
        break;
    case UIK_PREV:
        dispatch(i18n_rtl() ? ACT_PAGE_NEXT : ACT_PAGE_PREV, 0);
        break;
    case UIK_BACK:
        ui_go_back();
        break;
    case UIK_MENU:
        ui_go_home();
        break;
    }
}

/* ------------------------------------------------------------ shared actions */

void ui_do_refresh(void)
{
    if (store_source_count() == 0) {
        ui_message(tr(S_EMPTY_LIST));
        return;
    }
    if (store_enabled_source_count() == 0) {
        ui_message(tr(S_ALL_DISABLED));
        return;
    }
    if (refresh_overlay_active())
        return;
    /* Without Wi-Fi, one clear message instead of every source failing. */
    ui_progress(tr(S_REFRESHING), tr(S_CONNECTING), 0, 0);
    if (platform_connect()) {
        ui_message(tr(S_NO_CONNECTION));
        return;
    }
    refresh_overlay_start();
}

/* Saves every source to Al-Saheefa-sources-<date>.json or .opml in the main
 * folder (-2, -3… when the day already has one), and says where. */
static void export_sources(sources_format_t format)
{
    const char *ext = format == SOURCES_OPML ? "opml" : "json";
    char date[16], path[1024];
    time_t now = time(NULL);
    struct tm tmv;
    localtime_r(&now, &tmv);
    strftime(date, sizeof(date), "%Y-%m-%d", &tmv);
    snprintf(path, sizeof(path), "%s/Al-Saheefa-sources-%s.%s", platform_storage_root(), date, ext);
    for (int k = 2; file_exists(path) && k < 100; k++)
        snprintf(path, sizeof(path), "%s/Al-Saheefa-sources-%s-%d.%s", platform_storage_root(), date, k, ext);
    char msg[1200];
    if (store_export_sources(path, format) == 0)
        snprintf(msg, sizeof(msg), tr(S_EXPORTED), store_source_count(), path);
    else
        snprintf(msg, sizeof(msg), "%s", tr(S_EXPORT_FAILED));
    ui_message(msg);
}

/* 2: JSON, 1: OPML, 0: Cancel. */
static void on_export_format(int answer, void *ud)
{
    (void)ud;
    if (answer)
        export_sources(answer == 2 ? SOURCES_JSON : SOURCES_OPML);
}

void ui_do_export(void) { ui_choice3(tr(S_EXPORT_FORMAT_Q), tr(S_FMT_OPML), tr(S_FMT_JSON), on_export_format, NULL); }
