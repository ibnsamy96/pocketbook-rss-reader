/* Settings > Appearance: the colors (follow the device, light, dark or a
 * custom background and text) and the reading modes (presets of the
 * Reading values). Every change applies at once. */
#include "icons.h"
#include "platform.h"
#include "prefs.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The custom colors offered, light to dark. */
static const int levels[4] = {0xFF, 0xCC, 0x44, 0x00};
static const str_id level_names[4] = {S_C_WHITE, S_C_LGRAY, S_C_DGRAY, S_C_BLACK};

static void draw_label(const char *text, int y)
{
    const int m = px(48);
    text_draw_simple(text, FS.label, TFONT_BOLD, mx(m, ui_W - 2 * m), y, ui_W - 2 * m, 1, align_start(), GFX_DARK);
}

/* A square in its real gray: drawn as a picture, so the theme's color
 * mapping leaves it alone. */
static void swatch(int x, int y, int s, int gray)
{
    uint8_t *buf = malloc((size_t)s * s);
    if (!buf)
        return;
    memset(buf, gray, (size_t)s * s);
    draw_gray(x, y, s, s, buf);
    free(buf);
}

/* A row of four color choices; cur is the chosen gray. */
static int draw_colors(int y, const char *label, int cur, action_t act)
{
    const int m = px(48), w = ui_W - 2 * m, lw = px(200), s = px(66);
    int lh = text_line_height(FS.button);
    text_draw_simple(label, FS.button, TFONT_BOLD, mx(m, lw), y + (s - lh) / 2, lw, 1, align_start(), GFX_BLACK);
    int cw = (w - lw) / 4;
    for (int i = 0; i < 4; i++) {
        int cx = m + lw + i * cw, sx = mx(cx + (cw - s) / 2, s);
        swatch(sx, y, s, levels[i]);
        int on = levels[i] == cur;
        gfx_frame(sx - px(on ? 8 : 0), y - px(on ? 8 : 0), s + px(on ? 16 : 0), s + px(on ? 16 : 0), px(on ? 5 : 2),
                  GFX_BLACK);
        text_draw_simple(tr(level_names[i]), FS.small, on ? TFONT_BOLD : TFONT_REGULAR, mx(cx, cw), y + s + px(12),
                         cw, 1, TALIGN_CENTER, on ? GFX_BLACK : GFX_DARK);
        hit_add(mx(cx, cw), y - px(10), cw, s + px(60), act, i);
    }
    return s + px(12) + text_line_height(FS.small);
}

/* A reading mode: a radio mark, its name and what it does. */
static int draw_mode(int y, int mode, int on)
{
    const int m = px(48), w = ui_W - 2 * m, r = px(20);
    int lt = text_line_height(FS.button), ld = text_line_height(FS.meta);
    int h = lt + ld + px(34);
    int cy = y + px(14) + lt / 2;
    gfx_circle(mx(m, 2 * r) + r, cy, r, px(4), GFX_BLACK);
    if (on)
        gfx_circle(mx(m, 2 * r) + r, cy, r - px(9), 0, GFX_BLACK);
    int tx = m + 2 * r + px(24), tw = m + w - tx;
    static const str_id desc[] = {S_RM_STANDARD_D, S_RM_CONTRAST_D, S_RM_EASY_D, S_RM_LARGE_D, S_RM_CUSTOM_D};
    text_draw_simple(settings_mode_name(mode), FS.button, on ? TFONT_BOLD : TFONT_REGULAR, mx(tx, tw), y + px(14), tw,
                     1, align_start(), GFX_BLACK);
    text_draw_simple(tr(desc[mode]), FS.meta, TFONT_REGULAR, mx(tx, tw), y + px(18) + lt, tw, 1, align_start(),
                     GFX_DARK);
    if (mode == RM_CUSTOM)
        hit_add(0, y, ui_W, h, ACT_GOTO, SCR_READING);
    else
        hit_add(0, y, ui_W, h, ACT_READING_MODE, mode);
    return h;
}

static void draw(void)
{
    draw_header(tr(S_APPEARANCE), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(34);

    draw_label(tr(S_COLORS), y);
    y += text_line_height(FS.label) + px(16);
    {
        static const str_id names[] = {S_THEME_DEVICE, S_THEME_LIGHT, S_THEME_DARK, S_THEME_CUSTOM};
        int bh = px(92), gap = px(18), bw = (w - gap) / 2;
        theme_mode_t cur = prefs_theme_mode();
        for (int i = 0; i < 4; i++) {
            int bx = m + (i % 2) * (bw + gap), by = y + (i / 2) * (bh + gap);
            draw_button(bx, by, bw, bh, tr(names[i]), (int)cur == i ? BTN_FILLED : BTN_OUTLINE, ACT_THEME, i);
        }
        y += 2 * bh + gap + px(22);
        if (cur == THEME_DEVICE) {
            y += text_draw_simple(tr(platform_device_dark() ? S_DEVICE_NOW_DARK : S_DEVICE_NOW_LIGHT), FS.meta,
                                  TFONT_REGULAR, mx(m, w), y, w, 2, align_start(), GFX_DARK);
            y += px(18);
        } else if (cur == THEME_CUSTOM) {
            y += px(12);
            y += draw_colors(y, tr(S_BACKGROUND), prefs_custom_bg(), ACT_CUSTOM_BG) + px(28);
            y += draw_colors(y, tr(S_TEXT_COLOR), prefs_custom_fg(), ACT_CUSTOM_FG) + px(18);
        }
    }
    y += draw_check_row(y, tr(S_INVERT_PICTURES), prefs_invert_pictures(), ACT_INVERT_PICS, 0);
    y += px(26);

    draw_label(tr(S_READING_MODE), y);
    y += text_line_height(FS.label) + px(4);
    reading_mode_t rm = prefs_reading_mode();
    for (int i = 0; i < RM_CUSTOM; i++)
        y += draw_mode(y, i, (int)rm == i);
    if (rm == RM_CUSTOM)
        draw_mode(y, RM_CUSTOM, 1);
}

static void apply(int full)
{
    ui_apply_reading();
    ui_apply_theme();
    store_save_settings();
    ui_refresh_screen(full);
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_THEME:
        prefs_set_theme_mode((theme_mode_t)param);
        apply(1);
        break;
    case ACT_CUSTOM_BG:
    case ACT_CUSTOM_FG: {
        int bg = a == ACT_CUSTOM_BG ? levels[param & 3] : prefs_custom_bg();
        int fg = a == ACT_CUSTOM_FG ? levels[param & 3] : prefs_custom_fg();
        if (!prefs_colors_readable(bg, fg)) {
            ui_message(tr(S_COLORS_TOO_CLOSE));
            break;
        }
        prefs_set_custom_colors(bg, fg);
        apply(1);
        break;
    }
    case ACT_INVERT_PICS:
        prefs_set_invert_pictures(!prefs_invert_pictures());
        apply(0);
        break;
    case ACT_READING_MODE:
        prefs_set_reading_mode((reading_mode_t)param);
        apply(1);
        break;
    case ACT_GOTO:
        ui_goto((screen_id)param);
        break;
    default:
        break;
    }
}

const screen_t screen_display = {NULL, draw, action, NULL};
