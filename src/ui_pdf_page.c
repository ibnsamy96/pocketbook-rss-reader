/* PDF export > Header, footer and highlights: what an article PDF's header
 * (from page 2) and footer show, and whether it shows the article's
 * highlights, with or without their notes. Each change is saved at once. */
#include "store.h"
#include "ui_internal.h"

#include <stdio.h>
#include <string.h>

static const int head_bits[3] = {PDF_HEAD_TITLE, PDF_HEAD_SOURCE, PDF_HEAD_DATE};
static const str_id head_names[3] = {S_HF_TITLE, S_HF_SOURCE, S_HF_DATE};
static const int foot_bits[4] = {PDF_FOOT_PAGE, PDF_FOOT_APP, PDF_FOOT_SITE, PDF_FOOT_DATE};
static const str_id foot_names[4] = {S_HF_PAGE, S_HF_APP, S_HF_SITE, S_HF_EXPORTED};
static const str_id hl_names[3] = {S_HL_OFF, S_HL_SHOW, S_HL_NOTES};
static const str_id hl_hints[3] = {S_HL_OFF_HINT, S_HL_SHOW_HINT, S_HL_NOTES_HINT};

/* "Header: Article title, Source" from the names of the bits that are on. */
static void parts_line(char *buf, size_t n, str_id fmt, int bits, const int *bit, const str_id *names, int count)
{
    char list[400] = "";
    for (int i = 0; i < count; i++) {
        size_t l = strlen(list);
        if ((bits & bit[i]) && l < sizeof(list))
            snprintf(list + l, sizeof(list) - l, "%s%s", l ? tr(S_LIST_SEP) : "", tr(names[i]));
    }
    snprintf(buf, n, tr(fmt), list[0] ? list : tr(S_NOTHING));
}

void pdf_page_summary(char *buf, size_t n)
{
    char head[500], foot[500];
    parts_line(head, sizeof(head), S_PDF_HEADER_SUM, store_pdf_header(), head_bits, head_names, 3);
    parts_line(foot, sizeof(foot), S_PDF_FOOTER_SUM, store_pdf_footer(), foot_bits, foot_names, 4);
    char hl[200];
    snprintf(hl, sizeof(hl), tr(S_PDF_HL_SUM), tr(hl_names[store_pdf_highlights()]));
    snprintf(buf, n, "%s\n%s\n%s", head, foot, hl);
}

static int label(const char *s, int y)
{
    const int m = px(48), w = ui_W - 2 * m;
    return text_draw_simple(s, FS.label, TFONT_BOLD, mx(m, w), y, w, 1, align_start(), GFX_DARK) + px(8);
}

static void draw(void)
{
    draw_header(tr(S_PDF_PAGE_TITLE), 1, NULL);
    const int m = px(40), w = ui_W - 2 * m;
    int y = px(116) + px(28);
    int head = store_pdf_header(), foot = store_pdf_footer(), hl = store_pdf_highlights();

    y += label(tr(S_PDF_HEADER), y);
    for (int i = 0; i < 3; i++)
        y += draw_check_row(y, tr(head_names[i]), (head & head_bits[i]) != 0, ACT_PDF_HEAD, head_bits[i]);
    y += px(30);
    y += label(tr(S_PDF_FOOTER), y);
    for (int i = 0; i < 4; i++)
        y += draw_check_row(y, tr(foot_names[i]), (foot & foot_bits[i]) != 0, ACT_PDF_FOOT, foot_bits[i]);
    y += px(30);
    y += label(tr(S_PDF_HIGHLIGHTS), y) + px(6);
    y += draw_segmented(y, hl_names, 3, hl, ACT_PDF_HL) + px(20);
    text_draw_simple(tr(hl_hints[hl]), FS.small + px(1), TFONT_REGULAR, mx(m, w), y, w, 3, align_start(), GFX_DARK);
}

static void action(action_t a, int param)
{
    int head = store_pdf_header(), foot = store_pdf_footer(), hl = store_pdf_highlights();
    if (a == ACT_PDF_HEAD)
        head ^= param;
    else if (a == ACT_PDF_FOOT)
        foot ^= param;
    else if (a == ACT_PDF_HL)
        hl = param;
    else
        return;
    store_set_pdf_page(head, foot, hl);
    store_save_settings();
    ui_refresh_screen(0);
}

const screen_t screen_pdf_page = {NULL, draw, action, NULL};
