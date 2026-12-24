/* Font list (each font shown in itself) and the "How to add a font" page. */
#include "fonts.h"
#include "icons.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>

static int page, per_page = 1;
static int for_pdf; /* choosing the font of PDF files, not the app's */

void fonts_open(int pdf)
{
    for_pdf = pdf;
    ui_goto(SCR_FONTS);
}

static int current(void) { return fonts_find(for_pdf ? store_pdf_font_regular() : store_font_regular()); }

static int pages(void) { return fonts_count() ? (fonts_count() + per_page - 1) / per_page : 1; }

static void layout(int *list_y, int *row_h, int *pager_y, int *pager_h, int *bar_y, int *bar_h)
{
    *bar_h = px(124);
    *bar_y = ui_H - *bar_h;
    *pager_h = px(84);
    *pager_y = *bar_y - *pager_h;
    *list_y = px(116);
    per_page = (*pager_y - *list_y) / px(200);
    if (per_page < 1)
        per_page = 1;
    *row_h = (*pager_y - *list_y) / per_page;
}

static void show_current_page(void)
{
    int a, b, c, d, e, f;
    layout(&a, &b, &c, &d, &e, &f);
    int cur = current();
    page = cur > 0 ? cur / per_page : 0;
}

/* Rescans the font folders and applies the (maybe new) automatic pick. */
static void rescan(void)
{
    fonts_scan();
    if (fonts_apply() == 0)
        text_set_font(store_font_regular(), store_font_bold());
}

static void enter(void)
{
    rescan(); /* fonts copied while the app was closed show up at once */
    show_current_page();
}

static const char *origin_label(font_origin_t o)
{
    return tr(o == FONT_AUTO      ? S_ORIGIN_AUTO
              : o == FONT_ADDED   ? S_ORIGIN_ADDED
              : o == FONT_BUNDLED ? S_ORIGIN_BUNDLED
                                  : S_ORIGIN_DEVICE);
}

static void draw_row(int i, int y, int h)
{
    const font_family_t *f = fonts_get(i);
    const int m = px(40), mark = px(56), gap = px(28);
    int tx = m + mark + gap, tw = ui_W - m - tx;
    if (i == current())
        icon_draw(ICON_CHECK, mx(m, mark), y + (h - mark) / 2, mark, GFX_BLACK);

    /* Name and sample in the font itself; characters it lacks fall back. */
    int ok = text_preview_begin(f->origin == FONT_AUTO ? NULL : f->regular) == 0;
    int cy = y + px(24);
    char name[160];
    if (f->origin == FONT_AUTO)
        snprintf(name, sizeof(name), tr(S_FONT_AUTO), f->family);
    else
        snprintf(name, sizeof(name), "%s", f->family);
    cy += text_draw_simple(name, FS.title_list + px(4), TFONT_REGULAR, mx(tx, tw), cy, tw, 1, align_start(),
                           GFX_BLACK);
    cy += px(4);
    if (ok)
        cy += text_draw_simple(tr(S_FONT_SAMPLE), FS.summary + px(2), TFONT_REGULAR, mx(tx, tw), cy, tw, 1,
                               align_start(), GFX_BLACK);
    if (ok)
        text_preview_end();
    cy += px(6);
    text_draw_simple(ok ? origin_label(f->origin) : tr(S_FONT_NOT_LOADED), FS.small, TFONT_REGULAR, mx(tx, tw), cy,
                     tw, 1, align_start(), GFX_DARK);
    hit_add(0, y, ui_W, h, ACT_PICK_FONT, i);
}

static void draw_bar(int y, int h)
{
    gfx_hline(0, y, ui_W, px(4), GFX_BLACK);
    int half = ui_W / 2;
    draw_button(0, y + px(4), half, h - px(4), tr(S_RESCAN_FONTS), BTN_PLAIN, ACT_RESCAN_FONTS, 0);
    draw_button(half, y + px(4), ui_W - half, h - px(4), tr(S_HOW_ADD_FONT), BTN_PLAIN, ACT_FONT_HELP, 0);
    gfx_vline(half, y + px(26), h - px(52), px(2), GFX_GRAY);
}

static void draw(void)
{
    int list_y, row_h, pager_y, pager_h, bar_y, bar_h;
    layout(&list_y, &row_h, &pager_y, &pager_h, &bar_y, &bar_h);
    if (page >= pages())
        page = pages() - 1;
    char count[64];
    snprintf(count, sizeof(count), tr(S_FONTS_FOUND), fonts_count() > 0 ? fonts_count() - 1 : 0); /* not Automatic */
    draw_header(tr(for_pdf ? S_PDF_FONT_TITLE : S_FONT), 1, count);
    const int m = px(40);
    for (int k = 0; k < per_page; k++) {
        int i = page * per_page + k;
        if (i >= fonts_count())
            break;
        int y = list_y + k * row_h;
        draw_row(i, y, row_h);
        if (k < per_page - 1 && i + 1 < fonts_count())
            gfx_hline(m, y + row_h - 1, ui_W - 2 * m, px(2), GFX_LIGHT);
    }
    gfx_hline(m, pager_y, ui_W - 2 * m, px(2), GFX_GRAY);
    draw_pager(pager_y + px(2), pager_h - px(2), page, pages());
    draw_bar(bar_y, bar_h);
}

static void pick(int i)
{
    const font_family_t *f = fonts_get(i);
    if (f && for_pdf) {
        /* Only remembered: the PDF export loads it, or falls back. */
        if (f->origin == FONT_AUTO)
            store_set_pdf_font(NULL, NULL, NULL);
        else
            store_set_pdf_font(f->family, f->regular, f->bold);
        store_save_settings();
        ui_go_back();
        return;
    }
    if (!f || i == current())
        return;
    if (f->origin == FONT_AUTO) {
        text_set_font(NULL, NULL);
        store_set_font(NULL, NULL, NULL);
    } else if (text_set_font(f->regular, f->bold) == 0) {
        store_set_font(f->family, f->regular, f->bold);
    } else {
        /* text_set_font fell back to Automatic: restore the saved one. */
        text_set_font(store_font_regular(), store_font_bold());
        ui_message(tr(S_FONT_NOT_LOADED));
        return;
    }
    store_save_settings();
    ui_refresh_screen(1); /* every screen now uses the new font */
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_PICK_FONT:
        pick(param);
        break;
    case ACT_RESCAN_FONTS:
        rescan();
        ui_refresh_screen(1);
        break;
    case ACT_FONT_HELP:
        ui_goto(SCR_FONT_HELP);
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

const screen_t screen_fonts = {enter, draw, action, page_turn};

/* ------------------------------------------------------------ help page */

static int draw_para(const char *text, int y)
{
    const int m = px(56), w = ui_W - 2 * m;
    text_layout_t *l = text_layout(text, FS.summary + px(2), TFONT_REGULAR, w, 0, i18n_rtl() ? TDIR_RTL : TDIR_LTR, 135);
    if (!l)
        return y;
    int h = text_layout_height(l, 0, text_layout_lines(l));
    text_draw(l, 0, text_layout_lines(l), m, y, w, align_start(), GFX_BLACK);
    text_layout_free(l);
    return y + h;
}

static void help_draw(void)
{
    draw_header(tr(S_HOW_ADD_FONT), 1, NULL);
    const int m = px(56), w = ui_W - 2 * m, gap = px(34);
    int y = px(116) + px(44);
    y = draw_para(tr(S_FONT_STEP1), y) + gap;
    y = draw_para(tr(S_FONT_STEP2), y) + gap;
    y = draw_para(tr(S_FONT_STEP3), y) + px(18);

    /* The exact folder, always left to right, in a box. */
    const char *dir = fonts_user_dir() ? fonts_user_dir() : "/mnt/ext1/system/fonts";
    int lh = text_line_height(FS.field), bh = lh + px(40);
    gfx_frame(m, y, w, bh, px(4), GFX_BLACK);
    text_draw_dir(dir, FS.field, TFONT_BOLD, m + px(24), y + (bh - lh) / 2, w - px(48), 1, TALIGN_CENTER, GFX_BLACK,
                  TDIR_LTR);
    y += bh + px(14);
    y = draw_para(tr(S_FONT_STEP3_PC), y) + gap;
    draw_para(tr(S_FONT_STEP4), y);
}

const screen_t screen_font_help = {NULL, help_draw, NULL, NULL};
