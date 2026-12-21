/* Form screens: "Add source" (name + feed URL) and "Import sources from URL". */
#include "platform.h"
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

#define FIELD_MAX 1024

static char add_name[FIELD_MAX], add_url[FIELD_MAX];
static char imp_url[FIELD_MAX];

/* Draws a labelled input field; tapping it opens the keyboard. */
static int draw_field(int y, const char *label, const char *value, int is_url, int field_id)
{
    const int m = px(48), w = ui_W - 2 * m;
    text_draw_simple(label, FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_DARK);
    y += text_line_height(FS.label) + px(14);
    int fh = px(110), fx = mx(m, w);
    gfx_frame(fx, y, w, fh, px(3), GFX_BLACK);
    int lh = text_line_height(FS.field);
    if (value && *value) {
        if (is_url)
            text_draw_dir(value, FS.field, TFONT_REGULAR, fx + px(24), y + (fh - lh) / 2, w - px(48), 1, TALIGN_LEFT,
                          GFX_BLACK, TDIR_LTR);
        else /* names follow their own direction, aligned to the interface's start */
            text_draw_simple(value, FS.field, TFONT_REGULAR, fx + px(24), y + (fh - lh) / 2, w - px(48), 1,
                             align_start(), GFX_BLACK);
    } else {
        text_draw_simple(tr(S_TAP_TO_EDIT), FS.field, TFONT_REGULAR, fx + px(24), y + (fh - lh) / 2, w - px(48), 1,
                         align_start(), GFX_GRAY);
    }
    hit_add(fx, y, w, fh, ACT_EDIT_FIELD, field_id);
    return y + fh;
}

static void draw_form_buttons(const char *ok_label)
{
    const int m = px(48), gap = px(32), bh = px(110);
    int w = (ui_W - 2 * m - gap) / 2, y = ui_H - px(70) - bh;
    draw_button(m, y, w, bh, tr(S_CANCEL), BTN_OUTLINE, ACT_BACK, 0);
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

/* ------------------------------------------------------------ add source */

static void add_enter(void)
{
    add_name[0] = add_url[0] = 0;
}

static void add_draw(void)
{
    draw_header(tr(S_ADD_SOURCE), 1, NULL);
    int y = px(116) + px(56);
    y = draw_field(y, tr(S_SOURCE_NAME), add_name, 0, 0) + px(50);
    draw_field(y, tr(S_FEED_URL), add_url, 1, 1);
    draw_form_buttons(tr(S_ADD));
}

static void add_action(action_t a, int param)
{
    if (a == ACT_EDIT_FIELD) {
        if (param == 0)
            platform_text_input(tr(S_SOURCE_NAME), add_name, FIELD_MAX - 1, 0, on_input, add_name);
        else
            platform_text_input(tr(S_FEED_URL), add_url[0] ? add_url : "https://", FIELD_MAX - 1, 1, on_input,
                                add_url);
    } else if (a == ACT_FORM_OK) {
        if (!url_is_valid(add_url)) {
            ui_message(tr(S_INVALID_URL));
            return;
        }
        src_result r = store_add_source(add_name, add_url, 0);
        if (r == SRC_DUPLICATE) {
            ui_message(tr(S_SOURCE_EXISTS));
        } else if (r == SRC_INVALID) {
            ui_message(tr(S_INVALID_URL));
        } else {
            store_save_sources();
            ui_go_back();
            ui_message(tr(S_SOURCE_ADDED));
        }
    }
}

const screen_t screen_add = {add_enter, add_draw, add_action, NULL};

/* ------------------------------------------------------------ import */

static void imp_enter(void)
{
    const char *cur = store_import_url();
    strncpy(imp_url, cur ? cur : "", FIELD_MAX - 1);
    imp_url[FIELD_MAX - 1] = 0;
}

static void imp_draw(void)
{
    draw_header(tr(S_IMPORT), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(50);
    y += text_draw_simple(tr(S_IMPORT_TITLE), FS.title_list, TFONT_BOLD, mx(m, w), y, w, 2, align_start(), GFX_BLACK);
    y += px(16);
    text_layout_t *l = text_layout(tr(S_IMPORT_HINT), FS.summary, TFONT_REGULAR, w, 0, TDIR_AUTO, 140);
    if (l) {
        y = text_draw(l, 0, text_layout_lines(l), mx(m, w), y, w, align_start(), GFX_DARK);
        text_layout_free(l);
    }
    y += px(50);
    draw_field(y, tr(S_JSON_URL), imp_url, 1, 0);
    draw_form_buttons(tr(S_IMPORT));
}

static void imp_action(action_t a, int param)
{
    (void)param;
    if (a == ACT_EDIT_FIELD)
        platform_text_input(tr(S_JSON_URL), imp_url[0] ? imp_url : "https://", FIELD_MAX - 1, 1, on_input, imp_url);
    else if (a == ACT_FORM_OK)
        ui_do_import(imp_url);
}

const screen_t screen_import = {imp_enter, imp_draw, imp_action, NULL};
