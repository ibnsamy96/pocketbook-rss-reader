/* Licenses (About & help → Licenses): the app's license and those of the
 * parts and fonts it is built from. The texts are files in the app's
 * licenses/ folder; they have no extension, so the reader's Library never
 * lists them, and they are only readable here.
 *
 * A text is reflowed for the screen: lines wrapped at about 75 characters
 * are joined again, blank lines separate paragraphs, a line of = or -
 * becomes a rule, and a short line that starts a paragraph in capitals (or
 * follows a rule) becomes a bold heading. It is shown left to right (the
 * texts are English) in pages. */
#include "store.h"
#include "ui_internal.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    str_id title;     /* S_COUNT: use name */
    const char *name; /* shown as is (a font's name) */
    str_id summary;
    const char *file; /* in <data folder>/licenses/ */
} license_t;

static const license_t licenses[] = {
    {S_APP_NAME, NULL, S_LIC_APP_D, "LICENSE"},
    {S_LIC_PARTS, NULL, S_LIC_PARTS_D, "NOTICES"},
    {S_COUNT, "IBM Plex Sans Arabic", S_LIC_FONT_D, "OFL-IBM-Plex-Sans-Arabic"},
    {S_COUNT, "Literata", S_LIC_FONT_EN_D, "OFL-Literata"},
    {S_COUNT, "Rakkas", S_LIC_FONT_AR_D, "OFL-Rakkas"},
};
#define NLICENSES ((int)(sizeof(licenses) / sizeof(licenses[0])))

static const char *license_title(int i)
{
    return licenses[i].title == S_COUNT ? licenses[i].name : tr(licenses[i].title);
}

/* ---- the text: blocks of paragraphs and rules */

typedef struct {
    text_layout_t *l; /* NULL: a rule */
    int gap;          /* space before it, unless it starts a page */
} block_t;

typedef struct {
    int b, line;
} row_t;

static int current = -1;
static block_t *blocks;
static int nblocks;
static row_t *rows;
static int nrows;
static int *pfirst; /* first row of each page; pfirst[npages] = nrows */
static int npages, page, missing;

static void text_free(void)
{
    for (int i = 0; i < nblocks; i++)
        text_layout_free(blocks[i].l);
    free(blocks);
    free(rows);
    free(pfirst);
    blocks = NULL;
    rows = NULL;
    pfirst = NULL;
    nblocks = nrows = npages = page = 0;
}

static int is_rule(const char *s, size_t n)
{
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '=' || s[i] == '-' || s[i] == '_' || s[i] == '*')
            k++;
        else if (s[i] != ' ' && s[i] != '\t')
            return 0;
    }
    return k >= 5;
}

/* A short line in capitals: "PREAMBLE", "GNU LESSER GENERAL PUBLIC LICENSE". */
static int is_caps(const char *s, size_t n)
{
    int letters = 0;
    if (n > 48)
        return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (islower(c))
            return 0;
        letters += isupper(c) != 0;
    }
    return letters >= 4;
}

/* "- x", "* x", "1. x", "1) x", "a) x", "(a) x": an item that starts its own line. */
static int is_item(const char *s, size_t n)
{
    if (n >= 2 && (s[0] == '-' || s[0] == '*') && s[1] == ' ')
        return 1;
    size_t i = 0;
    if (i < n && s[i] == '(')
        i++;
    size_t start = i;
    while (i < n && (isdigit((unsigned char)s[i]) || (i - start < 1 && islower((unsigned char)s[i]))))
        i++;
    return i > start && i + 1 < n && (s[i] == '.' || s[i] == ')') && s[i + 1] == ' ';
}

static void add_block(text_layout_t *l, int gap)
{
    block_t *n = realloc(blocks, sizeof(block_t) * (size_t)(nblocks + 1));
    if (!n) {
        text_layout_free(l);
        return;
    }
    blocks = n;
    blocks[nblocks++] = (block_t){l, gap};
}

static void add_text_block(const char *text, size_t len, font_style_t style, int gap)
{
    char *t = xstrndup(text, len);
    if (!t)
        return;
    const int w = ui_W - 2 * px(48);
    text_layout_t *l = text_layout(t, FS.summary, style, w, 0, TDIR_LTR, 115);
    free(t);
    if (!l)
        return;
    if (text_layout_lines(l) == 0) {
        text_layout_free(l);
        return;
    }
    add_block(l, gap);
}

/* Splits the file into blocks (see the top of the file). */
static void build(const char *src)
{
    const int para_gap = px(22), rule_gap = px(10);
    char *buf = malloc(strlen(src) + 1);
    if (!buf)
        return;
    size_t blen = 0;
    int after_rule = 1, in_para = 0, prev_len = 0;
    const char *p = src;
    /* Ends the paragraph collected in buf. */
#define FLUSH(style)                                                              \
    do {                                                                          \
        if (blen) {                                                               \
            add_text_block(buf, blen, (style), nblocks ? para_gap : 0);           \
            blen = 0;                                                             \
        }                                                                         \
        in_para = 0;                                                              \
    } while (0)
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        const char *next = e ? e + 1 : p + n;
        /* trim the line */
        const char *s = p;
        size_t m = n;
        while (m && (*s == ' ' || *s == '\t')) {
            s++;
            m--;
        }
        while (m && (s[m - 1] == ' ' || s[m - 1] == '\t' || s[m - 1] == '\r'))
            m--;
        if (m == 0) {
            FLUSH(TFONT_REGULAR);
        } else if (is_rule(s, m)) {
            FLUSH(TFONT_REGULAR);
            if (nblocks && blocks[nblocks - 1].l) /* never two rules in a row */
                add_block(NULL, rule_gap);
            after_rule = 1;
        } else if (!in_para && (is_caps(s, m) || (after_rule && m < 60))) {
            add_text_block(s, m, TFONT_BOLD, nblocks ? para_gap : 0);
            after_rule = 0;
        } else {
            if (in_para) {
                /* a wrapped line goes on; a short line or a new item breaks */
                buf[blen++] = prev_len >= 55 && !is_item(s, m) ? ' ' : '\n';
            }
            memcpy(buf + blen, s, m);
            blen += m;
            in_para = 1;
            after_rule = 0;
            prev_len = (int)n;
        }
        p = next;
    }
    FLUSH(TFONT_REGULAR);
#undef FLUSH
    free(buf);
}

static int rule_height(void) { return px(36); }

static int row_height(int r, int first)
{
    const block_t *b = &blocks[rows[r].b];
    int new_block = r == 0 || rows[r - 1].b != rows[r].b;
    int gap = first || !new_block ? 0 : b->gap;
    if (!b->l)
        return gap + rule_height();
    if (first || new_block)
        return gap + text_layout_height(b->l, rows[r].line, 1);
    return text_layout_line_height(b->l, rows[r].line);
}

static void area(int *top, int *bottom, int *pager_y, int *pager_h)
{
    *pager_h = px(104);
    *pager_y = ui_H - *pager_h;
    *top = px(116) + px(30);
    *bottom = *pager_y - px(16);
}

static void paginate(void)
{
    int top, bottom, py, ph;
    area(&top, &bottom, &py, &ph);
    const int avail = bottom - top;
    pfirst = malloc(sizeof(int) * (size_t)(nrows + 2));
    if (!pfirst)
        return;
    npages = 0;
    int r = 0;
    do {
        int start = r, h = 0;
        while (r < nrows) {
            int rh = row_height(r, r == start);
            if (h + rh > avail)
                break;
            h += rh;
            r++;
        }
        if (r == start && r < nrows)
            r++; /* taller than a page: never loop forever */
        /* a rule never ends a page: it goes to the top of the next one */
        if (r < nrows && r - 1 > start && !blocks[rows[r - 1].b].l)
            r--;
        pfirst[npages++] = start;
    } while (r < nrows);
    pfirst[npages] = nrows;
}

static void text_load(int i)
{
    text_free();
    missing = 0;
    char path[1200];
    snprintf(path, sizeof(path), "%s/licenses/%s", store_dir(), licenses[i].file);
    size_t len = 0;
    char *src = file_read(path, &len);
    if (!src || !len) {
        free(src);
        missing = 1;
        return;
    }
    build(src);
    free(src);
    int total = 0;
    for (int k = 0; k < nblocks; k++)
        total += blocks[k].l ? text_layout_lines(blocks[k].l) : 1;
    rows = calloc(total ? (size_t)total : 1, sizeof(row_t));
    for (int k = 0; rows && k < nblocks; k++) {
        int n = blocks[k].l ? text_layout_lines(blocks[k].l) : 1;
        for (int l = 0; l < n; l++)
            rows[nrows++] = (row_t){k, l};
    }
    paginate();
}

/* ---- the list */

static void list_enter(void)
{
    text_free(); /* back from a text */
    current = -1;
}

static void list_draw(void)
{
    draw_header(tr(S_LICENSES), 1, NULL);
    const int m = px(48), w = ui_W - 2 * m;
    int y = px(116) + px(34);
    y += text_draw_simple(tr(S_LICENSES_INTRO), FS.summary, TFONT_REGULAR, mx(m, w), y, w, 4, align_start(),
                          GFX_BLACK);
    y += px(30);
    const int rh = px(170);
    gfx_hline(0, y, ui_W, px(2), GFX_GRAY);
    for (int i = 0; i < NLICENSES; i++) {
        draw_nav_row(y, rh, -1, license_title(i), tr(licenses[i].summary), ACT_LICENSE_OPEN, i);
        y += rh;
    }
    y += px(30);
    text_draw_simple(tr(S_LIC_NOTE), FS.meta, TFONT_REGULAR, mx(m, w), y, w, 3, align_start(), GFX_DARK);
}

static void list_action(action_t a, int param)
{
    if (a == ACT_LICENSE_OPEN && param >= 0 && param < NLICENSES) {
        current = param;
        ui_goto(SCR_LICENSE);
    }
}

const screen_t screen_licenses = {list_enter, list_draw, list_action, NULL};

/* ---- one text */

static void text_enter(void)
{
    if (current >= 0 && current < NLICENSES)
        text_load(current);
}

static void text_draw_page(void)
{
    draw_header(current >= 0 ? license_title(current) : tr(S_LICENSES), 1, NULL);
    int top, bottom, py, ph;
    area(&top, &bottom, &py, &ph);
    const int m = px(48), w = ui_W - 2 * m;
    if (missing || npages == 0) {
        draw_centered_text(tr(S_LIC_MISSING), top, bottom - top, FS.summary, GFX_DARK);
        return;
    }
    if (page >= npages)
        page = npages - 1;
    int y = top;
    for (int r = pfirst[page]; r < pfirst[page + 1]; r++) {
        int rh = row_height(r, r == pfirst[page]);
        const block_t *b = &blocks[rows[r].b];
        if (b->l)
            text_draw(b->l, rows[r].line, 1, m, y + rh - text_layout_height(b->l, rows[r].line, 1), w,
                      TALIGN_LEFT, GFX_BLACK);
        else
            gfx_hline(m, y + rh - rule_height() / 2, w, px(2), GFX_GRAY);
        y += rh;
    }
    draw_pager(py, ph, page, npages);
}

static void text_page(int delta)
{
    int p = page + delta;
    if (p < 0 || p >= npages)
        return;
    page = p;
    ui_refresh_screen(0);
}

const screen_t screen_license = {text_enter, text_draw_page, NULL, text_page};

/* For the screenshots and checks (tests/ui_shots.c). */
int licenses_count(void) { return NLICENSES; }
int license_pages(void) { return missing ? 0 : npages; }
