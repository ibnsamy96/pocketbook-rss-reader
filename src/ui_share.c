/* Share panel: the article's link as a QR code (made offline with
 * qrcodegen) and as text. The reader has no clipboard, so there is no Copy
 * button: the QR code is how the link gets to a phone. */
#include "net.h"
#include "qrcodegen.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>

static int index_;

void share_open(int article_index)
{
    index_ = article_index;
    ui_goto(SCR_SHARE);
}

/* Draws the QR code centred at the top of [y, y+max_h); returns its height. */
static int draw_qr(const char *text, int y, int max_side)
{
    static uint8_t qr[qrcodegen_BUFFER_LEN_MAX], tmp[qrcodegen_BUFFER_LEN_MAX];
    if (!qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                              qrcodegen_Mask_AUTO, true))
        return -1;
    int n = qrcodegen_getSize(qr);
    const int quiet = 4; /* white margin, in modules, that scanners need */
    /* Whole pixels per module keep every module the same size and sharp. */
    int scale = max_side / (n + 2 * quiet);
    if (scale < 1)
        return -1;
    int side = scale * (n + 2 * quiet);
    int x0 = (ui_W - side) / 2;
    gfx_fill(x0, y, side, side, GFX_WHITE);
    for (int my = 0; my < n; my++)
        for (int mx_ = 0; mx_ < n; mx_++)
            if (qrcodegen_getModule(qr, mx_, my))
                gfx_fill(x0 + (quiet + mx_) * scale, y + (quiet + my) * scale, scale, scale, GFX_BLACK);
    return side;
}

static void draw(void)
{
    draw_header(tr(S_SHARE), 1, NULL);
    const article_t *a = store_article(index_);
    const int m = px(56), w = ui_W - 2 * m;
    int bar_h = px(124), bar_y = ui_H - bar_h;
    int y = px(116) + px(30);

    if (!a || !a->link || !*a->link) {
        draw_centered_text(tr(S_NO_LINK), y, bar_y - y, FS.summary + px(4), GFX_DARK);
    } else {
        char *url = net_escape_url(a->link);
        int side = draw_qr(url, y, ui_W * 62 / 100);
        if (side < 0) {
            draw_centered_text(tr(S_NO_LINK), y, bar_y - y, FS.summary + px(4), GFX_DARK);
        } else {
            y += side + px(20);
            y += text_draw_simple(tr(S_SCAN_HINT), FS.summary, TFONT_REGULAR, m, y, w, 2, TALIGN_CENTER, GFX_BLACK);
            y += px(30);
            /* The link, left to right, wrapped over as many lines as fit. */
            int lh = text_line_height(FS.small) * 125 / 100;
            int lines = (bar_y - px(30) - y) / lh;
            if (lines > 0) {
                text_layout_t *l = text_layout(url, FS.small, TFONT_REGULAR, w, lines, TDIR_LTR, 125);
                if (l) {
                    text_draw(l, 0, text_layout_lines(l), m, y, w, TALIGN_CENTER, GFX_DARK);
                    text_layout_free(l);
                }
            }
        }
        free(url);
    }

    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    int half = ui_W / 2;
    draw_button(0, bar_y + px(4), half, bar_h - px(4), tr(S_CLOSE), BTN_PLAIN, ACT_BACK, 0);
    draw_button(half, bar_y + px(4), ui_W - half, bar_h - px(4), tr(S_EXPORT_PDF), BTN_PLAIN, ACT_OPEN_EXPORT, 0);
    gfx_vline(half, bar_y + px(26), bar_h - px(52), px(2), GFX_GRAY);
}

static void action(action_t a, int param)
{
    (void)param;
    if (a == ACT_OPEN_EXPORT)
        export_open(index_);
}

const screen_t screen_share = {NULL, draw, action, NULL};
