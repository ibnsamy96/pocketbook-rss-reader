/* Settings: interface language, font, sources, device Library, version, updates and the guide. */
#include "fonts.h"
#include "platform.h"
#include "store.h"
#include "ui_internal.h"
#include "update.h"
#include "version.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    /* Without an Arabic font its own name would be empty boxes. */
    const char *ar_name = fonts_arabic_ok() ? tr(S_LANG_NAME_AR) : "Arabic";
    draw_button(m + half - px(3), y, w - half + px(3), bh, ar_name, cur == LANG_AR ? BTN_FILLED : BTN_OUTLINE,
                ACT_LANG, LANG_AR);
    y += bh + px(56);
    if (!fonts_arabic_ok()) {
        /* Always in English: without such a font Arabic letters can't be drawn. */
        y -= px(40);
        y += text_draw_simple(tr(S_NO_ARABIC_FONT), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 3, align_start(),
                              GFX_DARK);
        y += px(40);
    }

    /* Font: the current family, drawn in itself. */
    draw_label(tr(S_FONT), y);
    y += text_line_height(FS.label) + px(18);
    {
        char autoname[160];
        snprintf(autoname, sizeof(autoname), tr(S_FONT_AUTO), fonts_auto_name());
        const char *fam = store_font_regular() ? store_font_family() : autoname;
        int fx = mx(m, w);
        gfx_frame(fx, y, w, bh, px(3), GFX_BLACK);
        int lh2 = text_line_height(FS.button);
        int cw = px(60), cs = px(30);
        draw_chevron_forward(m + w - px(16) - (cw + cs) / 2, y + (bh - cs) / 2, cs, GFX_BLACK);
        text_draw_simple(fam, FS.button, TFONT_REGULAR, mx(m + px(24), w - cw - px(64)), y + (bh - lh2) / 2,
                         w - cw - px(64), 1, align_start(), GFX_BLACK);
        hit_add(fx, y, w, bh, ACT_FONTS, 0);
        y += bh + px(56);
    }

    /* Sources list. */
    char buf[64];
    snprintf(buf, sizeof(buf), tr(S_SOURCES_N), store_source_count());
    draw_label(tr(S_SOURCES), y);
    y += text_line_height(FS.label) + px(18);
    {
        /* Manage sources and the suggested words, side by side. */
        char words[64];
        snprintf(words, sizeof(words), tr(S_SUGGEST_N), store_keyword_count());
        int gap = px(24), hw = (w - gap) / 2;
        draw_button(m, y, hw, px(104), buf, BTN_OUTLINE, ACT_SOURCES, 0);
        draw_button(m + hw + gap, y, w - hw - gap, px(104), words, BTN_OUTLINE, ACT_KEYWORDS, 0);
        y += px(104) + px(56);
    }

    /* Device Library: a checkbox row and a note. */
    draw_label(tr(S_LIBRARY), y);
    y += text_line_height(FS.label) + px(18);
    {
        int box = px(56), rh = px(80), tw = w - box - px(28);
        draw_checkbox(mx(m, box), y + (rh - box) / 2, box, store_library_visible());
        text_draw_simple(tr(S_LIBRARY_SHOW), FS.button, TFONT_REGULAR, mx(m + box + px(28), tw),
                         y + (rh - text_line_height(FS.button)) / 2, tw, 1, align_start(), GFX_BLACK);
        hit_add(0, y, ui_W, rh, ACT_LIBRARY_TOGGLE, 0);
        y += rh + px(6);
        y += text_draw_simple(tr(S_LIBRARY_NOTE), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 2, align_start(), GFX_DARK);
        y += px(56);
    }

    /* Version and updates. */
    draw_label(tr(S_UPDATES), y);
    y += text_line_height(FS.label) + px(18);
    char ver[96];
    snprintf(ver, sizeof(ver), tr(S_VERSION_N), APP_VERSION);
    text_draw_simple(ver, FS.button, TFONT_REGULAR, mx(m, w), y, w, 1, align_start(), GFX_BLACK);
    y += text_line_height(FS.button) + px(18);
    int gap = px(24), hw = (w - gap) / 2;
    draw_button(m, y, hw, px(104), tr(S_CHECK_UPDATES), BTN_OUTLINE, ACT_CHECK_UPDATES, 0);
    draw_button(m + hw + gap, y, w - hw - gap, px(104), tr(S_HOW_TO_USE), BTN_OUTLINE, ACT_HOW_TO_USE, 0);
}

/* ---- updates */

static update_info_t pending; /* the release offered in the dialog */

/* The folder holding rssreader.app: the parent of the data folder. */
static void apps_dir(char *buf, size_t n)
{
    snprintf(buf, n, "%s", store_dir());
    char *slash = strrchr(buf, '/');
    if (slash && slash != buf)
        *slash = 0;
}

static const char *failure_text(int r)
{
    switch (r) {
    case UPD_NO_SERVER: return tr(S_UPDATE_NO_SERVER);
    case UPD_WRITE_FAILED: return tr(S_UPDATE_WRITE);
    default: return tr(S_UPDATE_BAD);
    }
}

static void close_app(int yes, void *ud)
{
    (void)yes;
    (void)ud;
    platform_exit();
}

static void close_app_timer(void) { platform_exit(); }

void settings_update_installed(int result, const char *version)
{
    if (result != UPD_OK) {
        ui_message(failure_text(result));
        return;
    }
    char msg[512];
    snprintf(msg, sizeof(msg), tr(S_UPDATE_DONE), version);
    ui_message_then(msg, close_app, NULL); /* OK closes at once */
    platform_timer(8000, close_app_timer); /* otherwise it closes by itself */
}

/* Shows how far the update is. Downloads report every few KB, and each
 * e-ink redraw is slow, so the bar is redrawn only every 2%. */
void settings_update_progress(update_phase_t phase, long done, long total, int file, int files, void *ud)
{
    (void)file;
    (void)files;
    (void)ud;
    static int last_phase = -1, last_pct = -1;
    int pct = total > 0 ? (int)(done * 100 / total) : 0;
    if (pct > 100)
        pct = 100;
    if ((int)phase == last_phase && pct < 100 && pct - last_pct < 2 && pct >= last_pct)
        return;
    last_phase = (int)phase;
    last_pct = pct;
    char line[128];
    if (phase == UPD_PHASE_DOWNLOAD) {
        char a[16], b[16];
        snprintf(a, sizeof(a), "%.1f", done / 1048576.0);
        snprintf(b, sizeof(b), "%.1f", total / 1048576.0);
        snprintf(line, sizeof(line), tr(S_UPDATE_DOWNLOADING), a, b, pct);
        ui_progress_note(tr(S_UPDATING), line, tr(S_UPDATE_REOPEN), pct, 100);
    } else {
        snprintf(line, sizeof(line), tr(S_UPDATE_INSTALLING), pct);
        ui_progress_note(tr(S_UPDATING), line, tr(S_UPDATE_DONT_CLOSE), pct, 100);
    }
}

static void install(int yes, void *ud)
{
    (void)ud;
    if (!yes) {
        update_info_free(&pending);
        return;
    }
    ui_progress(tr(S_UPDATING), tr(S_CONNECTING), 0, 0);
    int r = UPD_NO_SERVER;
    if (platform_connect() == 0) {
        char dir[1024];
        apps_dir(dir, sizeof(dir));
        r = update_install(&pending, dir, settings_update_progress, NULL);
    }
    char version[32];
    snprintf(version, sizeof(version), "%s", pending.version);
    update_info_free(&pending);
    settings_update_installed(r, version);
}

void settings_update_checked(int result, const char *version, const char *notes)
{
    char msg[2048];
    switch (result) {
    case UPD_OK:
        snprintf(msg, sizeof(msg), tr(S_UPDATE_AVAILABLE), version, APP_VERSION);
        if (notes && *notes) {
            size_t k = strlen(msg);
            snprintf(msg + k, sizeof(msg) - k, "\n\n%s\n%s", tr(S_UPDATE_NOTES), notes);
        }
        ui_choice(msg, tr(S_LATER), tr(S_UPDATE_BTN), install, NULL);
        break;
    case UPD_LATEST:
        snprintf(msg, sizeof(msg), tr(S_UP_TO_DATE), APP_VERSION);
        ui_message(msg);
        break;
    default:
        ui_message(failure_text(result));
        break;
    }
}

static void check_updates(void)
{
    update_info_free(&pending);
    ui_progress(tr(S_CHECK_UPDATES), tr(S_CONNECTING), 0, 0);
    if (platform_connect()) {
        ui_message(tr(S_NO_CONNECTION));
        return;
    }
    ui_progress(tr(S_CHECK_UPDATES), tr(S_CHECKING_UPDATES), 0, 0);
    int r = update_check(NULL, &pending);
    settings_update_checked(r, pending.version, pending.notes);
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_LANG:
        if ((lang_t)param == LANG_AR && !fonts_arabic_ok()) {
            ui_message(tr(S_NO_ARABIC_FONT));
            break;
        }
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
        fonts_open(0);
        break;
    case ACT_KEYWORDS:
        ui_goto(SCR_KEYWORDS);
        break;
    case ACT_CHECK_UPDATES:
        check_updates();
        break;
    case ACT_HOW_TO_USE:
        guide_start_tour();
        ui_refresh_screen(1);
        break;
    case ACT_LIBRARY_TOGGLE:
        store_set_library_visible(!store_library_visible());
        store_save_settings();
        ui_refresh_screen(0);
        break;
    default:
        break;
    }
}

const screen_t screen_settings = {NULL, draw, action, NULL};
