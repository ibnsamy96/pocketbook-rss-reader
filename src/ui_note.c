/* One highlight: its article (or "Deleted article"), the highlighted text,
 * the note, when it was made and edited, and what can be done with it:
 * open it in the article, edit the note, share it as a QR code, delete it.
 * When its article was deleted: download the article again, or show its
 * link as a QR code. */
#include "icons.h"
#include "notes.h"
#include "platform.h"
#include "store.h"
#include "sync.h"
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
    int rows = deleted ? 3 : 2; /* of buttons (no Open in article for a deleted one) */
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
    int bh = ui_H - px(116) - px(500) - (rows - 2) * px(120);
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

    /* Actions: two rows of two; a deleted article's first row downloads it
     * again or shows its link. */
    int gap = px(20), bw = (w - gap) / 2, bhh = px(100), by = ui_H - px(30) - rows * bhh - (rows - 1) * gap;
    if (deleted) {
        int can_dl = (n->link && *n->link) || (n->source_url && store_source_index(n->source_url) >= 0);
        int has_link = n->link && *n->link;
        draw_button(m, by, bw, bhh, tr(S_DOWNLOAD_AGAIN), can_dl ? BTN_FILLED : BTN_PLAIN,
                    can_dl ? ACT_NOTE_DOWNLOAD : ACT_NONE, 0);
        if (!can_dl)
            gfx_frame(mx(m, bw), by, bw, bhh, px(2), GFX_LIGHT);
        draw_button(m + bw + gap, by, w - bw - gap, bhh, tr(S_LINK_QR), has_link ? BTN_OUTLINE : BTN_PLAIN,
                    has_link ? ACT_NOTE_LINK_QR : ACT_NONE, 0);
        if (!has_link)
            gfx_frame(mx(m + bw + gap, w - bw - gap), by, w - bw - gap, bhh, px(2), GFX_LIGHT);
        by += bhh + gap;
        /* Then the note's own actions; Delete on a row of its own. */
        draw_button(m, by, bw, bhh, tr(n->note ? S_EDIT_NOTE : S_ADD_NOTE), BTN_OUTLINE, ACT_NOTE_EDIT, 0);
        draw_button(m + bw + gap, by, w - bw - gap, bhh, tr(S_SEL_QR), BTN_OUTLINE, ACT_NOTE_QR, 0);
        by += bhh + gap;
        draw_button(m, by, w, bhh, tr(S_DELETE), BTN_OUTLINE, ACT_NOTE_DELETE, 0);
        return;
    }
    int can_open = !from_article;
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

/* Downloads the note's article again (in the foreground: one page), moves
 * its highlights to the new text, and opens it at this highlight. */
static void download_again(const note_t *n)
{
    char id[17], *link = xstrdup(n->link), *title = xstrdup(n->article_title), *url = xstrdup(n->source_url),
                 *name = xstrdup(n->source_name);
    memcpy(id, n->article_id, sizeof(id));
    ui_progress(tr(S_DOWNLOAD_AGAIN), tr(S_CONNECTING), 0, 0);
    int rc = -1;
    if (platform_connect() == 0) {
        ui_progress(tr(S_DOWNLOAD_AGAIN), tr(S_DOWNLOADING_ONE), 0, 0);
        rc = sync_download_one(id, link, title, url, name, NULL);
    } else {
        rc = -2;
    }
    free(link);
    free(title);
    free(url);
    free(name);
    if (rc < 0) {
        ui_refresh_screen(1);
        ui_message(tr(rc == -2 ? S_NO_CONNECTION : S_DOWNLOAD_ONE_FAILED));
        return;
    }
    int total = notes_count_for(id, NULL), found = 0;
    char *body = store_load_body(id);
    if (body) {
        found = notes_reanchor(id, body);
        notes_save();
        free(body);
    }
    list_reset();
    int ai = store_find_article(id), ni = notes_find(note_id);
    if (ai >= 0 && ni >= 0) /* the screen under it becomes the article */
        article_open_at(ai, notes_get(ni)->start);
    else
        ui_refresh_screen(1);
    if (found < total) {
        char msg[300];
        snprintf(msg, sizeof(msg), tr(S_HL_NOT_FOUND), total - found);
        ui_message(msg);
    }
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
    case ACT_NOTE_DOWNLOAD:
        download_again(n);
        break;
    case ACT_NOTE_LINK_QR:
        if (n->link && *n->link)
            qr_show_link(n->link);
        break;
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
