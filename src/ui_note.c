/* One highlight: its article (or "Deleted article"), the highlighted text,
 * the note, when it was made and edited, and what can be done with it:
 * open it in the article, edit the note, share it as a QR code, delete it. */
#include "icons.h"
#include "notes.h"
#include "platform.h"
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char note_id[17];
static int from_article;

void note_open(const char *id, int from_art)
{
    if (!id || notes_find(id) < 0)
        return;
    snprintf(note_id, sizeof(note_id), "%s", id);
    from_article = from_art;
    ui_goto(SCR_NOTE);
}

static const note_t *current(void)
{
    int i = notes_find(note_id);
    return i >= 0 ? notes_get(i) : NULL;
}

static void draw(void)
{
    draw_header(tr(S_HIGHLIGHT_TITLE), 1, NULL);
    const note_t *n = current();
    if (!n)
        return;
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(30);

    /* The article, or a tag when it was deleted. */
    int deleted = notes_article_deleted(n);
    if (deleted) {
        const char *t = tr(S_DELETED_ARTICLE);
        int tw = text_width(t, FS.small, TFONT_BOLD) + px(24), th = text_line_height(FS.small) + px(8);
        gfx_frame(mx(m, tw), y, tw, th, px(2), GFX_DARK);
        text_draw_simple(t, FS.small, TFONT_BOLD, mx(m, tw), y + px(4), tw, 1, TALIGN_CENTER, GFX_DARK);
        y += th + px(10);
    }
    y += text_draw_simple(n->article_title && *n->article_title ? n->article_title : "-", FS.title_list, TFONT_BOLD,
                          mx(m, w), y, w, 2, TALIGN_START, GFX_BLACK);
    y += px(4);
    y += text_draw_simple(n->source_name ? n->source_name : "", FS.meta, TFONT_REGULAR, mx(m, w), y, w, 1,
                          TALIGN_START, GFX_DARK);
    y += px(30);

    /* The highlighted text, with a bar at its start side. */
    const int bar = px(8), qx = m + bar + px(24), qw = w - bar - px(24);
    int bh = ui_H - px(116) - px(500);
    int qh = text_draw_simple(n->quote, FS.summary + px(2), TFONT_REGULAR, mx(qx, qw), y, qw,
                              bh / text_line_height(FS.summary + px(2)), TALIGN_START, GFX_BLACK);
    gfx_fill(mx(m, bar), y, bar, qh, GFX_DARK);
    y += qh + px(30);

    /* The note. */
    gfx_hline(mx(m, w), y, w, px(2), GFX_LIGHT);
    y += px(20);
    if (n->note) {
        y += text_draw_simple(n->note, FS.button, TFONT_BOLD, mx(m, w), y, w, 6, TALIGN_START, GFX_BLACK);
    } else {
        y += text_draw_simple(tr(S_NO_NOTE), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 1, align_start(), GFX_DARK);
    }
    y += px(20);
    char when[64], line[192];
    format_date(n->created, when, sizeof(when));
    snprintf(line, sizeof(line), tr(S_CREATED_AT), when);
    if (n->edited) {
        char ed[64], e2[96];
        format_date(n->edited, ed, sizeof(ed));
        snprintf(e2, sizeof(e2), tr(S_EDITED_AT), ed);
        size_t k = strlen(line);
        snprintf(line + k, sizeof(line) - k, "  \xC2\xB7  %s", e2);
    }
    text_draw_simple(line, FS.small, TFONT_REGULAR, mx(m, w), y, w, 2, align_start(), GFX_DARK);

    /* Actions: two rows of two. */
    int gap = px(20), bw = (w - gap) / 2, bhh = px(100), by = ui_H - px(30) - 2 * bhh - gap;
    int can_open = !from_article && !deleted;
    draw_button(m, by, bw, bhh, tr(S_OPEN_IN_ARTICLE), can_open ? BTN_OUTLINE : BTN_PLAIN,
                can_open ? ACT_NOTE_GO : ACT_NONE, 0);
    if (!can_open)
        gfx_frame(mx(m, bw), by, bw, bhh, px(2), GFX_LIGHT);
    draw_button(m + bw + gap, by, w - bw - gap, bhh, tr(n->note ? S_EDIT_NOTE : S_ADD_NOTE), BTN_OUTLINE,
                ACT_NOTE_EDIT, 0);
    by += bhh + gap;
    draw_button(m, by, bw, bhh, tr(S_SEL_QR), BTN_OUTLINE, ACT_NOTE_QR, 0);
    draw_button(m + bw + gap, by, w - bw - gap, bhh, tr(S_DELETE), BTN_OUTLINE, ACT_NOTE_DELETE, 0);
}

static void on_edit(const char *text, void *ud)
{
    (void)ud;
    int i = notes_find(note_id);
    if (!text || i < 0)
        return;
    notes_set_note(i, text);
    notes_save();
    ui_refresh_screen(0);
}

static void on_delete(int yes, void *ud)
{
    (void)ud;
    int i = notes_find(note_id);
    if (!yes || i < 0)
        return;
    notes_remove(i);
    notes_save();
    ui_go_back();
}

static void action(action_t a, int param)
{
    (void)param;
    const note_t *n = current();
    if (!n)
        return;
    switch (a) {
    case ACT_NOTE_EDIT:
        platform_text_input(tr(S_NOTE_INPUT), n->note ? n->note : "", 2000, 0, on_edit, NULL);
        break;
    case ACT_NOTE_DELETE:
        ui_confirm(tr(S_DELETE_HL_Q), tr(S_DELETE), on_delete, NULL);
        break;
    case ACT_NOTE_QR: {
        /* The highlighted text, and the note under it. */
        size_t len = strlen(n->quote) + (n->note ? strlen(n->note) + 4 : 0) + 1;
        char *t = malloc(len);
        if (t) {
            snprintf(t, len, n->note ? "%s\n\n%s" : "%s", n->quote, n->note ? n->note : "");
            qr_show(t);
            free(t);
        }
        break;
    }
    case ACT_NOTE_GO: {
        int ai = store_find_article(n->article_id);
        if (ai >= 0)
            article_open_at(ai, n->start);
        break;
    }
    default:
        break;
    }
}

const screen_t screen_note = {NULL, draw, action, NULL};
