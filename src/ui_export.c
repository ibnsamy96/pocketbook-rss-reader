/* PDF export screen: template cards, colour themes, a preview of any page
 * beside the PDF font and the header, footer and highlights, and the Export
 * button. Choices are remembered in settings. */
#include "export.h"
#include "fonts.h"
#include "store.h"
#include "ui_internal.h"
#include "platform.h"

#include <stdio.h>
#include <string.h>

static int index_;
static int preview_page, preview_pages; /* the page the preview shows, of how many */

void export_open(int article_index)
{
    index_ = article_index;
    preview_page = 0;
    ui_goto(SCR_EXPORT);
}

static const int tpl_names[EXP_TEMPLATE_COUNT] = {S_TPL_EREADER, S_TPL_A4, S_TPL_LARGE, S_TPL_TEXT};
static const int theme_names[THEME_COUNT] = {S_THEME_CLASSIC, S_THEME_SEPIA, S_THEME_NIGHT, S_THEME_BLUE};

static const char *font_name(void)
{
    const char *r = store_pdf_font_regular();
    if (!r || !*r) {
        static char autoname[160];
        snprintf(autoname, sizeof(autoname), tr(S_FONT_AUTO), fonts_auto_name());
        return autoname;
    }
    const char *fam = store_pdf_font_family();
    return fam && *fam ? fam : r;
}

/* A small page with lines of text (and a picture) in the shape of a template. */
static void mini_page(int tpl, int cx, int top, int box_w, int box_h)
{
    double pw, ph;
    export_page_size(tpl, &pw, &ph);
    int h = box_h, w = (int)(box_h * pw / ph);
    if (w > box_w) {
        w = box_w;
        h = (int)(box_w * ph / pw);
    }
    int x = cx - w / 2, y = top + (box_h - h) / 2;
    gfx_fill(x, y, w, h, GFX_WHITE);
    gfx_frame(x, y, w, h, px(3), GFX_BLACK);
    int m = w / 7 > px(6) ? w / 7 : px(6);
    int lx = x + m, lw = w - 2 * m, ly = y + m;
    int rtl = i18n_rtl();
    /* title */
    int tt = tpl == EXP_LARGE ? px(9) : px(7);
    gfx_fill(rtl ? lx + lw / 4 : lx, ly, lw * 3 / 4, tt, GFX_BLACK);
    ly += tt + px(8);
    if (tpl != EXP_TEXT) {
        int ih = (y + h - m - ly) * 2 / 5;
        gfx_fill(lx, ly, lw, ih, GFX_GRAY);
        ly += ih + px(8);
    }
    int lt = tpl == EXP_LARGE ? px(6) : px(3), step = tpl == EXP_LARGE ? px(14) : tpl == EXP_A4 ? px(8) : px(10);
    for (int i = 0; ly + lt <= y + h - m; i++, ly += step) {
        int len = i % 4 == 3 ? lw * 3 / 5 : lw;
        gfx_fill(rtl ? lx + lw - len : lx, ly, len, lt, GFX_DARK);
    }
}

static void swatch(int theme, int x, int y, int w, int h)
{
    gfx_fill(x, y, w, h, export_theme_gray(theme, TC_BACKGROUND));
    gfx_frame(x, y, w, h, px(2), GFX_BLACK);
    int size = h * 45 / 100;
    int th = text_line_height(size);
    text_draw_dir("Aa", size, TFONT_BOLD, x, y + (h - th) / 2 - px(6), w, 1, TALIGN_CENTER,
                  export_theme_gray(theme, TC_TEXT), TDIR_LTR);
    gfx_fill(x + w / 4, y + h - px(18), w / 2, px(6), export_theme_gray(theme, TC_ACCENT));
}

static int section_label(const char *s, int y)
{
    const int m = px(40), w = ui_W - 2 * m;
    return text_draw_simple(s, FS.label, TFONT_BOLD, m, y, w, 1, align_start(), GFX_BLACK) + px(14);
}

/* A box that opens another page: its name, what is chosen (a few lines, in
 * gray) and a chevron at the end side. */
#define TILE_TOP px(22)
#define TILE_BOTTOM px(16)
/* The height of a tile with a one-line name and one line of value. */
static int tile_height_1(void)
{
    return TILE_TOP + text_line_height(FS.button) + px(10) + text_line_height(FS.small + px(1)) + TILE_BOTTOM;
}

static void tile(int lx, int y, int w, int h, const char *name, const char *value, action_t act)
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

/* "‹  2 / 5  ›" under the preview; the arrows turn its pages, as do the page
 * keys and a swipe. */
static void preview_pager(int lx, int y, int w, int h)
{
    if (preview_pages <= 1)
        return;
    char buf[32];
    snprintf(buf, sizeof(buf), tr(S_PAGE_OF), preview_page + 1, preview_pages);
    int lh = text_line_height(FS.button);
    text_draw_dir(buf, FS.button, TFONT_REGULAR, mx(lx, w), y + (h - lh) / 2, w, 1, TALIGN_CENTER, GFX_BLACK,
                  TDIR_LTR);
    const char *prev = i18n_rtl() ? "\xE2\x80\xBA" : "\xE2\x80\xB9";
    const char *next = i18n_rtl() ? "\xE2\x80\xB9" : "\xE2\x80\xBA";
    int bw = px(120), size = FS.header, alh = text_line_height(size);
    if (preview_page > 0) {
        int x = mx(lx, bw);
        text_draw_simple(prev, size, TFONT_BOLD, x, y + (h - alh) / 2, bw, 1, TALIGN_CENTER, GFX_BLACK);
        hit_add(x, y, bw, h, ACT_PAGE_PREV, 0);
    }
    if (preview_page < preview_pages - 1) {
        int x = mx(lx + w - bw, bw);
        text_draw_simple(next, size, TFONT_BOLD, x, y + (h - alh) / 2, bw, 1, TALIGN_CENTER, GFX_BLACK);
        hit_add(x, y, bw, h, ACT_PAGE_NEXT, 0);
    }
}

/* A row of four choice cards; draws one with draw_card. */
static void card_frame(int lx, int y, int w, int h, int selected, action_t act, int param)
{
    int x = mx(lx, w);
    gfx_frame(x, y, w, h, selected ? px(6) : px(2), selected ? GFX_BLACK : GFX_GRAY);
    hit_add(x, y, w, h, act, param);
}

static void draw(void)
{
    draw_header(tr(S_EXPORT_PDF), 1, NULL);
    const article_t *a = store_article(index_);
    const int m = px(40), gap = px(16), cw = (ui_W - 2 * m - 3 * gap) / 4;
    const int bar_h = px(124), bar_y = ui_H - bar_h;
    int y = px(116) + px(26);
    if (!a) {
        draw_centered_text(tr(S_NO_TEXT), y, bar_y - y, FS.summary, GFX_DARK);
        return;
    }
    int tpl = store_pdf_template(), theme = store_pdf_theme();

    y += section_label(tr(S_PDF_TEMPLATE), y);
    int ch = px(214), lab = text_line_height(FS.small) * 2;
    for (int i = 0; i < EXP_TEMPLATE_COUNT; i++) {
        int lx = m + i * (cw + gap), x = mx(lx, cw);
        mini_page(i, x + cw / 2, y + px(14), cw - px(40), ch - lab - px(36));
        text_draw_simple(tr(tpl_names[i]), FS.small, i == tpl ? TFONT_BOLD : TFONT_REGULAR, x + px(8),
                         y + ch - lab - px(10), cw - px(16), 2, TALIGN_CENTER, GFX_BLACK);
        card_frame(lx, y, cw, ch, i == tpl, ACT_PDF_TEMPLATE, i);
    }
    y += ch + px(30);

    y += section_label(tr(S_PDF_THEME), y);
    int sh = px(170), slab = text_line_height(FS.small);
    for (int i = 0; i < THEME_COUNT; i++) {
        int lx = m + i * (cw + gap), x = mx(lx, cw);
        swatch(i, x + px(20), y + px(18), cw - px(40), sh - slab - px(48));
        text_draw_simple(tr(theme_names[i]), FS.small, i == theme ? TFONT_BOLD : TFONT_REGULAR, x + px(8),
                         y + sh - slab - px(14), cw - px(16), 1, TALIGN_CENTER, GFX_BLACK);
        card_frame(lx, y, cw, sh, i == theme, ACT_PDF_THEME, i);
    }
    y += sh + px(10);
    y += text_draw_simple(tr(S_PDF_COLORS_NOTE), FS.small, TFONT_REGULAR, m, y, ui_W - 2 * m, 2, align_start(),
                          GFX_DARK) + px(22);

    /* The preview at the start side, the two tiles at the end side. */
    y += section_label(tr(S_PDF_PREVIEW), y);
    const int col = px(28), pager_h = px(72);
    int ph = bar_y - px(20) - pager_h - y;
    /* The preview's column is as wide as the widest page shape at that
     * height, so it stays put when the template changes. */
    double ratio = 0;
    for (int i = 0; i < EXP_TEMPLATE_COUNT; i++) {
        double w, h;
        export_page_size(i, &w, &h);
        if (w / h > ratio)
            ratio = w / h;
    }
    int pw = (int)(ph * ratio) + px(8), maxw = (ui_W - 2 * m - col) / 2;
    if (pw > maxw)
        pw = maxw;
    if (pw < px(320))
        pw = px(320);
    const int tx = m + pw + col, tw = ui_W - m - tx;
    if (ph > px(120)) {
        export_opts_t o = export_saved_opts();
        int n = export_preview(index_, &o, preview_page, mx(m, pw), y, pw, ph);
        preview_pages = n > 0 ? n : 0;
        if (preview_page >= preview_pages)
            preview_page = preview_pages > 0 ? preview_pages - 1 : 0;
        preview_pager(m, y + ph + px(8), pw, pager_h);
    }
    int fh = tile_height_1(), gap_t = px(24);
    tile(tx, y, tw, fh, tr(S_PDF_FONT), font_name(), ACT_PDF_FONT);
    char sum[1200];
    pdf_page_summary(sum, sizeof(sum));
    tile(tx, y + fh + gap_t, tw, ph - fh - gap_t, tr(S_PDF_PAGE_TITLE), sum, ACT_PDF_PAGE);

    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    draw_button(m, bar_y + px(16), ui_W - 2 * m, bar_h - px(32), tr(S_EXPORT_BTN), BTN_FILLED, ACT_PDF_EXPORT, 0);
}

static char saved_path[1500];

static void open_saved(int yes, void *ud)
{
    (void)ud;
    if (yes && platform_open_file(saved_path) != 0)
        ui_message(tr(S_PDF_OPEN_FAILED));
}

static void do_export(void)
{
    ui_progress(tr(S_EXPORT_PDF), tr(S_EXPORTING), 0, 0);
    export_opts_t o = export_saved_opts();
    int rc = export_pdf(index_, &o, saved_path, sizeof(saved_path));
    if (rc < 0) {
        ui_message(tr(S_PDF_FAILED));
        return;
    }
    platform_library_scan();
    const char *name = strrchr(saved_path, '/');
    char msg[2048];
    snprintf(msg, sizeof(msg), tr(S_PDF_SAVED), name ? name + 1 : saved_path);
    size_t l = strlen(msg);
    if (rc == 1)
        l += snprintf(msg + l, sizeof(msg) - l, "\n\n%s", tr(S_PDF_FONT_FALLBACK));
    if (l < sizeof(msg))
        snprintf(msg + l, sizeof(msg) - l, "\n\n%s", tr(S_PDF_LIBRARY_NOTE));
    ui_choice(msg, tr(S_CLOSE), tr(S_PDF_OPEN), open_saved, NULL);
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_PDF_TEMPLATE:
        store_set_pdf_style(param, store_pdf_theme());
        store_save_settings();
        ui_refresh_screen(0);
        break;
    case ACT_PDF_THEME:
        store_set_pdf_style(store_pdf_template(), param);
        store_save_settings();
        ui_refresh_screen(0);
        break;
    case ACT_PDF_FONT:
        fonts_open(1);
        break;
    case ACT_PDF_PAGE:
        ui_goto(SCR_PDF_PAGE);
        break;
    case ACT_PDF_EXPORT:
        do_export();
        break;
    default:
        break;
    }
}

static void page(int delta)
{
    int p = preview_page + delta;
    if (p < 0 || p >= preview_pages)
        return;
    preview_page = p;
    ui_refresh_screen(0);
}

const screen_t screen_export = {NULL, draw, action, page};
