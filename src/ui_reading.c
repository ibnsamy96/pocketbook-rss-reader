/* Settings > Reading: the font, the size of each kind of text, spacing,
 * margins and alignment, with a live preview at the top. Two tabs: Text
 * sizes, and Spacing and layout. */
#include "prefs.h"
#include "store.h"
#include "ui_internal.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { FMT_PCT, FMT_PLUS };

typedef struct {
    str_id label;
    size_t off; /* offset of the int in reading_prefs_t */
    int step, min, max, fmt;
} field_t;

static const field_t fields[] = {
    {S_SZ_TITLE, offsetof(reading_prefs_t, title), 10, READ_SIZE_MIN, READ_SIZE_MAX, FMT_PCT},
    {S_SZ_BODY, offsetof(reading_prefs_t, body), 5, READ_SIZE_MIN, READ_SIZE_MAX, FMT_PCT},
    {S_SZ_LIST_TITLE, offsetof(reading_prefs_t, list_title), 10, READ_SIZE_MIN, READ_SIZE_MAX, FMT_PCT},
    {S_SZ_SUMMARY, offsetof(reading_prefs_t, summary), 10, READ_SIZE_MIN, READ_SIZE_MAX, FMT_PCT},
    {S_SZ_META, offsetof(reading_prefs_t, meta), 10, READ_SIZE_MIN, READ_SIZE_MAX, FMT_PCT},
    {S_SZ_UI, offsetof(reading_prefs_t, ui), 10, READ_SIZE_MIN, 160, FMT_PCT},
    {S_SP_LINE, offsetof(reading_prefs_t, line), 10, 100, 220, FMT_PCT},
    {S_SP_PARA, offsetof(reading_prefs_t, para), 25, 0, 300, FMT_PCT},
    {S_SP_MARGIN, offsetof(reading_prefs_t, margin), 25, 50, 250, FMT_PCT},
    {S_SP_LETTER, offsetof(reading_prefs_t, letter), 1, 0, 15, FMT_PLUS},
    {S_SP_WORD, offsetof(reading_prefs_t, word), 10, 0, 100, FMT_PLUS},
};
enum { F_SIZES_END = 6, F_COUNT = (int)(sizeof(fields) / sizeof(fields[0])) };

static int tab; /* 0 sizes, 1 spacing */

static int value_of(const reading_prefs_t *r, int f) { return *(const int *)((const char *)r + fields[f].off); }

/* ---- the preview: a title, a meta line and a paragraph, as in an article */

static int draw_preview(int y, int h)
{
    const int m = px(48), w = ui_W - 2 * m;
    const reading_prefs_t *r = prefs_reading();
    gfx_fill(mx(m, w), y, w, h, GFX_WHITE);
    gfx_frame(mx(m, w), y, w, h, px(3), GFX_BLACK);
    int pad = px(30) * r->margin / 100, ix = m + pad, iw = w - 2 * pad;
    gfx_set_clip(mx(m, w) + px(3), y + px(3), w - px(6), h - px(6));
    int ty = y + px(22);
    ty += text_draw_simple(tr(S_PREVIEW_TITLE), FS.article_title, TFONT_BOLD, mx(ix, iw), ty, iw, 1, align_start(),
                           GFX_BLACK);
    ty += px(4);
    ty += text_draw_simple(tr(S_PREVIEW_META), FS.meta, TFONT_REGULAR, mx(ix, iw), ty, iw, 1, align_start(),
                           GFX_DARK);
    ty += px(16);
    text_opts_t o = {r->letter, r->word, r->align == ALIGN_JUSTIFY};
    text_layout_t *l =
        text_layout_ex(tr(S_PREVIEW_BODY), FS.body, TFONT_REGULAR, iw, 0, TDIR_AUTO, r->line, &o);
    if (l) {
        int n = 0, hh = 0;
        while (n < text_layout_lines(l) && ty + hh + text_layout_line_height(l, n) <= y + h - px(8))
            hh += text_layout_line_height(l, n++);
        text_draw(l, 0, n, mx(ix, iw), ty, iw, TALIGN_START, GFX_BLACK);
        text_layout_free(l);
    }
    gfx_reset_clip();
    return h;
}

/* ---- rows */

static void draw_row_label(const char *label, int y, int h, int w)
{
    const int m = px(48);
    int lh = text_line_height(FS.button);
    text_draw_simple(label, FS.button, TFONT_REGULAR, mx(m, w), y + (h - lh) / 2, w, 1, align_start(), GFX_BLACK);
}

/* label ............ [ - ]  120%  [ + ] */
static void draw_stepper(int y, int h, int f)
{
    const int m = px(48), w = ui_W - 2 * m, bw = px(96), vw = px(150);
    const reading_prefs_t *r = prefs_reading();
    int v = value_of(r, f);
    draw_row_label(tr(fields[f].label), y, h, w - 2 * bw - vw - px(16));
    int bh = h - px(18), by = y + px(9);
    int lx = m + w - 2 * bw - vw;
    int can_dec = v > fields[f].min, can_inc = v < fields[f].max;
    /* Minus then plus in the reading direction. */
    draw_button(lx, by, bw, bh, "\xE2\x88\x92", can_dec ? BTN_OUTLINE : BTN_PLAIN, can_dec ? ACT_READ_DEC : ACT_NONE,
                f);
    char val[24];
    if (fields[f].fmt == FMT_PLUS)
        snprintf(val, sizeof(val), v ? "+%d%%" : "0", v);
    else
        snprintf(val, sizeof(val), "%d%%", v);
    text_draw_dir(val, FS.button, TFONT_BOLD, mx(lx + bw, vw), y + (h - text_line_height(FS.button)) / 2, vw, 1,
                  TALIGN_CENTER, GFX_BLACK, TDIR_LTR);
    draw_button(lx + bw + vw, by, bw, bh, "+", can_inc ? BTN_OUTLINE : BTN_PLAIN, can_inc ? ACT_READ_INC : ACT_NONE,
                f);
    if (!can_dec)
        gfx_frame(mx(lx, bw), by, bw, bh, px(2), GFX_LIGHT);
    if (!can_inc)
        gfx_frame(mx(lx + bw + vw, bw), by, bw, bh, px(2), GFX_LIGHT);
    gfx_hline(mx(m, w), y + h - px(1), w, px(2), GFX_LIGHT);
}

static void draw_align(int y, int h)
{
    const int m = px(48), w = ui_W - 2 * m, sw = px(420);
    draw_row_label(tr(S_SP_ALIGN), y, h, w - sw - px(16));
    int a = prefs_reading()->align, bh = h - px(18), by = y + px(9), half = sw / 2;
    draw_button(m + w - sw, by, half, bh, tr(S_ALIGN_START), a == ALIGN_START ? BTN_FILLED : BTN_OUTLINE,
                ACT_READ_ALIGN, ALIGN_START);
    draw_button(m + w - half - px(3), by, half + px(3), bh, tr(S_ALIGN_JUSTIFY),
                a == ALIGN_JUSTIFY ? BTN_FILLED : BTN_OUTLINE, ACT_READ_ALIGN, ALIGN_JUSTIFY);
    gfx_hline(mx(m, w), y + h - px(1), w, px(2), GFX_LIGHT);
}

static void draw_font_row(int y, int h)
{
    const int m = px(48), w = ui_W - 2 * m, cs = px(28);
    int lw = px(260);
    draw_row_label(tr(S_FONT), y, h, lw);
    int lh = text_line_height(FS.button), fw = w - lw - px(80);
    text_draw_simple(settings_font_name(), FS.button, TFONT_BOLD, mx(m + lw, fw), y + (h - lh) / 2, fw, 1,
                     i18n_rtl() ? TALIGN_LEFT : TALIGN_RIGHT, GFX_BLACK);
    draw_chevron_forward(m + w - cs, y + (h - cs) / 2, cs, GFX_BLACK);
    gfx_hline(mx(m, w), y + h - px(1), w, px(2), GFX_LIGHT);
    hit_add(0, y, ui_W, h, ACT_FONTS, 0);
}

static void draw(void)
{
    draw_header(tr(S_READING), 1, settings_mode_name(prefs_reading_mode()));
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(24);
    y += draw_preview(y, px(330)) + px(24);

    /* Tabs. */
    int th = px(84), half = w / 2;
    draw_button(m, y, half, th, tr(S_TAB_SIZES), tab == 0 ? BTN_FILLED : BTN_OUTLINE, ACT_READ_TAB, 0);
    draw_button(m + half - px(3), y, w - half + px(3), th, tr(S_TAB_SPACING), tab == 1 ? BTN_FILLED : BTN_OUTLINE,
                ACT_READ_TAB, 1);
    y += th + px(12);

    const int rh = px(96);
    if (tab == 0) {
        draw_font_row(y, rh);
        y += rh;
        for (int f = 0; f < F_SIZES_END; f++, y += rh)
            draw_stepper(y, rh, f);
    } else {
        for (int f = F_SIZES_END; f < F_SIZES_END + 3; f++, y += rh)
            draw_stepper(y, rh, f);
        draw_align(y, rh);
        y += rh;
        for (int f = F_SIZES_END + 3; f < F_COUNT; f++, y += rh)
            draw_stepper(y, rh, f);
    }
    int bh = px(96);
    draw_button(m, ui_H - bh - px(28), w, bh, tr(S_RESET_DEFAULTS), BTN_OUTLINE, ACT_READ_RESET, 0);
}

static void changed(const reading_prefs_t *r)
{
    prefs_set_reading(r);
    ui_apply_reading();
    ui_apply_theme();
    store_save_settings();
    ui_refresh_screen(0);
}

static void reset(int yes, void *ud)
{
    (void)ud;
    if (yes)
        changed(prefs_reading_defaults());
}

static void action(action_t a, int param)
{
    reading_prefs_t r = *prefs_reading();
    switch (a) {
    case ACT_READ_DEC:
    case ACT_READ_INC: {
        if (param < 0 || param >= F_COUNT)
            break;
        int *v = (int *)((char *)&r + fields[param].off);
        int nv = *v + (a == ACT_READ_INC ? fields[param].step : -fields[param].step);
        if (nv < fields[param].min)
            nv = fields[param].min;
        if (nv > fields[param].max)
            nv = fields[param].max;
        if (nv != *v) {
            *v = nv;
            changed(&r);
        }
        break;
    }
    case ACT_READ_ALIGN:
        if (r.align != param) {
            r.align = param;
            changed(&r);
        }
        break;
    case ACT_READ_TAB:
        if (tab != param) {
            tab = param;
            ui_refresh_screen(0);
        }
        break;
    case ACT_READ_RESET:
        ui_choice(tr(S_RESET_ASK), tr(S_CANCEL), tr(S_RESET), reset, NULL);
        break;
    case ACT_FONTS:
        fonts_open(0);
        break;
    default:
        break;
    }
}

static void enter(void) {}

const screen_t screen_reading = {enter, draw, action, NULL};
