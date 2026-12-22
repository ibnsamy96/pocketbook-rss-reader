/* Debug report screen: shown by `rssreader.app --report-saved <file>`, which
 * rssreader-debug.app runs after writing its report. It says where the file
 * is and how to send it with a GitHub issue. Any button closes the app. */
#include "platform.h"
#include "ui_internal.h"
#include "version.h"

#include <stdio.h>
#include <string.h>

static char report_path[1024];

void ui_show_report(const char *path)
{
    snprintf(report_path, sizeof(report_path), "%s", path ? path : "");
    ui_goto(SCR_REPORT);
}

static void draw(void)
{
    draw_header(tr(S_REPORT_TITLE), 0, NULL);
    const int m = px(56), w = ui_W - 2 * m;
    int bar_h = px(124), bar_y = ui_H - bar_h;
    int y = px(116) + px(40);

    y += text_draw_simple(tr(S_REPORT_SAVED), FS.button, TFONT_BOLD, mx(m, w), y, w, 2, align_start(), GFX_BLACK);
    y += px(14);
    const char *name = strrchr(report_path, '/');
    name = name ? name + 1 : report_path;
    /* The file name, always left to right, in a frame so it stands out. */
    int nh = text_line_height(FS.button) + px(36);
    gfx_frame(m, y, w, nh, px(3), GFX_BLACK);
    text_draw_dir(name, FS.button, TFONT_BOLD, m + px(20), y + px(18), w - px(40), 1, TALIGN_CENTER, GFX_BLACK,
                  TDIR_LTR);
    y += nh + px(14);
    y += text_draw_simple(tr(S_REPORT_WHERE), FS.summary, TFONT_REGULAR, mx(m, w), y, w, 3, align_start(), GFX_DARK);
    y += px(34);

    text_layout_t *l = text_layout(tr(S_REPORT_STEPS), FS.summary, TFONT_REGULAR, w, 10, TDIR_AUTO, 118);
    if (l) {
        text_layout_set_paragraph_gap(l, px(10));
        y = text_draw(l, 0, text_layout_lines(l), m, y, w, align_start(), GFX_BLACK);
        text_layout_free(l);
    }
    y += px(30);

    /* QR code of the new-issue page, if there is room above the bar. */
    int hint_h = text_line_height(FS.summary) + px(12);
    int url_h = text_line_height(FS.small) + px(16);
    int room = bar_y - px(24) - y - hint_h - url_h - text_line_height(FS.small) * 2;
    if (room > px(200)) {
        y += text_draw_simple(tr(S_REPORT_SCAN), FS.summary, TFONT_BOLD, m, y, w, 1, TALIGN_CENTER, GFX_BLACK);
        y += px(12);
        int side = draw_qr_code(ISSUES_NEW_URL, y, room < px(420) ? room : px(420));
        if (side > 0)
            y += side + px(8);
        text_draw_dir(ISSUES_NEW_URL, FS.small, TFONT_REGULAR, m, y, w, 1, TALIGN_CENTER, GFX_DARK, TDIR_LTR);
        y += url_h;
    }
    text_draw_simple(tr(S_REPORT_PRIVACY), FS.small, TFONT_REGULAR, mx(m, w), y, w, 2, TALIGN_CENTER, GFX_DARK);

    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    draw_button(0, bar_y + px(4), ui_W, bar_h - px(4), tr(S_CLOSE), BTN_PLAIN, ACT_REPORT_CLOSE, 0);
}

static void action(action_t a, int param)
{
    (void)param;
    if (a == ACT_REPORT_CLOSE)
        platform_exit();
}

const screen_t screen_report = {NULL, draw, action, NULL};
