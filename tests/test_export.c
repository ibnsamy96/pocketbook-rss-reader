/* PDF export of an article: with a header, a footer, its highlights and its
 * notes, and with none of them. Prints each PDF's path as "<name>=<path>";
 * run_export_test.sh then checks their text with pdftotext. */
#include "check.h"
#include "export.h"
#include "gfx.h"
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

    /* The preview draws any page and says how many there are. */
    export_opts_t o = {EXP_EREADER, THEME_CLASSIC, {NULL, NULL}, PDF_HEAD_ALL, PDF_FOOT_ALL, PDF_HL_NOTES};
    int pages = export_preview(en_index, &o, 1, 0, 0, 200, 200);
    CHECK(pages >= 3);
    CHECK(export_preview(en_index, &o, 99, 0, 0, 200, 200) == pages); /* past the end: the last page */
    CHECK(export_preview(store_article_count(), &o, 0, 0, 0, 200, 200) == -1);
    store_shutdown();
    CHECK_DONE();
}
