/* Form screens: source details (add / view / edit / delete) and Add sources
 * (type one, or add once from a JSON or OPML file on the reader). */
#include "icons.h"
#include "platform.h"
#include "store.h"
#include "tags.h"
#include "ui_internal.h"
#include "util.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FIELD_MAX 1024

static char ed_name[FIELD_MAX], ed_url[FIELD_MAX];
static int ed_index = -1; /* -1: new source */
static int ed_tag;          /* the source's tag (a new source gets it when added) */
static int ed_max;          /* its maximum articles, 0: no limit (likewise) */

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
    ed_tag = s ? s->tag : 0;
    ed_max = s ? s->max_articles : 0;
    ui_goto(SCR_EDIT);
}

static void ed_draw(void)
{
    draw_header(tr(ed_index >= 0 ? S_SOURCE_DETAILS : S_ADD_SOURCE), 1, NULL);
    int y = px(116) + px(50);
    y = draw_field(y, tr(S_SOURCE_NAME), ed_name, 0, 0) + px(44);
    y = draw_field(y, tr(S_FEED_URL), ed_url, 1, 1) + px(44);

    /* Side by side: the tag its new articles get (a chip or "No tag", and a
     * chevron) and the most articles it keeps ("No limit" or a number). */
    {
        const int m = px(48), gap = px(32), fh = px(100);
        int w = (ui_W - 2 * m - gap) / 2;
        int tag_x = mx(m, w), max_x = mx(m + w + gap, w);
        int ly = y;
        text_draw_simple(tr(S_TAG_ROW), FS.label, TFONT_BOLD, tag_x, ly, w, 1, align_start(), GFX_DARK);
        text_draw_simple(tr(S_MAX_ROW), FS.label, TFONT_BOLD, max_x, ly, w, 1, align_start(), GFX_DARK);
        y += text_line_height(FS.label) + px(14);

        gfx_frame(tag_x, y, w, fh, px(3), GFX_BLACK);
        const tag_t *t = tags_by_id(ed_tag);
        int inner = w - px(100), cs = px(30);
        if (t) /* logical x: mirrored in Arabic */
            tag_chip(m + px(20), y + (fh - px(64)) / 2, px(64), t, NULL, FS.field, inner);
        else
            text_draw_simple(tr(S_TAG_NONE), FS.field, TFONT_REGULAR, mx(m + px(24), inner),
                             y + (fh - text_line_height(FS.field)) / 2, inner, 1, align_start(), GFX_GRAY);
        draw_chevron_forward(m + w - px(50), y + (fh - cs) / 2, cs, GFX_DARK);
        hit_add(tag_x, y, w, fh, ACT_TAG_PICK, 0);

        gfx_frame(max_x, y, w, fh, px(3), GFX_BLACK);
        char num[32];
        if (ed_max)
            snprintf(num, sizeof(num), "%d", ed_max);
        text_draw_simple(ed_max ? num : tr(S_MAX_NONE), FS.field, TFONT_REGULAR, max_x + px(24),
                         y + (fh - text_line_height(FS.field)) / 2, w - px(48), 1, align_start(),
                         ed_max ? GFX_BLACK : GFX_GRAY);
        hit_add(max_x, y, w, fh, ACT_EDIT_FIELD, 2);
        y += fh + px(50);
    }

    const source_t *s = store_source(ed_index);
    if (s) {
        /* Details of the saved source. */
        char line[256], date[64];
        int64_t newest = 0;
        int n = store_source_articles(s->url, &newest);
        snprintf(line, sizeof(line), tr(S_SAVED_ARTICLES), n);
        y = draw_paragraph(line, y, FS.summary, GFX_DARK) + px(10);
        if (newest) {
            format_date(newest, date, sizeof(date));
            snprintf(line, sizeof(line), tr(S_LATEST), date);
            draw_paragraph(line, y, FS.summary, GFX_DARK);
        }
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
    store_remove_source(ed_index, 0);
    store_save_sources();
    store_save_settings();
    store_prune();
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
    src_result r = s ? store_update_source(ed_index, ed_name, ed_url) : store_add_source(ed_name, ed_url);
    if (!s && r == SRC_ADDED) {
        if (ed_tag)
            store_set_source_tag(store_source_count() - 1, ed_tag);
        store_set_source_max(store_source_count() - 1, ed_max);
    }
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

static void on_tag_existing(int yes, void *ud)
{
    (void)ud;
    const source_t *s = store_source(ed_index);
    if (yes && s && ed_tag) {
        store_tag_source_articles(s->url, ed_tag);
        store_save_index();
        ui_refresh_screen(0);
    }
}

/* After the picker: a saved source takes the tag now, and is asked about
 * the articles it already has. */
static void on_tag_chosen(int tag)
{
    ed_tag = tag;
    const source_t *s = store_source(ed_index);
    if (!s) {
        ui_refresh_screen(0);
        return;
    }
    int changed = s->tag != tag;
    store_set_source_tag(ed_index, tag);
    store_save_sources();
    int untagged = 0;
    for (int i = 0; tag && i < store_article_count(); i++)
        if (!strcmp(store_article(i)->source_url, s->url) && !store_article_has_tag(i, tag))
            untagged++;
    if (changed && untagged) {
        char msg[300];
        snprintf(msg, sizeof(msg), tr(S_TAG_EXISTING_Q), untagged);
        ui_choice(msg, tr(S_TAG_ONLY_NEW), tr(S_TAG_THEM_TOO), on_tag_existing, NULL);
    } else {
        ui_refresh_screen(0);
    }
}

static void on_max_over(int yes, void *ud)
{
    (void)ud;
    if (!yes)
        return; /* they go after the next download */
    store_prune();
    store_save_index();
    list_reset();
    ui_refresh_screen(0);
}

/* The typed maximum: empty or 0 is no limit. A saved source takes it now
 * and, when it is lower than what the source has, asks about the extra ones. */
static void on_max_input(const char *text, void *ud)
{
    (void)ud;
    if (!text) {
        ui_refresh_screen(1);
        return;
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "%s", text);
    str_trim(buf);
    long v = 0;
    int ok = 1;
    for (const char *p = buf; *p && ok; p++)
        ok = *p >= '0' && *p <= '9' && (v = v * 10 + (*p - '0')) <= STORE_MAX_ARTICLES_LIMIT;
    ui_refresh_screen(1);
    if (!ok) {
        char msg[300];
        snprintf(msg, sizeof(msg), tr(S_MAX_INVALID), STORE_MAX_ARTICLES_LIMIT);
        ui_message(msg);
        return;
    }
    ed_max = (int)v;
    if (!store_source(ed_index))
        return; /* a new source gets it when it is added */
    store_set_source_max(ed_index, ed_max);
    store_save_sources();
    int over = store_source_over_max(ed_index, ed_max);
    if (over > 0) {
        char msg[600];
        snprintf(msg, sizeof(msg), tr(S_MAX_OVER_Q), over);
        ui_choice(msg, tr(S_LATER), tr(S_MAX_DELETE_NOW), on_max_over, NULL);
    }
}

static void ed_action(action_t a, int param)
{
    if (a == ACT_TAG_PICK) {
        tag_pick_source(ed_index, ed_tag, on_tag_chosen);
        return;
    }
    if (a == ACT_EDIT_FIELD) {
        if (param == 0) {
            platform_text_input(tr(S_SOURCE_NAME), ed_name, FIELD_MAX - 1, 0, on_input, ed_name);
        } else if (param == 2) {
            char cur[16] = "";
            if (ed_max)
                snprintf(cur, sizeof(cur), "%d", ed_max);
            platform_text_input(tr(S_MAX_INPUT), cur, 6, 0, on_max_input, NULL);
        } else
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

/* ------------------------------------------------------------ add sources */

/* A section heading on the start side with a button on the end side. */
static int draw_section_head(int y, const char *title, const char *btn, btn_style_t style, action_t act)
{
    const int m = px(48), w = ui_W - 2 * m, bw = px(300), bh = px(96);
    int tw = w - bw - px(24), lh = text_line_height(FS.title_list);
    text_draw_simple(title, FS.title_list, TFONT_BOLD, mx(m, tw), y + (bh - lh) / 2, tw, 1, align_start(), GFX_BLACK);
    draw_button(m + w - bw, y, bw, bh, btn, style, act, 0);
    return y + bh;
}

static void add_draw(void)
{
    draw_header(tr(S_ADD_SOURCES), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(36);

    /* 1. Type a feed. */
    y = draw_section_head(y, tr(S_ADD_SOURCE), tr(S_ADD), BTN_OUTLINE, ACT_ADD_SOURCE);
    y = draw_paragraph(tr(S_ADD_ONE_HINT), y + px(12), FS.small + px(1), GFX_DARK) + px(32);
    gfx_hline(m, y, w, px(2), GFX_GRAY);
    y += px(32);

    /* 2. Add once from a JSON file on the reader (the app's own backup). */
    y = draw_section_head(y, tr(S_IMPORT_JSON), tr(S_CHOOSE_FILE), BTN_OUTLINE, ACT_CHOOSE_FILE);
    y = draw_paragraph(tr(S_IMPORT_JSON_HINT), y + px(12), FS.small + px(1), GFX_DARK) + px(32);
    gfx_hline(m, y, w, px(2), GFX_GRAY);
    y += px(32);

    /* 3. Add once from an OPML file (from another feed reader). */
    y = draw_section_head(y, tr(S_IMPORT_OPML), tr(S_CHOOSE_FILE), BTN_OUTLINE, ACT_CHOOSE_OPML);
    draw_paragraph(tr(S_IMPORT_OPML_HINT), y + px(12), FS.small + px(1), GFX_DARK);
}

static void add_action(action_t a, int param)
{
    (void)param;
    switch (a) {
    case ACT_ADD_SOURCE:
        source_edit_open(-1);
        break;
    case ACT_CHOOSE_FILE:
    case ACT_CHOOSE_OPML:
        files_open(a == ACT_CHOOSE_OPML);
        break;
    default:
        break;
    }
}

const screen_t screen_add_sources = {NULL, add_draw, add_action, NULL};
