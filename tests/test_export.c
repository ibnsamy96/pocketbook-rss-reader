/* PDF export of an article: with a header, a footer, its highlights and its
 * notes, and with none of them. Prints each PDF's path as "<name>=<path>";
 * run_export_test.sh then checks their text with pdftotext. */
#include "brand.h"
#include "check.h"
#include "export.h"
#include "gfx.h"
#include "img.h"
#include "i18n.h"
#include "notes.h"
#include "store.h"
#include "text.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FONT "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
#define FONTB "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

static char dir[512];
const char *platform_storage_root(void) { return dir; }

static int cp_offset(const char *body, const char *at)
{
    int c = 0;
    for (const char *p = body; p < at; p++)
        c += ((unsigned char)*p & 0xC0) != 0x80;
    return c;
}

/* Highlights the first place `quote` is in the body; note may be NULL. */
static void highlight(const char *id, const char *body, const char *quote, const char *note)
{
    const char *at = strstr(body, quote);
    CHECK(at != NULL);
    if (!at)
        return;
    int s = cp_offset(body, at), e = cp_offset(body, at + strlen(quote));
    CHECK(notes_add(id, s, e, quote, note) >= 0);
}

static void add(const char *seed, const char *title, const char *src, const char *link, const char *body)
{
    article_t a;
    memset(&a, 0, sizeof(a));
    hash_hex(seed, a.id);
    a.source_url = "https://field-and-lab.example/en/rss.xml";
    a.source_name = (char *)src;
    a.title = (char *)title;
    a.link = (char *)link;
    a.summary = "";
    a.date = 1798848000; /* Sat 2 Jan 2027 */
    CHECK(store_add_article(&a, body) == 0);
}

/* A picture for an article: shapes drawn on the screen buffer, saved as a
 * PNG and stored as the article's picture. */
static void give_picture(const char *id)
{
    gfx_clear(GFX_WHITE);
    gfx_fill(0, 120, 200, 80, GFX_GRAY);
    gfx_circle(150, 50, 30, 0, GFX_DARK);
    gfx_triangle(10, 160, 80, 60, 150, 160, GFX_BLACK);
    char png[600];
    snprintf(png, sizeof(png), "%s/picture.png", dir);
    CHECK(gfx_save_png(png) == 0);
    size_t len;
    char *data = file_read(png, &len);
    CHECK(data && img_process(id, (const unsigned char *)data, len) == 0);
    free(data);
    store_set_has_image(id, 1);
}

static int progress_calls, progress_last = -1, progress_bad, progress_unseen;
/* Draws as the progress dialog does: the text must reach the screen (and
 * not the PDF being made). */
static void on_progress(int k, int n, void *ud)
{
    (void)ud;
    progress_calls++;
    progress_bad |= k != progress_last + 1 || n != 3;
    progress_last = k;
    gfx_fill(0, 0, 200, 40, GFX_WHITE);
    text_draw_simple("Article 1 of 3", 20, TFONT_REGULAR, 0, 0, 200, 1, TALIGN_LEFT, GFX_BLACK);
    uint8_t px[200 * 40];
    gfx_output_region(0, 0, 200, 40, px);
    int dark = 0;
    for (int i = 0; i < 200 * 40; i++)
        dark += px[i] < 128;
    progress_unseen |= dark == 0;
}

static void export_as(const char *name, int article, int header, int footer, int highlights)
{
    export_opts_t o = {EXP_EREADER, THEME_CLASSIC, {NULL, NULL}, header, footer, highlights};
    char out[1500];
    int rc = export_pdf(article, &o, out, sizeof(out));
    CHECK(rc == 0 && file_exists(out));
    printf("%s=%s\n", name, out);
}

int main(void)
{
    if (gfx_init(200, 200) || text_init() || text_set_fallback(FONT, FONTB)) {
        fprintf(stderr, "no DejaVu Sans: skipped\n");
        return 77;
    }
    text_set_font(NULL, NULL);
    /* The name's fonts, for the Front page cover's masthead. */
    CHECK(brand_load(SOURCE_DIR "/fonts/brand") == 0);
    snprintf(dir, sizeof(dir), "/tmp/pbrss-export-XXXXXX");
    if (!mkdtemp(dir))
        return 1;
    CHECK(store_init(dir) == 0);
    notes_load();

    /* Long enough for a few pages of the e-reader template. */
    char body[12000] = "";
    static const char *topics[] = {"the harbour wall", "the night ferry", "the fish market", "the lighthouse",
                                   "the old crane", "the tide tables", "the rowing club"};
    for (int i = 0; i < 14; i++) {
        size_t l = strlen(body);
        snprintf(body + l, sizeof(body) - l,
                 "%sParagraph %d is about %s. The morning light reached the water before it reached the "
                 "streets, and the first boats went out while the town was still quiet. People who live "
                 "here say you can tell the season by the sound of the gulls.",
                 i ? "\n" : "", i + 1, topics[i % 7]);
    }
    add("en", "A quiet morning at the harbour", "Field & Lab", "https://field-and-lab.example/en/harbour", body);
    char id_en[17], id_ar[17];
    hash_hex("en", id_en);
    hash_hex("ar", id_ar);
    highlight(id_en, body, "Paragraph 2 is about the night ferry", "Ask about the ferry times");
    highlight(id_en, body, "the first boats went out", NULL);
    highlight(id_en, body, "Paragraph 5 is about the old crane", "Photograph the crane");

    const char *ar = "يصل ضوء الصباح إلى الماء قبل أن يصل إلى الشوارع، وتخرج القوارب الأولى والمدينة ما زالت هادئة.\n"
                     "يقول أهل المدينة إنك تعرف الفصل من أصوات النوارس.";
    add("ar", "صباح هادئ في الميناء", "مختبر وحقل", "https://mukhtabar.example/ar/harbour", ar);
    highlight(id_ar, ar, "تخرج القوارب الأولى", "ملاحظة عن القوارب");

    int en_index = store_find_article(id_en), ar_index = store_find_article(id_ar);
    CHECK(en_index >= 0 && ar_index >= 0);
    export_as("full", en_index, PDF_HEAD_ALL, PDF_FOOT_ALL, PDF_HL_NOTES);
    export_as("plain", en_index, 0, PDF_FOOT_PAGE, PDF_HL_OFF);
    export_as("highlights", en_index, PDF_HEAD_TITLE, 0, PDF_HL_SHOW);
    export_as("arabic", ar_index, PDF_HEAD_ALL, PDF_FOOT_ALL, PDF_HL_NOTES);

    /* Books: the three articles (the third has a picture), each cover. */
    add("walk", "A walk along the canal", "Field & Lab", "https://field-and-lab.example/en/canal",
        "The towpath was quiet in the morning.\nHerons stood in the reeds and did not move.");
    char id_walk[17];
    hash_hex("walk", id_walk);
    give_picture(id_walk);
    int books[3] = {store_find_article(id_en), store_find_article(id_ar), store_find_article(id_walk)};
    CHECK(books[2] >= 0);
    export_book_t b = {"Harbour reading", COVER_FRONT, books, 3};
    CHECK(export_book_has_picture(&b) == 1);
    static const char *const cover_names[COVER_COUNT] = {"front", "frame", "block", "minimal", "pattern", "picture"};
    for (int c = 0; c < COVER_COUNT; c++) {
        export_opts_t bo = {c % 2 ? EXP_A4 : EXP_EREADER, c % THEME_COUNT, {NULL, NULL}, PDF_HEAD_ALL,
                            PDF_FOOT_PAGE | PDF_FOOT_APP, PDF_HL_NOTES};
        b.cover = c;
        progress_calls = 0;
        progress_last = -1;
        char out[1500];
        int rc = export_book(&b, &bo, on_progress, NULL, out, sizeof(out));
        CHECK(rc == 0 && file_exists(out));
        CHECK(progress_calls == 3 && !progress_bad && !progress_unseen);
        printf("book_%s=%s\n", cover_names[c], out);
    }
    /* An Arabic name, in the Arabic interface. */
    i18n_set_lang(LANG_AR);
    export_book_t ab = {"قراءات الميناء", COVER_FRAME, books, 3};
    export_opts_t ao = export_saved_opts();
    char aout[1500];
    CHECK(export_book(&ab, &ao, NULL, NULL, aout, sizeof(aout)) == 0);
    printf("book_arabic=%s\n", aout);
    i18n_set_lang(LANG_EN);
    /* The same name again: a new file, not over the first. */
    b.cover = COVER_MINIMAL;
    char again[1500];
    CHECK(export_book(&b, &ao, NULL, NULL, again, sizeof(again)) == 0 && strstr(again, "Harbour reading (7).pdf") &&
          file_exists(again));
    printf("book_again=%s\n", again);
    /* No articles: nothing written. */
    export_book_t none = {"Nothing", COVER_FRONT, books, 0};
    CHECK(export_book(&none, &ao, NULL, NULL, again, sizeof(again)) == -1);

    /* The preview draws any page and says how many there are (the book's
     * third article moved the indexes). */
    en_index = store_find_article(id_en);
    export_opts_t o = {EXP_EREADER, THEME_CLASSIC, {NULL, NULL}, PDF_HEAD_ALL, PDF_FOOT_ALL, PDF_HL_NOTES};
    int pages = export_preview(en_index, &o, 1, 0, 0, 200, 200);
    CHECK(pages >= 3);
    CHECK(export_preview(en_index, &o, 99, 0, 0, 200, 200) == pages); /* past the end: the last page */
    CHECK(export_preview(store_article_count(), &o, 0, 0, 0, 200, 200) == -1);
    store_shutdown();
    CHECK_DONE();
}
