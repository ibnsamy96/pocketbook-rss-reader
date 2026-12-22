/* Settings: interface language, font, sources file, sources list. */
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>

static void draw_label(const char *text, int y)
{
    const int m = px(48);
    text_draw_simple(text, FS.label, TFONT_BOLD, mx(m, ui_W - 2 * m), y, ui_W - 2 * m, 1, align_start(), GFX_DARK);
}

static void draw(void)
{
    draw_header(tr(S_SETTINGS), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(50);

    /* Language: a two-option segmented control. */
    draw_label(tr(S_LANGUAGE), y);
    y += text_line_height(FS.label) + px(18);
    int bh = px(104), half = w / 2;
    lang_t cur = i18n_lang();
    draw_button(m, y, half, bh, tr(S_LANG_NAME_EN), cur == LANG_EN ? BTN_FILLED : BTN_OUTLINE, ACT_LANG, LANG_EN);
    draw_button(m + half - px(3), y, w - half + px(3), bh, tr(S_LANG_NAME_AR), cur == LANG_AR ? BTN_FILLED : BTN_OUTLINE,
                ACT_LANG, LANG_AR);
    y += bh + px(70);

    /* Font: the current family, drawn in itself. */
    draw_label(tr(S_FONT), y);
    y += text_line_height(FS.label) + px(18);
    {
        const char *fam = store_font_regular() ? store_font_family() : text_default_family();
        int fx = mx(m, w);
        gfx_frame(fx, y, w, bh, px(3), GFX_BLACK);
        int lh2 = text_line_height(FS.button);
        const char *chev = i18n_rtl() ? "\xE2\x80\xB9" : "\xE2\x80\xBA";
        int cw = px(60);
        text_draw_simple(chev, FS.header, TFONT_BOLD, mx(m + w - cw - px(16), cw),
                         y + (bh - text_line_height(FS.header)) / 2, cw, 1, TALIGN_CENTER, GFX_BLACK);
        text_draw_simple(fam, FS.button, TFONT_REGULAR, mx(m + px(24), w - cw - px(64)), y + (bh - lh2) / 2,
                         w - cw - px(64), 1, align_start(), GFX_BLACK);
        hit_add(fx, y, w, bh, ACT_FONTS, 0);
        y += bh + px(70);
    }

    /* Sources list. */
    char buf[64];
    snprintf(buf, sizeof(buf), tr(S_SOURCES_N), store_source_count());
    draw_label(tr(S_SOURCES), y);
    y += text_line_height(FS.label) + px(18);
    char label[96];
    snprintf(label, sizeof(label), "%s   %s", buf, i18n_rtl() ? "\xE2\x80\xB9" : "\xE2\x80\xBA");
    draw_button(m, y, w, px(104), label, BTN_OUTLINE, ACT_SOURCES, 0);

    text_draw_simple(tr(S_ABOUT), FS.small, TFONT_REGULAR, 0, ui_H - px(90), ui_W, 1, TALIGN_CENTER, GFX_GRAY);
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_LANG:
        if ((lang_t)param != i18n_lang()) {
            store_set_lang((lang_t)param);
            i18n_set_lang((lang_t)param);
            store_save_settings();
            ui_refresh_screen(1); /* the whole layout mirrors at once */
        }
        break;
    case ACT_SOURCES:
        ui_goto(SCR_SOURCES);
        break;
    case ACT_FONTS:
        ui_goto(SCR_FONTS);
        break;
    default:
        break;
    }
}

const screen_t screen_settings = {NULL, draw, action, NULL};
