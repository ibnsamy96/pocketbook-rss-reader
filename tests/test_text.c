/* Text layout positions: source offsets of lines, hit testing, the spans of
 * a range (LTR, RTL, mixed), word bounds, justification and spacing.
 * Needs DejaVu Sans (fonts-dejavu-core). */
#include "check.h"
#include "gfx.h"
#include "i18n.h"
#include "text.h"

#include <stdio.h>
#include <string.h>

#define FONT "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
#define FONTB "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

static void test_ltr(void)
{
    const char *t = "Hello wonderful world\nSecond paragraph here";
    text_layout_t *l = text_layout(t, 30, TFONT_REGULAR, 2000, 0, TDIR_AUTO, 100);
    CHECK(l && text_layout_lines(l) == 2);
    CHECK(text_layout_source_len(l) == (int)strlen(t));
    CHECK(text_layout_line_start(l, 0) == 0 && text_layout_line_end(l, 0) == 21);
    CHECK(text_layout_line_start(l, 1) == 22);
    CHECK(text_layout_line_of(l, 25) == 1 && text_layout_line_of(l, 3) == 0);
    /* Hit: x 0 is the first char; far right is the last. */
    CHECK(text_layout_hit(l, 0, 0, 2000, TALIGN_LEFT) == 0);
    CHECK(text_layout_hit(l, 0, 1999, 2000, TALIGN_LEFT) == 20);
    /* The span of "wonderful" starts after "Hello " and hit inside it maps back. */
    int sp[8];
    int n = text_layout_range_rects(l, 0, 6, 15, 2000, TALIGN_LEFT, sp, 4);
    CHECK(n == 1 && sp[0] > 0 && sp[1] > sp[0]);
    int mid = (sp[0] + sp[1]) / 2;
    int c = text_layout_hit(l, 0, mid, 2000, TALIGN_LEFT);
    CHECK(c >= 6 && c < 15);
    int ws, we;
    text_layout_word_at(l, c, NULL, &ws, &we);
    CHECK(ws == 6 && we == 15);
    text_layout_word_at(l, 2, NULL, &ws, &we);
    CHECK(ws == 0 && we == 5);
    /* Right alignment shifts the spans and the hits the same way. */
    int sp2[8];
    CHECK(text_layout_range_rects(l, 0, 6, 15, 2000, TALIGN_RIGHT, sp2, 4) == 1 && sp2[0] > sp[0]);
    c = text_layout_hit(l, 0, (sp2[0] + sp2[1]) / 2, 2000, TALIGN_RIGHT);
    CHECK(c >= 6 && c < 15);
    text_layout_free(l);
}

/* A hyphen breaks a line only after 3 letters of its word. */
static void test_hyphen(void)
{
    const char *t = "What is Al-Saheefa? Short";
    int w = text_width("What is Al-", 30, TFONT_REGULAR) + 4;
    CHECK(w < text_width("What is Al-Saheefa?", 30, TFONT_REGULAR));
    text_layout_t *l = text_layout(t, 30, TFONT_REGULAR, w, 0, TDIR_AUTO, 100);
    CHECK(l && text_layout_lines(l) >= 2 && text_layout_line_start(l, 1) == 8); /* "Al-Saheefa?" whole */
    text_layout_free(l);
    t = "Extraordinary-length word";
    w = text_width("Extraordinary-", 30, TFONT_REGULAR) + 4;
    l = text_layout(t, 30, TFONT_REGULAR, w, 0, TDIR_AUTO, 100);
    CHECK(l && text_layout_lines(l) >= 2 && text_layout_line_start(l, 1) == 14); /* long words still break */
    text_layout_free(l);
}

static void test_rtl(void)
{
    /* مرحبا بالعالم: two Arabic words, RTL. */
    const char *t = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 \xD8\xA8\xD8\xA7\xD9\x84\xD8\xB9\xD8\xA7\xD9\x84\xD9\x85";
    text_layout_t *l = text_layout(t, 30, TFONT_REGULAR, 1000, 0, TDIR_AUTO, 100);
    CHECK(l && text_layout_lines(l) == 1 && text_layout_line_rtl(l, 0));
    int sp[8];
    /* The first word (source 0..5) is on the right. */
    CHECK(text_layout_range_rects(l, 0, 0, 5, 1000, TALIGN_START, sp, 4) == 1);
    int sp2[8];
    CHECK(text_layout_range_rects(l, 0, 6, 13, 1000, TALIGN_START, sp2, 4) == 1);
    CHECK(sp[0] > sp2[1] - 2);
    CHECK(sp[1] <= 1000 + 1);
    int c = text_layout_hit(l, 0, (sp[0] + sp[1]) / 2, 1000, TALIGN_START);
    CHECK(c >= 0 && c < 5);
    int ws, we;
    text_layout_word_at(l, c, NULL, &ws, &we);
    CHECK(ws == 0 && we == 5);
    c = text_layout_hit(l, 0, (sp2[0] + sp2[1]) / 2, 1000, TALIGN_START);
    CHECK(c >= 6 && c < 13);
    text_layout_free(l);
}

static void test_mixed(void)
{
    /* Arabic sentence with an English word in it: a range across the
     * direction change gives two spans. "كلمة English هنا" */
    const char *t = "\xD9\x83\xD9\x84\xD9\x85\xD8\xA9 English \xD9\x87\xD9\x86\xD8\xA7";
    text_layout_t *l = text_layout(t, 30, TFONT_REGULAR, 1200, 0, TDIR_AUTO, 100);
    CHECK(l && text_layout_lines(l) == 1);
    int sp[8];
    /* "English" alone: one span; its hit maps inside. */
    int n = text_layout_range_rects(l, 0, 5, 12, 1200, TALIGN_START, sp, 4);
    CHECK(n == 1);
    int c = text_layout_hit(l, 0, sp[0] + 3, 1200, TALIGN_START);
    CHECK(c >= 5 && c < 12);
    /* The first Arabic word and "En": the Arabic word sits right of English
     * in an RTL line, "En" at the left end of English, so two spans. */
    n = text_layout_range_rects(l, 0, 0, 7, 1200, TALIGN_START, sp, 4);
    CHECK(n == 2);
    text_layout_free(l);
}

static void test_spacing(void)
{
    const char *t = "aaa bbb ccc ddd eee fff ggg hhh iii jjj kkk lll mmm nnn ooo ppp";
    text_layout_t *plain = text_layout(t, 30, TFONT_REGULAR, 400, 0, TDIR_AUTO, 100);
    text_opts_t o = {0, 0, 1};
    text_layout_t *just = text_layout_ex(t, 30, TFONT_REGULAR, 400, 0, TDIR_AUTO, 100, &o);
    CHECK(plain && just && text_layout_lines(plain) == text_layout_lines(just));
    /* A justified first line ends at the width: its last char is further right. */
    int a[4], b[4];
    int e0 = text_layout_line_end(plain, 0);
    CHECK(text_layout_range_rects(plain, 0, e0 - 1, e0, 400, TALIGN_LEFT, a, 2) == 1);
    CHECK(text_layout_range_rects(just, 0, e0 - 1, e0, 400, TALIGN_LEFT, b, 2) == 1);
    CHECK(b[1] > a[1] && b[1] >= 396 && b[1] <= 402);
    /* The last line is not stretched. */
    int last = text_layout_lines(plain) - 1, le = text_layout_line_end(plain, last);
    CHECK(text_layout_range_rects(plain, last, le - 1, le, 400, TALIGN_LEFT, a, 2) == 1);
    CHECK(text_layout_range_rects(just, last, le - 1, le, 400, TALIGN_LEFT, b, 2) == 1);
    CHECK(a[1] == b[1]);
    text_layout_free(plain);
    text_layout_free(just);
    /* Letter and word spacing make text wider; Arabic letters get no letter spacing. */
    text_opts_t sp = {10, 50, 0};
    int w0 = text_width("Hello world", 30, TFONT_REGULAR);
    text_layout_t *wide = text_layout_ex("Hello world", 30, TFONT_REGULAR, 5000, 0, TDIR_AUTO, 100, &sp);
    int r[4];
    CHECK(text_layout_range_rects(wide, 0, 10, 11, 5000, TALIGN_LEFT, r, 2) == 1 && r[1] > w0 + 20);
    text_layout_free(wide);
    const char *ar = "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7";
    int aw = text_width(ar, 30, TFONT_REGULAR);
    text_opts_t lsp = {10, 0, 0};
    text_layout_t *al = text_layout_ex(ar, 30, TFONT_REGULAR, 5000, 0, TDIR_AUTO, 100, &lsp);
    CHECK(text_layout_range_rects(al, 0, 0, 5, 5000, TALIGN_LEFT, r, 2) == 1 && r[1] - r[0] <= aw + 2);
    text_layout_free(al);
}

/* The printf conversions of s ("%d", "%s"...), in order, into out. */
static void conversions(const char *s, char *out, size_t n)
{
    size_t k = 0;
    for (; *s && k + 1 < n; s++) {
        if (*s != '%')
            continue;
        s++;
        if (*s == '%')
            continue;
        while (*s && strchr("0123456789.-+ l", *s))
            s++;
        if (!*s)
            break;
        out[k++] = *s;
    }
    out[k] = 0;
}

/* Every string has English and Arabic (except a few meant to stay as they
 * are), and both have the same printf conversions, so snprintf can't read a
 * missing or wrong argument. */
static void test_i18n(void)
{
    static const str_id same[] = {S_LANG_NAME_EN, S_LANG_NAME_AR, S_PAGE_OF, S_NO_ARABIC_FONT,
                                  S_NX_PDF,       S_NX_MD,        S_FMT_OPML, S_FMT_JSON};
    for (int i = 0; i < S_COUNT; i++) {
        i18n_set_lang(LANG_EN);
        const char *en = tr((str_id)i);
        i18n_set_lang(LANG_AR);
        const char *ar = tr((str_id)i);
        int allowed = 0;
        for (size_t k = 0; k < sizeof(same) / sizeof(same[0]); k++)
            allowed |= same[k] == i;
        if (!*en || (ar == en && !allowed))
            fprintf(stderr, "string %d: missing %s\n", i, *en ? "Arabic" : "English");
        CHECK(*en && (ar != en || allowed));
        char ce[32], ca[32];
        conversions(en, ce, sizeof(ce));
        conversions(ar, ca, sizeof(ca));
        if (strcmp(ce, ca))
            fprintf(stderr, "string %d: conversions differ: %s\n", i, en);
        CHECK(strcmp(ce, ca) == 0);
    }
    i18n_set_lang(LANG_EN);
}

int main(void)
{
    test_i18n();
    if (gfx_init(200, 200) || text_init() || text_set_fallback(FONT, FONTB)) {
        fprintf(stderr, "no DejaVu Sans: skipped\n");
        return 77;
    }
    text_set_font(NULL, NULL);
    test_ltr();
    test_hyphen();
    test_rtl();
    test_mixed();
    test_spacing();
    CHECK_DONE();
}
