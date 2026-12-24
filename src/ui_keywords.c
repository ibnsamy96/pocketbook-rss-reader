/* Suggested articles (Settings): the words that make a headline suggested
 * when feeds are checked, and how suggestions are shown: highlighted only,
 * or highlighted and ticked. Each choice shows two example headlines. */
#include "icons.h"
#include "platform.h"
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <string.h>

#define CHIP_ROWS 2

static int page, pages_n = 1;
static kw_kind_t kind = KW_SUGGEST;

static void enter(void) { page = 0; }

void keywords_open(int k)
{
    kind = k == KW_EXCLUDE ? KW_EXCLUDE : KW_SUGGEST;
    ui_goto(SCR_KEYWORDS);
}

/* ---- word chips, flowing in the reading direction */

static int chip_w(const char *word)
{
    int w = text_width(word, FS.button, TFONT_REGULAR) + px(100);
    int maxw = ui_W - 2 * px(48);
    return w > maxw ? maxw : w;
}

/* Lays out chips from word first; returns the index after the last that fits.
 * With draw set, draws them at y. */
static int chips_page(int first, int y, int draw)
{
    const int m = px(48), ch = px(76), gap = px(18);
    int lx = m, row = 0, i = first;
    for (; i < store_words_count(kind); i++) {
        const char *word = store_word(kind, i);
        int w = chip_w(word);
        if (lx + w > ui_W - m && lx > m) {
            row++;
            lx = m;
        }
        if (row >= CHIP_ROWS)
            break;
        if (draw) {
            int cy = y + row * (ch + gap), x = mx(lx, w);
            gfx_fill(x, cy, w, ch, GFX_WHITE);
            gfx_frame(x, cy, w, ch, px(3), GFX_BLACK);
            int lh = text_line_height(FS.button), xs = px(28);
            text_draw_simple(word, FS.button, TFONT_REGULAR, mx(lx + px(22), w - px(90)), cy + (ch - lh) / 2,
                             w - px(90), 1, align_start(), GFX_BLACK);
            icon_draw(ICON_CROSS, mx(lx + w - px(22) - xs, xs), cy + (ch - xs) / 2, xs, GFX_BLACK);
            hit_add(x, cy, w, ch, ACT_KEYWORD_REMOVE, i);
        }
        lx += w + gap;
    }
    return i;
}

static int page_start(int p)
{
    int first = 0;
    for (int k = 0; k < p && first < store_words_count(kind); k++)
        first = chips_page(first, 0, 0);
    return first;
}

static void count_pages(void)
{
    pages_n = 1;
    int first = chips_page(0, 0, 0);
    while (first < store_words_count(kind)) {
        first = chips_page(first, 0, 0);
        pages_n++;
    }
    if (page >= pages_n)
        page = pages_n - 1;
}

/* ---- the two choices */

static void draw_card(int y, int h, suggest_mode_t mode)
{
    const int m = px(48), w = ui_W - 2 * m;
    int on = store_suggest_mode() == mode;
    gfx_fill(mx(m, w), y, w, h, GFX_WHITE);
    gfx_frame(mx(m, w), y, w, h, on ? px(7) : px(3), GFX_BLACK);

    /* Radio mark and title. */
    int r = px(22), rx = m + px(28), ty = y + px(24);
    int lh = text_line_height(FS.label + px(4));
    gfx_circle(mx(rx, 2 * r) + r, ty + lh / 2, r, px(4), GFX_BLACK);
    if (on)
        gfx_circle(mx(rx, 2 * r) + r, ty + lh / 2, r - px(10), 0, GFX_BLACK);
    int tx = rx + 2 * r + px(22), tw = m + w - px(24) - tx;
    text_draw_simple(tr(mode == SUGGEST_TICK ? S_MODE_TICK : S_MODE_HIGHLIGHT), FS.label + px(4), TFONT_BOLD,
                     mx(tx, tw), ty, tw, 1, align_start(), GFX_BLACK);
    ty += lh + px(6);
    ty += text_draw_simple(tr(mode == SUGGEST_TICK ? S_MODE_TICK_D : S_MODE_HIGHLIGHT_D), FS.meta, TFONT_REGULAR,
                           mx(tx, tw), ty, tw, 2, align_start(), GFX_DARK);
    ty += px(10);

    /* Two example headlines: one with the word, one without. */
    const char *word = store_words_count(kind) ? store_word(kind, 0) : tr(S_EX_WORD);
    char match[200];
    snprintf(match, sizeof(match), tr(S_EX_MATCH), word);
    int rh = (y + h - px(12) - ty) / 2, ex = m + px(16), ew = w - px(32);
    gfx_hline(mx(ex, ew), ty, ew, px(2), GFX_LIGHT);
    headline_row_draw(ex, ew, ty, rh, match, tr(S_EX_META), mode == SUGGEST_TICK, 1, 0, 0, ACT_NONE, 0);
    gfx_hline(mx(ex, ew), ty + rh, ew, px(2), GFX_LIGHT);
    headline_row_draw(ex, ew, ty + rh, rh, tr(S_EX_OTHER), tr(S_EX_META), 0, 0, 0, 0, ACT_NONE, 0);
    hit_add(mx(m, w), y, w, h, ACT_SUGGEST_MODE, mode);
}

/* Excluded words: one headline that is hidden, one that is shown. */
static void draw_exclude_example(int y)
{
    const int m = px(48), w = ui_W - 2 * m, h = px(360);
    gfx_fill(mx(m, w), y, w, h, GFX_WHITE);
    gfx_frame(mx(m, w), y, w, h, px(3), GFX_BLACK);
    const char *word = store_words_count(kind) ? store_word(kind, 0) : tr(S_EX_EXCL_WORD);
    char match[200];
    snprintf(match, sizeof(match), tr(S_EX_MATCH), word);
    int ix = m + px(28), iw = w - px(56), ty = y + px(26);
    int ll = text_line_height(FS.label);
    /* Hidden: gray and struck through. */
    text_draw_simple(tr(S_EX_HIDDEN), FS.label, TFONT_BOLD, mx(ix, iw), ty, iw, 1, align_start(), GFX_DARK);
    ty += ll + px(10);
    int lh = text_line_height(FS.title_list);
    int tw = text_width(match, FS.title_list, TFONT_BOLD);
    if (tw > iw)
        tw = iw;
    text_draw_simple(match, FS.title_list, TFONT_BOLD, mx(ix, iw), ty, iw, 1, align_start(), GFX_GRAY);
    gfx_hline(mx(ix, tw), ty + lh / 2, tw, px(3), GFX_GRAY);
    ty += lh + px(4);
    text_draw_simple(tr(S_EX_META), FS.meta, TFONT_REGULAR, mx(ix, iw), ty, iw, 1, align_start(), GFX_GRAY);
    ty += text_line_height(FS.meta) + px(22);
    gfx_hline(mx(ix, iw), ty, iw, px(2), GFX_LIGHT);
    ty += px(22);
    text_draw_simple(tr(S_EX_SHOWN), FS.label, TFONT_BOLD, mx(ix, iw), ty, iw, 1, align_start(), GFX_DARK);
    ty += ll + px(10);
    text_draw_simple(tr(S_EX_EXCL_OTHER), FS.title_list, TFONT_BOLD, mx(ix, iw), ty, iw, 1, align_start(), GFX_BLACK);
    ty += lh + px(4);
    text_draw_simple(tr(S_EX_META), FS.meta, TFONT_REGULAR, mx(ix, iw), ty, iw, 1, align_start(), GFX_DARK);
}

static void draw(void)
{
    char count[48];
    snprintf(count, sizeof(count), tr(S_KEYWORDS_N), store_words_count(kind));
    int ex = kind == KW_EXCLUDE;
    draw_header(tr(ex ? S_EXCLUDED_WORDS : S_SUGGEST_TITLE), 1, count);
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(26);
    y += text_draw_simple(tr(ex ? S_EXCLUDE_INTRO : S_SUGGEST_INTRO), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 3,
                          align_start(), GFX_DARK);
    y += px(26);

    /* Words, then Add word. */
    count_pages();
    const int ch = px(76), gap = px(18), chips_h = CHIP_ROWS * ch + (CHIP_ROWS - 1) * gap;
    if (!store_words_count(kind)) {
        text_draw_simple(tr(S_NO_WORDS), FS.button, TFONT_REGULAR, mx(m, w), y + (ch - text_line_height(FS.button)) / 2,
                         w, 1, align_start(), GFX_DARK);
    } else {
        chips_page(page_start(page), y, 1);
    }
    y += chips_h + px(12);
    int bh = px(96);
    if (pages_n > 1) {
        /* Small pager for the words, next to Add word. */
        int pw = px(300);
        draw_button(m, y, w - pw - px(20), bh, tr(S_ADD_WORD), BTN_OUTLINE, ACT_KEYWORD_ADD, 0);
        char pg[32];
        snprintf(pg, sizeof(pg), tr(S_PAGE_OF), page + 1, pages_n);
        int lx = m + w - pw;
        draw_button(lx, y, px(90), bh, i18n_rtl() ? "\xE2\x80\xBA" : "\xE2\x80\xB9", BTN_PLAIN, ACT_PAGE_PREV, 0);
        text_draw_dir(pg, FS.button, TFONT_REGULAR, mx(lx + px(90), pw - px(180)),
                      y + (bh - text_line_height(FS.button)) / 2, pw - px(180), 1, TALIGN_CENTER, GFX_BLACK, TDIR_LTR);
        draw_button(lx + pw - px(90), y, px(90), bh, i18n_rtl() ? "\xE2\x80\xB9" : "\xE2\x80\xBA", BTN_PLAIN,
                    ACT_PAGE_NEXT, 0);
    } else {
        draw_button(m, y, w, bh, tr(S_ADD_WORD), BTN_OUTLINE, ACT_KEYWORD_ADD, 0);
    }
    y += bh + px(36);

    if (ex) {
        draw_exclude_example(y);
        return;
    }
    /* The two ways of showing suggestions. */
    int cgap = px(24), card_h = (ui_H - px(30) - y - cgap) / 2;
    draw_card(y, card_h, SUGGEST_HIGHLIGHT);
    draw_card(y + card_h + cgap, card_h, SUGGEST_TICK);
}

static void on_word(const char *text, void *ud)
{
    (void)ud;
    if (!text || !*text)
        return;
    if (store_words_count(kind) >= STORE_MAX_KEYWORDS) {
        ui_message(tr(S_WORDS_FULL));
        return;
    }
    if (!store_add_word(kind, text)) {
        /* Only spaces add nothing silently; a repeated word says so. */
        int blank = 1;
        for (const char *p = text; *p && blank; p++)
            blank = *p == ' ' || *p == '\t' || *p == '\n';
        if (!blank)
            ui_message(tr(S_WORD_EXISTS));
        return;
    }
    store_save_settings();
    count_pages();
    page = pages_n - 1; /* show the new word */
    ui_refresh_screen(0);
}

void keywords_add_word(const char *text) { on_word(text, NULL); }

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_KEYWORD_ADD:
        platform_text_input(tr(S_WORD_TITLE), "", 60, 0, on_word, NULL);
        break;
    case ACT_KEYWORD_REMOVE:
        store_remove_word(kind, param);
        store_save_settings();
        ui_refresh_screen(0);
        break;
    case ACT_SUGGEST_MODE:
        store_set_suggest_mode((suggest_mode_t)param);
        store_save_settings();
        ui_refresh_screen(0);
        break;
    case ACT_PAGE_PREV:
    case ACT_PAGE_NEXT: {
        int p = page + (a == ACT_PAGE_NEXT ? 1 : -1);
        if (p >= 0 && p < pages_n) {
            page = p;
            ui_refresh_screen(0);
        }
        break;
    }
    default:
        break;
    }
}

static void page_turn(int delta) { action(delta > 0 ? ACT_PAGE_NEXT : ACT_PAGE_PREV, 0); }

const screen_t screen_keywords = {enter, draw, action, page_turn};
