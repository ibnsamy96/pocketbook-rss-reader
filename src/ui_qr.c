/* Text as a QR code: selected text or a highlight, for a phone to scan. Long
 * text is cut at a character to what a code still readable on the screen can
 * hold (whole pixels of at least MIN_SCALE per module), and the screen says so. */
#include "ui_internal.h"
#include "util.h"

#include "qrcodegen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MIN_SCALE 5

static char *text;  /* what the code holds */
static int cut_at;  /* characters kept when cut, 0 when whole */

static int max_side(void) { return ui_W - 2 * px(60); }

/* 1 if the first n bytes of t make a code that fits. */
static int fits(const char *t, size_t n)
{
    static uint8_t qr[qrcodegen_BUFFER_LEN_MAX], tmp[qrcodegen_BUFFER_LEN_MAX];
    char *c = malloc(n + 1);
    if (!c)
        return 0;
    memcpy(c, t, n);
    c[n] = 0;
    int ok = qrcodegen_encodeText(c, tmp, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                                  qrcodegen_Mask_AUTO, true);
    free(c);
    return ok && (qrcodegen_getSize(qr) + 8) * MIN_SCALE <= max_side();
}

static size_t char_start(const char *t, size_t n)
{
    while (n > 0 && ((unsigned char)t[n] & 0xC0) == 0x80)
        n--;
    return n;
}

static int is_link; /* the title and hint speak of a link */

static void show(const char *t, int link);

void qr_show_link(const char *url) { show(url, 1); }

void qr_show(const char *t) { show(t, 0); }

static void show(const char *t, int link)
{
    is_link = link;
    free(text);
    text = NULL;
    cut_at = 0;
    if (!t || !*t)
        return;
    size_t len = strlen(t);
    if (!fits(t, len)) {
        size_t lo = 0, hi = len; /* lo fits, hi doesn't */
        while (hi - lo > 1) {
            size_t mid = char_start(t, (lo + hi) / 2);
            if (mid <= lo)
                mid = lo + 1;
            while (mid < hi && ((unsigned char)t[mid] & 0xC0) == 0x80)
                mid++;
            if (mid >= hi)
                break;
            if (fits(t, mid))
                lo = mid;
            else
                hi = mid;
        }
        len = char_start(t, lo);
        for (size_t i = 0; i < len; i++)
            cut_at += ((unsigned char)t[i] & 0xC0) != 0x80;
    }
    text = malloc(len + 1);
    if (!text)
        return;
    memcpy(text, t, len);
    text[len] = 0;
    ui_goto(SCR_QR);
}

static void draw(void)
{
    draw_header(tr(is_link ? S_QR_LINK_TITLE : S_QR_TITLE), 1, NULL);
    const int m = px(56), w = ui_W - 2 * m;
    int y = px(116) + px(30);
    y += text_draw_simple(tr(is_link ? S_QR_LINK_HINT : S_QR_HINT), FS.meta + px(2), TFONT_REGULAR, mx(m, w), y, w, 2, align_start(), GFX_DARK);
    y += px(20);
    int side = text && *text ? draw_qr_code(text, y, max_side()) : -1;
    if (side < 0) {
        draw_centered_text(tr(S_QR_FAIL), y, px(300), FS.summary, GFX_DARK);
        return;
    }
    y += side + px(24);
    if (cut_at) {
        char msg[256];
        snprintf(msg, sizeof(msg), tr(S_QR_CUT), cut_at);
        y += text_draw_simple(msg, FS.meta, TFONT_BOLD, mx(m, w), y, w, 3, align_start(), GFX_BLACK) + px(16);
    }
    /* The text itself, as much as fits (a link left-to-right). */
    int lines = (ui_H - px(30) - y) / text_line_height(FS.meta);
    if (lines > 0 && is_link)
        text_draw_dir(text, FS.meta, TFONT_REGULAR, mx(m, w), y, w, lines, align_start(), GFX_DARK, TDIR_LTR);
    else if (lines > 0)
        text_draw_simple(text, FS.meta, TFONT_REGULAR, mx(m, w), y, w, lines, TALIGN_START, GFX_DARK);
}

static void action(action_t a, int param)
{
    (void)a;
    (void)param;
}

const screen_t screen_qr = {NULL, draw, action, NULL};
