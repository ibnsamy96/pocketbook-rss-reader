/* Form screens: source details (add / view / edit / delete) and Import
 * (sync with a sources file link, or add once from a file on the reader). */
#include "platform.h"
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIELD_MAX 1024

static char ed_name[FIELD_MAX], ed_url[FIELD_MAX];
static int ed_index = -1; /* -1: new source */
static char imp_url[FIELD_MAX];

/* Draws a labelled input field; tapping it opens the keyboard. URL fields
 * grow to show up to three lines, so the whole link is visible. */
static int draw_field(int y, const char *label, const char *value, int is_url, int field_id)
{
    const int m = px(48), w = ui_W - 2 * m, pad = px(24);
    text_draw_simple(label, FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_DARK);
    y += text_line_height(FS.label) + px(14);
    int lh = text_line_height(FS.field), lines = 1;
    if (is_url && value && *value) {
        text_layout_t *l = text_layout(value, FS.field, TFONT_REGULAR, w - 2 * pad, 3, TDIR_LTR, 100);
        if (l) {
            lines = text_layout_lines(l);
            text_layout_free(l);
        }
        if (lines < 1)
            lines = 1;
    }
    int fh = px(110) - lh + lines * lh, fx = mx(m, w);
    gfx_frame(fx, y, w, fh, px(3), GFX_BLACK);
    int ty = y + (fh - lines * lh) / 2;
    if (value && *value) {
        if (is_url)
            text_draw_dir(value, FS.field, TFONT_REGULAR, fx + pad, ty, w - 2 * pad, 3, TALIGN_LEFT, GFX_BLACK, TDIR_LTR);
        else /* names follow their own direction, aligned to the interface's start */
            text_draw_simple(value, FS.field, TFONT_REGULAR, fx + pad, ty, w - 2 * pad, 1, align_start(), GFX_BLACK);
    } else {
        text_draw_simple(tr(S_TAP_TO_EDIT), FS.field, TFONT_REGULAR, fx + pad, ty, w - 2 * pad, 1, align_start(),
                         GFX_GRAY);
    }
    hit_add(fx, y, w, fh, ACT_EDIT_FIELD, field_id);
    return y + fh;
}

/* Two buttons at the bottom: secondary on the start side, primary on the end. */
static void draw_form_buttons(const char *left_label, action_t left_act, const char *ok_label)
{
    const int m = px(48), gap = px(32), bh = px(110);
    int w = (ui_W - 2 * m - gap) / 2, y = ui_H - px(70) - bh;
    draw_button(m, y, w, bh, left_label, BTN_OUTLINE, left_act, 0);
    draw_button(m + w + gap, y, w, bh, ok_label, BTN_FILLED, ACT_FORM_OK, 0);
}

static void on_input(const char *text, void *ud)
{
    char *dst = ud;
    if (text) {
        strncpy(dst, text, FIELD_MAX - 1);
        dst[FIELD_MAX - 1] = 0;
        str_trim(dst);
    }
    ui_refresh_screen(1);
}

static int draw_paragraph(const char *text, int y, int size, uint8_t color)
{
    const int m = px(48), w = ui_W - 2 * m;
    text_layout_t *l = text_layout(text, size, TFONT_REGULAR, w, 0, TDIR_AUTO, 130);
    if (!l)
        return y;
    y = text_draw(l, 0, text_layout_lines(l), mx(m, w), y, w, align_start(), color);
    text_layout_free(l);
    return y;
}

/* ------------------------------------------------------------ source details */

void source_edit_open(int index)
{
    const source_t *s = index >= 0 ? store_source(index) : NULL;
    ed_index = s ? index : -1;
    snprintf(ed_name, sizeof(ed_name), "%s", s ? s->name : "");
    snprintf(ed_url, sizeof(ed_url), "%s", s ? s->url : "");
    ui_goto(SCR_EDIT);
}

static void ed_draw(void)
{
    draw_header(tr(ed_index >= 0 ? S_SOURCE_DETAILS : S_ADD_SOURCE), 1, NULL);
    int y = px(116) + px(50);
    y = draw_field(y, tr(S_SOURCE_NAME), ed_name, 0, 0) + px(44);
    y = draw_field(y, tr(S_FEED_URL), ed_url, 1, 1) + px(50);

    const source_t *s = store_source(ed_index);
    if (s) {
        /* Details of the saved source. */
        char line[256], date[64];
        int64_t newest = 0;
        int n = store_source_articles(s->url, &newest);
        y = draw_paragraph(s->imported ? tr(S_IMPORTED_TAG) : tr(S_TYPE_MANUAL), y, FS.summary, GFX_DARK) + px(10);
        snprintf(line, sizeof(line), tr(S_SAVED_ARTICLES), n);
        y = draw_paragraph(line, y, FS.summary, GFX_DARK) + px(10);
        if (newest) {
            format_date(newest, date, sizeof(date));
            snprintf(line, sizeof(line), tr(S_LATEST), date);
            y = draw_paragraph(line, y, FS.summary, GFX_DARK) + px(10);
        }
        if (s->imported)
            draw_paragraph(tr(S_DETACH_NOTE), y + px(20), FS.small, GFX_DARK);
        draw_form_buttons(tr(S_DELETE), ACT_DELETE_SOURCE, tr(S_SAVE));
    } else {
        draw_form_buttons(tr(S_CANCEL), ACT_BACK, tr(S_ADD));
    }
}

static void on_delete(int yes, void *ud)
{
    (void)ud;
    if (!yes || !store_source(ed_index))
        return;
    store_remove_source(ed_index);
    store_save_sources();
    store_save_settings();
    store_prune(STORE_MAX_PER_SOURCE);
    store_save_index();
    list_reset();
    ed_index = -1;
    ui_go_back();
}

static void ed_save(void)
{
    if (!url_is_valid(ed_url)) {
        ui_message(tr(S_INVALID_URL));
        return;
    }
    const source_t *s = store_source(ed_index);
    if (s && strcmp(s->name, ed_name) == 0 && strcmp(s->url, ed_url) == 0) {
        ui_go_back(); /* nothing changed */
        return;
    }
    src_result r = s ? store_update_source(ed_index, ed_name, ed_url) : store_add_source(ed_name, ed_url, 0);
    if (r == SRC_DUPLICATE) {
        ui_message(tr(S_SOURCE_EXISTS));
    } else if (r == SRC_INVALID) {
        ui_message(tr(S_INVALID_URL));
    } else {
        store_save_sources();
        store_save_settings();
        store_save_index();
        list_reset();
        ui_go_back();
        ui_message(tr(s ? S_SOURCE_SAVED : S_SOURCE_ADDED));
    }
}

static void ed_action(action_t a, int param)
{
    if (a == ACT_EDIT_FIELD) {
        if (param == 0)
            platform_text_input(tr(S_SOURCE_NAME), ed_name, FIELD_MAX - 1, 0, on_input, ed_name);
        else
            platform_text_input(tr(S_FEED_URL), ed_url[0] ? ed_url : "https://", FIELD_MAX - 1, 1, on_input, ed_url);
    } else if (a == ACT_FORM_OK) {
        ed_save();
    } else if (a == ACT_DELETE_SOURCE) {
        const source_t *s = store_source(ed_index);
        if (s) {
            char msg[512];
            snprintf(msg, sizeof(msg), "%s\n%s", tr(S_DELETE_SOURCE_Q), s->name);
            ui_confirm(msg, tr(S_DELETE), on_delete, NULL);
        }
    }
}

const screen_t screen_edit = {NULL, ed_draw, ed_action, NULL};

/* ------------------------------------------------------------ import */

static void imp_enter(void)
{
    const char *cur = store_import_url();
    snprintf(imp_url, sizeof(imp_url), "%s", cur ? cur : "");
}

static void imp_draw(void)
{
    draw_header(tr(S_IMPORT), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(44);

    /* 1. Keep in sync with a link (online or file://). */
    y += text_draw_simple(tr(S_SYNC_TITLE), FS.title_list, TFONT_BOLD, mx(m, w), y, w, 2, align_start(), GFX_BLACK);
    y = draw_paragraph(tr(S_IMPORT_HINT), y + px(12), FS.small + px(1), GFX_DARK) + px(30);
    y = draw_field(y, tr(S_LINK), imp_url, 1, 0) + px(24);
    int bw = px(300), bh = px(96);
    draw_button(m + w - bw, y, bw, bh, tr(S_IMPORT), BTN_FILLED, ACT_IMPORT_URL, 0);
    y += bh + px(46);

    gfx_hline(m, y, w, px(2), GFX_GRAY);
    y += px(46);

    /* 2. Add once from a file on the reader. */
    y += text_draw_simple(tr(S_FROM_FILE_TITLE), FS.title_list, TFONT_BOLD, mx(m, w), y, w, 2, align_start(),
                          GFX_BLACK);
    y = draw_paragraph(tr(S_FROM_FILE_HINT), y + px(12), FS.small + px(1), GFX_DARK) + px(30);
    draw_button(m + w - bw, y, bw, bh, tr(S_CHOOSE_FILE), BTN_OUTLINE, ACT_CHOOSE_FILE, 0);
}

static void imp_action(action_t a, int param)
{
    (void)param;
    if (a == ACT_EDIT_FIELD)
        platform_text_input(tr(S_JSON_URL), imp_url[0] ? imp_url : "https://", FIELD_MAX - 1, 1, on_input, imp_url);
    else if (a == ACT_IMPORT_URL)
        ui_do_import(imp_url);
    else if (a == ACT_CHOOSE_FILE)
        ui_goto(SCR_FILES);
}

const screen_t screen_import = {imp_enter, imp_draw, imp_action, NULL};
