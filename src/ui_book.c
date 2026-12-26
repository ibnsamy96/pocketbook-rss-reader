/* Make a book: the articles chosen in select mode as one PDF. The book's
 * name (typed, or one of a few suggestions), its cover (six designs, drawn
 * as cards), the article pages (the export screen's choices) and Make book,
 * with progress, then the Saved message. */
#include "export.h"
#include "fonts.h"
#include "icons.h"
#include "platform.h"
#include "store.h"
#include "tags.h"
#include "ui_internal.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static char (*ids)[17]; /* the articles, by id: indexes move when articles are added */
static int nids;
static char name[200];
#define MAX_SUGGEST 4
static char suggest[MAX_SUGGEST][200];
static int nsuggest;

static const str_id cover_names[COVER_COUNT] = {S_COVER_FRONT,   S_COVER_FRAME,   S_COVER_BLOCK,
                                                S_COVER_MINIMAL, S_COVER_PATTERN, S_COVER_PICTURE};

/* The articles that are still there, as indexes; returns how many. */
static int resolve(int *idx)
{
    int n = 0;
    for (int i = 0; i < nids; i++) {
        int k = store_find_article(ids[i]);
        if (k >= 0)
            idx[n++] = k;
    }
    return n;
}

static void add_suggestion(const char *s)
{
    if (!s || !*s || nsuggest == MAX_SUGGEST)
        return;
    for (int i = 0; i < nsuggest; i++)
        if (!strcmp(suggest[i], s))
            return;
    snprintf(suggest[nsuggest++], sizeof(suggest[0]), "%s", s);
}

/* Names to tap: a tag every article has, their one source, "Selected
 * articles" and "Reading, <this month>". */
static void make_suggestions(const int *idx, int n)
{
    nsuggest = 0;
    const article_t *a0 = n ? store_article(idx[0]) : NULL;
    for (int t = 0; a0 && t < a0->ntags; t++) {
        int all = 1;
        for (int k = 1; k < n && all; k++)
            all = store_article_has_tag(idx[k], a0->tags[t]);
        const tag_t *tag = all ? tags_by_id(a0->tags[t]) : NULL;
        if (tag)
            add_suggestion(tag->name);
    }
    int same_source = a0 && a0->source_name && *a0->source_name;
    for (int k = 1; k < n && same_source; k++) {
        const article_t *a = store_article(idx[k]);
        same_source = a && a->source_name && !strcmp(a->source_name, a0->source_name);
    }
    if (same_source)
        add_suggestion(a0->source_name);
    char month[200];
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    snprintf(month, sizeof(month), tr(S_BOOK_READING), tr_month_full(tm.tm_mon), tm.tm_year + 1900);
    add_suggestion(month);
    add_suggestion(tr(S_BOOK_SELECTED));
}

void book_open(const int *articles, int n)
{
    free(ids);
    ids = NULL;
    nids = 0;
    if (n <= 0 || !(ids = malloc(sizeof(*ids) * (size_t)n)))
        return;
    for (int i = 0; i < n; i++) {
        const article_t *a = store_article(articles[i]);
        if (a)
            memcpy(ids[nids++], a->id, 17);
    }
    make_suggestions(articles, n);
    snprintf(name, sizeof(name), "%s", nsuggest ? suggest[0] : tr(S_BOOK_SELECTED));
    ui_goto(SCR_BOOK);
}

static int label(const char *s, int y)
{
    const int m = px(40), w = ui_W - 2 * m;
    return text_draw_simple(s, FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_BLACK) + px(14);
}

/* The suggestions as small outlined buttons, wrapping; returns the height. */
static int chips(int y)
{
    const int m = px(40), gap = px(14), h = px(70), pad = px(24);
    int lx = m, rows = nsuggest ? 1 : 0;
    for (int i = 0; i < nsuggest; i++) {
        int w = text_width(suggest[i], FS.small + px(2), TFONT_REGULAR) + 2 * pad;
        if (w > ui_W - 2 * m)
            w = ui_W - 2 * m;
        if (lx > m && lx + w > ui_W - m) {
            lx = m;
            y += h + gap;
            rows++;
        }
        int x = mx(lx, w), cur = !strcmp(name, suggest[i]);
        gfx_fill(x, y, w, h, cur ? GFX_BLACK : GFX_WHITE);
        gfx_frame(x, y, w, h, px(2), cur ? GFX_BLACK : GFX_DARK);
        int lh = text_line_height(FS.small + px(2));
        text_draw_simple(suggest[i], FS.small + px(2), TFONT_REGULAR, x + pad, y + (h - lh) / 2, w - 2 * pad, 1,
                         TALIGN_CENTER, cur ? GFX_WHITE : GFX_BLACK);
        hit_add(x, y, w, h, ACT_BOOK_SUGGEST, i);
        lx += w + gap;
    }
    return rows ? rows * h + (rows - 1) * gap : 0;
}

static const char *font_label(void)
{
    const char *r = store_pdf_font_regular();
    if (!r || !*r) {
        static char autoname[160];
        snprintf(autoname, sizeof(autoname), tr(S_FONT_AUTO), fonts_auto_name());
        return autoname;
    }
    const char *fam = store_pdf_font_family();
    return fam && *fam ? fam : r;
}

static void draw(void)
{
    static const str_id tpl_names[EXP_TEMPLATE_COUNT] = {S_TPL_EREADER, S_TPL_A4, S_TPL_LARGE, S_TPL_TEXT};
    static const str_id theme_names[THEME_COUNT] = {S_THEME_CLASSIC, S_THEME_SEPIA, S_THEME_NIGHT, S_THEME_BLUE};
    int *idx = malloc(sizeof(int) * (size_t)(nids ? nids : 1));
    int n = idx ? resolve(idx) : 0;
    char count[64];
    tr_articles(n, count, sizeof(count));
    draw_header(tr(S_BOOK_TITLE), 1, count);
    const int m = px(40), bar_h = px(124), bar_y = ui_H - bar_h;
    int y = px(116) + px(26);

    /* The name: a field that opens the keyboard, then the suggestions. */
    y += label(tr(S_BOOK_NAME), y);
    const int fh = px(92), fw = ui_W - 2 * m, cs = px(40);
    gfx_frame(m, y, fw, fh, px(3), GFX_BLACK);
    int lh = text_line_height(FS.button), tw = fw - px(56) - cs - px(20);
    text_draw_simple(name, FS.button, TFONT_BOLD, mx(m + px(28), tw), y + (fh - lh) / 2, tw, 1, align_start(),
                     GFX_BLACK);
    icon_draw(ICON_PEN, mx(m + fw - px(28) - cs, cs), y + (fh - cs) / 2, cs, GFX_BLACK);
    hit_add(m, y, fw, fh, ACT_BOOK_NAME, 0);
    y += fh + px(18);
    y += chips(y) + px(30);

    /* The covers, three by two. */
    y += label(tr(S_BOOK_COVER), y);
    const int tile_h = tile_height_1() + text_line_height(FS.small + px(1)), gap = px(18), cols = 3;
    const int cw = (ui_W - 2 * m - (cols - 1) * gap) / cols;
    int ch = (bar_y - px(22) - tile_h - px(26) - y - gap) / 2;
    if (ch > px(330))
        ch = px(330);
    int lab = text_line_height(FS.small) + px(16);
    int xs[COVER_COUNT], ys[COVER_COUNT], cover = store_book_cover();
    for (int i = 0; i < COVER_COUNT; i++) {
        int lx = m + (i % cols) * (cw + gap);
        xs[i] = mx(lx, cw) + px(10);
        ys[i] = y + (i / cols) * (ch + gap) + px(10);
    }
    export_book_t b = {name, cover, idx, n};
    export_opts_t o = export_saved_opts();
    if (n > 0 && ch > lab + px(60))
        export_cover_previews(&b, &o, xs, ys, cw - px(20), ch - lab - px(14));
    for (int i = 0; i < COVER_COUNT; i++) {
        int lx = m + (i % cols) * (cw + gap), x = mx(lx, cw), cy = y + (i / cols) * (ch + gap);
        text_draw_simple(tr(cover_names[i]), FS.small, i == cover ? TFONT_BOLD : TFONT_REGULAR, x + px(6),
                         cy + ch - lab + px(4), cw - px(12), 1, TALIGN_CENTER, GFX_BLACK);
        gfx_frame(x, cy, cw, ch, i == cover ? px(6) : px(2), i == cover ? GFX_BLACK : GFX_GRAY);
        hit_add(x, cy, cw, ch, ACT_BOOK_COVER, i);
    }
    y += 2 * ch + gap + px(26);

    /* The article pages: the export screen's choices. */
    char value[600];
    snprintf(value, sizeof(value), "%s  \xC2\xB7  %s  \xC2\xB7  %s", tr(tpl_names[store_pdf_template() % 4]),
             tr(theme_names[store_pdf_theme() % 4]), font_label());
    char sum[1200];
    pdf_page_summary(sum, sizeof(sum));
    char *hl = strrchr(sum, '\n'); /* its last line: the highlights */
    size_t vl = strlen(value);
    if (hl && vl < sizeof(value))
        snprintf(value + vl, sizeof(value) - vl, "\n%s", hl + 1);
    draw_link_tile(m, y, ui_W - 2 * m, tile_h, tr(S_BOOK_PAGES), value, ACT_BOOK_PAGES);

    gfx_hline(0, bar_y, ui_W, px(4), GFX_BLACK);
    draw_button(m, bar_y + px(16), ui_W - 2 * m, bar_h - px(32), tr(S_BOOK_MAKE), BTN_FILLED, ACT_BOOK_MAKE, 0);
    free(idx);
}

static void on_name(const char *text, void *ud)
{
    (void)ud;
    if (text) {
        char t[sizeof(name)];
        snprintf(t, sizeof(t), "%s", text);
        str_trim(t);
        if (*t)
            snprintf(name, sizeof(name), "%s", t);
    }
    ui_refresh_screen(0);
}

static char saved_path[1500];

static void open_saved(int yes, void *ud)
{
    (void)ud;
    if (yes && platform_open_file(saved_path) != 0)
        ui_message(tr(S_PDF_OPEN_FAILED));
}

static void on_progress(int k, int n, void *ud)
{
    (void)ud;
    char line[128];
    snprintf(line, sizeof(line), tr(S_BOOK_PROGRESS), k + 1, n);
    ui_progress(tr(S_BOOK_TITLE), line, k, n);
}

static void make_book(void)
{
    int *idx = malloc(sizeof(int) * (size_t)(nids ? nids : 1));
    int n = idx ? resolve(idx) : 0;
    if (n == 0) {
        free(idx);
        ui_message(tr(S_SELECT_ARTICLES_FIRST));
        return;
    }
    export_book_t b = {name, store_book_cover(), idx, n};
    export_opts_t o = export_saved_opts();
    ui_progress(tr(S_BOOK_TITLE), tr(S_EXPORTING), 0, n);
    int rc = export_book(&b, &o, on_progress, NULL, saved_path, sizeof(saved_path));
    free(idx);
    if (rc < 0) {
        ui_message(tr(S_BOOK_FAILED));
        return;
    }
    platform_library_scan();
    const char *file = strrchr(saved_path, '/');
    char msg[2048];
    snprintf(msg, sizeof(msg), tr(S_PDF_SAVED), file ? file + 1 : saved_path);
    size_t l = strlen(msg);
    if (rc == 1 && l < sizeof(msg))
        l += snprintf(msg + l, sizeof(msg) - l, "\n\n%s", tr(S_PDF_FONT_FALLBACK));
    if (l < sizeof(msg))
        snprintf(msg + l, sizeof(msg) - l, "\n\n%s", tr(S_PDF_LIBRARY_NOTE));
    ui_choice(msg, tr(S_CLOSE), tr(S_PDF_OPEN), open_saved, NULL);
}

static void action(action_t a, int param)
{
    switch (a) {
    case ACT_BOOK_NAME:
        platform_text_input(tr(S_BOOK_NAME), name, (int)sizeof(name) - 1, 0, on_name, NULL);
        break;
    case ACT_BOOK_SUGGEST:
        if (param >= 0 && param < nsuggest) {
            snprintf(name, sizeof(name), "%s", suggest[param]);
            ui_refresh_screen(0);
        }
        break;
    case ACT_BOOK_COVER: {
        if (param < 0 || param >= COVER_COUNT)
            break;
        store_set_book_cover(param);
        store_save_settings();
        ui_refresh_screen(0);
        int *idx = malloc(sizeof(int) * (size_t)(nids ? nids : 1));
        int n = idx ? resolve(idx) : 0;
        export_book_t b = {name, param, idx, n};
        if (param == COVER_PICTURE && !export_book_has_picture(&b))
            ui_message(tr(S_BOOK_PICTURE_NONE));
        free(idx);
        break;
    }
    case ACT_BOOK_PAGES: {
        int k = nids ? store_find_article(ids[0]) : -1;
        if (k >= 0)
            export_open_for_book(k);
        break;
    }
    case ACT_BOOK_MAKE:
        make_book();
        break;
    default:
        break;
    }
}

const screen_t screen_book = {NULL, draw, action, NULL};
