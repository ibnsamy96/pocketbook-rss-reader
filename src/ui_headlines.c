/* Headlines page (Check feeds, step 2): the new headlines of every checked
 * source, grouped by source, to pick the articles to download. Also the row
 * drawing shared with the examples of the suggested-words page. */
#include "icons.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <string.h>

int headline_row_height(void) { return px(168); }

void headline_row_draw(int lx, int w, int y, int h, const char *title, const char *meta, int checked, int suggested,
                       int is_new, action_t action, int param)
{
    const int box = px(52), gap = px(26), bar = px(10);
    /* A suggested headline: a thick bar at the start edge, a star, bold. */
    if (suggested)
        gfx_fill(mx(lx, bar), y + px(14), bar, h - px(28), GFX_BLACK);
    int bx = lx + bar + px(16);
    draw_checkbox(mx(bx, box), y + px(26), box, checked);
    int tx = bx + box + gap, tw = lx + w - tx;
    int cy = y + px(18);
    if (suggested) {
        int ss = px(34);
        icon_draw(ICON_STAR, mx(tx, ss), cy + px(4), ss, GFX_BLACK);
        tx += ss + px(12);
        tw -= ss + px(12);
    }
    cy += text_draw_simple(title && *title ? title : "-", FS.title_list, suggested ? TFONT_BOLD : TFONT_REGULAR,
                           mx(tx, tw), cy, tw, 2, align_start(), GFX_BLACK);
    cy += px(8);
    int mxs = tx;
    if (is_new) {
        /* "New": white on black, before the source and date. */
        const char *nl = tr(S_NEW_TAG);
        int lw = text_width(nl, FS.small, TFONT_BOLD) + px(20), lh = text_line_height(FS.small) + px(4);
        gfx_fill(mx(mxs, lw), cy, lw, lh, GFX_BLACK);
        text_draw_simple(nl, FS.small, TFONT_BOLD, mx(mxs, lw), cy + px(2), lw, 1, TALIGN_CENTER, GFX_WHITE);
        mxs += lw + px(14);
    }
    if (meta && *meta)
        text_draw_simple(meta, FS.small, TFONT_REGULAR, mx(mxs, lx + w - mxs), cy + px(2), lx + w - mxs, 1,
                         align_start(), GFX_DARK);
    if (action != ACT_NONE)
        hit_add(mx(lx, w), y, w, h, action, param);
}
