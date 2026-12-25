/* Export notes: file type (PDF, text, Markdown), grouping, order, what to
 * include, and for a PDF the template, colors and font of the article PDF
 * export (shared with it). The file goes next to the article PDFs. */
#include "export.h"
#include "fonts.h"
#include "notes.h"
#include "platform.h"
#include "prefs.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char (*ids)[17];
static int nids;

void notes_export_open(const char (*list)[17], int n)
{
    free(ids);
    ids = calloc((size_t)(n ? n : 1), sizeof(*ids));
    nids = 0;
    for (int i = 0; ids && i < n; i++)
        memcpy(ids[nids++], list[i], 17);
    ui_goto(SCR_NOTES_EXPORT);
}

static int label(const char *s, int y)
{
    const int m = px(40), w = ui_W - 2 * m;
    return text_draw_simple(s, FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_DARK) + px(12);
}

static int segment(int y, const str_id *names, int n, int cur, action_t act)
{
    const int m = px(40), w = ui_W - 2 * m, bh = px(84);
    int q = w / n;
    for (int k = 0; k < n; k++) {
        int lx = m + k * q - (k ? px(3) : 0), bw = (k == n - 1 ? w - k * q : q) + (k ? px(3) : 0);
        draw_button(lx, y, bw, bh, tr(names[k]), cur == k ? BTN_FILLED : BTN_OUTLINE, act, k);
    }
    return bh;
}

static const char *pdf_font_name(void)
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

static void draw(void)
{
    char cnt[48];
    snprintf(cnt, sizeof(cnt), tr(S_NX_N), nids);
    draw_header(tr(S_EXPORT_NOTES), 1, cnt);
    const notes_export_prefs_t *e = prefs_notes_export();
    const int m = px(40), w = ui_W - 2 * m;
    const int bar_h = px(124), bar_y = ui_H - bar_h;
    int y = px(116) + px(24);

    static const str_id formats[] = {S_NX_PDF, S_NX_TXT, S_NX_MD};
    static const str_id groups[] = {S_NV_BY_ARTICLE, S_NX_BY_DATE, S_NX_NONE};
    static const str_id orders[] = {S_NX_NEWEST, S_NX_OLDEST};
    y += label(tr(S_NX_FORMAT), y);
    y += segment(y, formats, 3, e->format, ACT_NX_FORMAT) + px(26);
    y += label(tr(S_NX_GROUP), y);
    y += segment(y, groups, 3, e->group, ACT_NX_GROUP) + px(26);
    y += label(tr(S_NX_ORDER), y);
    y += segment(y, orders, 2, e->newest ? 0 : 1, ACT_NX_ORDER) + px(26);

    /* What to include: two checkboxes a row. */
    y += label(tr(S_NX_INCLUDE), y);
    {
        static const int bits[4] = {NINC_QUOTES, NINC_NOTES, NINC_DATES, NINC_SOURCE};
        static const str_id names[4] = {S_NX_QUOTES, S_NOTES, S_NX_DATES, S_NX_SOURCE};
        int cw = w / 2, rh = px(80), box = px(50);
        for (int i = 0; i < 4; i++) {
            int lx = m + (i % 2) * cw, ry = y + (i / 2) * rh;
            draw_checkbox(mx(lx, box), ry + (rh - box) / 2, box, (e->include & bits[i]) != 0);
            int tw = cw - box - px(40);
            text_draw_simple(tr(names[i]), FS.button, TFONT_REGULAR, mx(lx + box + px(20), tw),
                             ry + (rh - text_line_height(FS.button)) / 2, tw, 1, align_start(), GFX_BLACK);
            hit_add(mx(lx, cw), ry, cw, rh, ACT_NX_INCLUDE, bits[i]);
        }
        y += 2 * rh + px(22);
    }

    if (e->format == NEXP_PDF) {
        /* The PDF's look: template and colors as buttons, then the font. */
        static const str_id tpls[EXP_TEMPLATE_COUNT] = {S_TPL_EREADER, S_TPL_A4, S_TPL_LARGE, S_TPL_TEXT};
        static const str_id themes[THEME_COUNT] = {S_THEME_CLASSIC, S_THEME_SEPIA, S_THEME_NIGHT, S_THEME_BLUE};
        y += label(tr(S_PDF_TEMPLATE), y);
        y += segment(y, tpls, EXP_TEMPLATE_COUNT, store_pdf_template(), ACT_NX_TEMPLATE) + px(22);
        y += label(tr(S_PDF_THEME), y);
        y += segment(y, themes, THEME_COUNT, store_pdf_theme(), ACT_NX_THEME) + px(22);
        int fh = px(92);
        gfx_frame(mx(m, w), y, w, fh, px(2), GFX_BLACK);
        int lh = text_line_height(FS.button), lw = text_width(tr(S_PDF_FONT), FS.button, TFONT_BOLD);
        text_draw_simple(tr(S_PDF_FONT), FS.button, TFONT_BOLD, mx(m + px(28), lw), y + (fh - lh) / 2, lw, 1,
                         align_start(), GFX_BLACK);
        int cs = px(26), vx = m + px(28) + lw + px(30), vw = m + w - px(28) - cs - px(18) - vx;
        text_draw_simple(pdf_font_name(), FS.button, TFONT_REGULAR, mx(vx, vw), y + (fh - lh) / 2, vw, 1,
                         align_end(), GFX_BLACK);
        draw_chevron_forward(m + w - px(28) - cs, y + (fh - cs) / 2, cs, GFX_BLACK);
        hit_add(mx(m, w), y, w, fh, ACT_NX_FONT, 0);
    } else {
        text_draw_simple(tr(S_NX_TEXT_NOTE), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 2, align_start(), GFX_DARK);
    }

    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    draw_button(m, bar_y + px(16), w, bar_h - px(32), tr(S_EXPORT_BTN), BTN_FILLED, ACT_NX_SAVE, 0);
}

static char saved_path[1500];

static void open_saved(int yes, void *ud)
{
    (void)ud;
    if (yes && platform_open_file(saved_path) != 0)
        ui_message(tr(S_PDF_OPEN_FAILED));
}

static void save(void)
{
    int *idx = malloc(sizeof(int) * (size_t)(nids ? nids : 1));
    if (!idx)
        return;
    int n = 0;
    for (int i = 0; i < nids; i++) {
        int k = notes_find(ids[i]);
        if (k >= 0)
            idx[n++] = k;
    }
    const notes_export_prefs_t *e = prefs_notes_export();
    ui_progress(tr(S_EXPORT_NOTES), tr(S_NX_SAVING), 0, 0);
    export_font_t f = {store_pdf_font_regular(), store_pdf_font_bold()};
    int rc = export_notes(idx, n, e->format, e->group, e->newest, e->include, store_pdf_template(), store_pdf_theme(),
                          f, saved_path, sizeof(saved_path));
    free(idx);
    if (rc < 0) {
        ui_message(tr(S_NX_FAILED));
        return;
    }
    platform_library_scan(); /* PDF and text files are listed in the Library */
    const char *name = strrchr(saved_path, '/');
    char msg[2048];
    snprintf(msg, sizeof(msg), tr(S_NX_SAVED), name ? name + 1 : saved_path);
    size_t l = strlen(msg);
    if (rc == 1)
        l += snprintf(msg + l, sizeof(msg) - l, "\n\n%s", tr(S_PDF_FONT_FALLBACK));
    if (e->format == NEXP_PDF) {
        if (l < sizeof(msg))
            snprintf(msg + l, sizeof(msg) - l, "\n\n%s", tr(S_PDF_LIBRARY_NOTE));
        ui_choice(msg, tr(S_CLOSE), tr(S_PDF_OPEN), open_saved, NULL);
    } else {
        ui_message(msg);
    }
}

static void action(action_t a, int param)
{
    notes_export_prefs_t e = *prefs_notes_export();
    switch (a) {
    case ACT_NX_FORMAT: e.format = param; break;
    case ACT_NX_GROUP: e.group = param; break;
    case ACT_NX_ORDER: e.newest = param == 0; break;
    case ACT_NX_INCLUDE:
        e.include ^= param;
        if (!(e.include & (NINC_QUOTES | NINC_NOTES))) /* always something to export */
            e.include |= param == NINC_QUOTES ? NINC_NOTES : NINC_QUOTES;
        break;
    case ACT_NX_TEMPLATE:
        store_set_pdf_style(param, store_pdf_theme());
        store_save_settings();
        ui_refresh_screen(0);
        return;
    case ACT_NX_THEME:
        store_set_pdf_style(store_pdf_template(), param);
        store_save_settings();
        ui_refresh_screen(0);
        return;
    case ACT_NX_FONT:
        fonts_open(1);
        return;
    case ACT_NX_SAVE:
        save();
        return;
    default:
        return;
    }
    prefs_set_notes_export(&e);
    store_save_settings();
    ui_refresh_screen(0);
}

const screen_t screen_notes_export = {NULL, draw, action, NULL};
