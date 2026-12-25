#include "charset.h"
#include "check.h"
#include "feed.h"
#include "html.h"
#include "sync.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

static int load(const char *name, feed_t *f, const char *base)
{
    char path[256];
    snprintf(path, sizeof(path), "tests/data/%s", name);
    size_t len;
    char *d = file_read(path, &len);
    if (!d) {
        fprintf(stderr, "missing %s (run from the repo root)\n", path);
        memset(f, 0, sizeof(*f));
        return -2;
    }
    int rc = feed_parse(d, len, base, f);
    free(d);
    return rc;
}

static void test_dates(void)
{
    CHECK(feed_parse_date("Sun, 20 Dec 2026 18:27:00 GMT") == 1797791220);
    CHECK(feed_parse_date("20 Dec 2026 18:27:00 +0000") == 1797791220);
    CHECK(feed_parse_date("Sun, 20 Dec 2026 21:27:00 +0300") == 1797791220);
    CHECK(feed_parse_date("Sun, 20 Dec 2026 13:27:00 EST") == 1797791220);
    CHECK(feed_parse_date("Sun, 20 Dec 26 18:27 GMT") == 1797791220);
    CHECK(feed_parse_date("2026-12-20T18:27:00Z") == 1797791220);
    CHECK(feed_parse_date("2026-12-20T21:27:00+03:00") == 1797791220);
    CHECK(feed_parse_date("2026-12-20T18:27:00.123456Z") == 1797791220);
    CHECK(feed_parse_date("2026-12-20") == 1797724800);
    CHECK(feed_parse_date("garbage") == 0);
    CHECK(feed_parse_date("") == 0);
    CHECK(feed_parse_date(NULL) == 0);
}

static void test_rss_ar(void)
{
    feed_t f;
    CHECK(load("rss_ar.xml", &f, "https://news.example.com/feed") == 0);
    CHECK_STR(f.title, "أخبار تجريبية");
    CHECK(f.nitems == 3);
    if (f.nitems < 3)
        goto out;
    feed_item_t *a = &f.items[0];
    CHECK_STR(a->title, "افتتاح مكتبة جديدة في القاهرة & الإسكندرية");
    CHECK_STR(a->link, "https://news.example.com/2026/library");
    CHECK_STR(a->guid, "lib-001");
    CHECK_STR(a->image_url, "https://img.example.com/lib.jpg"); /* media:content beats thumbnail */
    CHECK(a->date == 1797791220);
    char *t = html_to_text(a->content, strlen(a->content));
    CHECK_STR(t, "الفقرة الأولى من المقال الكامل.\nالفقرة الثانية مع رقم 2026 وكلمة English.");
    free(t);

    feed_item_t *b = &f.items[1];
    CHECK_STR(b->link, "https://news.example.com/2026/relative-link");
    CHECK_STR(b->image_url, "https://news.example.com/images/a.png"); /* from description HTML */
    CHECK(b->date == 1797660900);
    CHECK(b->content == NULL);

    feed_item_t *c = &f.items[2];
    CHECK_STR(c->link, "https://news.example.com/2026/guid-as-link");
    CHECK_STR(c->image_url, "https://img.example.com/enc.jpg");
    CHECK(c->date == 0);
out:
    feed_free(&f);
}

static void test_atom(void)
{
    feed_t f;
    CHECK(load("atom.xml", &f, "https://ex.com/") == 0);
    CHECK_STR(f.title, "Example Atom");
    CHECK(f.nitems == 2);
    if (f.nitems < 2)
        goto out;
    CHECK_STR(f.items[0].title, "Tom & Jerry\xE2\x80\x99s day");
    CHECK_STR(f.items[0].link, "https://ex.com/post/1");
    CHECK_STR(f.items[0].image_url, "https://ex.com/pic.png");
    CHECK(f.items[0].date == feed_parse_date("2026-12-17T13:30:00.123Z"));
    char *t = html_to_text(f.items[0].content, strlen(f.items[0].content));
    CHECK_STR(t, "First <para>.\nSecond para.");
    free(t);
    CHECK_STR(f.items[1].link, "https://ex.com/post/2");
    CHECK(f.items[1].date == feed_parse_date("2026-12-16T00:00:00Z"));
    t = html_to_text(f.items[1].content, strlen(f.items[1].content));
    CHECK_STR(t, "HTML & escaped");
    free(t);
out:
    feed_free(&f);
}

static void test_rdf(void)
{
    feed_t f;
    CHECK(load("rdf.xml", &f, NULL) == 0);
    CHECK(f.nitems == 1);
    if (f.nitems == 1) {
        CHECK_STR(f.items[0].title, "عنوان RDF");
        CHECK_STR(f.items[0].summary, "وصف المقال");
        CHECK(f.items[0].date == feed_parse_date("2026-12-20T20:43:00Z"));
    }
    feed_free(&f);
}

static void test_broken_and_encodings(void)
{
    feed_t f;
    CHECK(load("broken.xml", &f, NULL) == 0);
    CHECK(f.nitems == 3); /* the truncated last item is kept */
    if (f.nitems >= 2) {
        CHECK_STR(f.items[0].title, "Fish & Chips \xE2\x80\xA6 AT&T");
        CHECK_STR(f.items[0].summary, "A \xE2\x80\x94 B \xC2\xA9 \xEF\xBF\xBD C");
        CHECK_STR(f.items[1].link, "https://b.com/2");
    }
    feed_free(&f);

    CHECK(load("cp1256.xml", &f, NULL) == 0);
    CHECK(f.nitems == 1);
    if (f.nitems == 1) {
        CHECK_STR(f.items[0].title, "عنوان بترميز ويندوز");
        CHECK_STR(f.items[0].summary, "نص عربي، وعلامات “اقتباس”.");
    }
    CHECK_STR(f.title, "موقع قديم");
    feed_free(&f);

    /* Not a feed at all. */
    CHECK(feed_parse("<html><body>hi</body></html>", 28, NULL, &f) == -1);
    feed_free(&f);
    CHECK(feed_parse("", 0, NULL, &f) == -1);
    feed_free(&f);
}

static void test_html(void)
{
    const char *h1 = "<p>Hello&nbsp;<b>world</b></p><br>Line&#x21;  two<ul><li>one</li><li>two</li></ul>";
    char *t = html_to_text(h1, strlen(h1));
    CHECK_STR(t, "Hello world\nLine! two\n\xE2\x80\xA2 one\n\xE2\x80\xA2 two");
    free(t);
    t = html_clean_inline("  Tom &amp; <i>Jerry</i>\n &#8211; 1 ");
    CHECK_STR(t, "Tom & Jerry \xE2\x80\x93 1");
    free(t);
    {
        const char *h = "<p><time datetime=\"2026-12-21\">21 Dec 2026</time><span><span aria-hidden=\"true\">"
                        "</span></span><span>Updated: <time>22 Dec</time>.</span></p>";
        char *d = html_to_text(h, strlen(h));
        CHECK(d && strstr(d, "2026 Updated") && strstr(d, "22 Dec."));
        free(d);
    }
    t = html_to_text("a < b and 3<4", 13);
    CHECK_STR(t, "a < b and 3<4");
    free(t);

    size_t len;
    char *raw = file_read("tests/data/page_cp1256.html", &len);
    CHECK(raw != NULL);
    if (!raw)
        return;
    char cs[32] = "";
    CHECK(charset_sniff(raw, len, cs, sizeof(cs)) == 1);
    CHECK_STR(cs, "windows-1256");
    size_t ulen;
    char *html = charset_to_utf8(raw, len, cs, &ulen);
    char *img = html_find_image(html, ulen, "https://site.example/news/1.html");
    CHECK_STR(img, "https://site.example/media/hero.jpg");
    char *art = html_extract_article(html, ulen);
    CHECK(strstr(art, "الفقرة الأولى من المقال") != NULL);
    CHECK(strstr(art, "الفقرة الثالثة") != NULL);
    CHECK(strstr(art, "\"اقتباس\" و& رمز ومرحبا بالأرقام") != NULL);
    CHECK(strstr(art, "\xE2\x80\xA2 عنصر أول") != NULL);
    CHECK(strstr(art, "إعلان") == NULL);
    CHECK(strstr(art, "ذو صلة") == NULL);
    CHECK(strstr(art, "روابط جانبية") == NULL);
    CHECK(strstr(art, "الرئيسية") == NULL);
    CHECK(strstr(art, "حقوق") == NULL);
    CHECK(strstr(art, "قصير") == NULL);
    free(art);
    free(img);
    free(html);
    free(raw);
}

static void test_article_text(void)
{
    /* Feed content long enough is used as is, minus a repeated headline. */
    strbuf b;
    sb_init(&b);
    sb_puts(&b, "<h1>عنوان  الخبر</h1>");
    for (int i = 0; i < 20; i++)
        sb_puts(&b, "<p>فقرة طويلة من نص المقال الكامل تتكرر لتجاوز الحد الأدنى.</p>");
    char *t = sync_article_text("عنوان الخبر", b.s, "<p>ملخص</p>", NULL, 0);
    CHECK(strncmp(t, "فقرة طويلة", strlen("فقرة طويلة")) == 0);
    free(t);
    sb_free(&b);

    /* Short content: the page text wins when it is longer. */
    const char *page = "<html><body><article><p>Byline</p><h1>Big Title</h1>"
                       "<p>This is a long enough paragraph of the real article body to be kept by the extractor, "
                       "and it goes on for a while so the article is longer than four hundred characters in total "
                       "which is the threshold for trusting the article element as the main content block.</p>"
                       "<p>Second paragraph with more words to make sure that the extracted article body is long "
                       "enough to pass every threshold used by the extraction code in this program.</p>"
                       "</article></body></html>";
    t = sync_article_text("Big Title", "<p>teaser</p>", "<p>summary</p>", page, strlen(page));
    CHECK(strstr(t, "Big Title") == NULL);
    CHECK(strstr(t, "This is a long enough paragraph") != NULL);
    free(t);

    /* Nothing but a summary. */
    t = sync_article_text("T", NULL, "<p>Only &amp; summary</p>", NULL, 0);
    CHECK_STR(t, "Only & summary");
    free(t);
    t = sync_article_text("T", NULL, NULL, NULL, 0);
    CHECK_STR(t, "");
    free(t);
}

static void test_images(void)
{
    const char *h = "<p>Intro paragraph text.</p>"
                    "<img src='/a.jpg'>"
                    "<p>Middle</p>"
                    "<img data-src='b.jpg' src='data:image/gif;base64,R0l'>"
                    "<img srcset='/s.jpg 320w, /m.jpg 1024w, /l.jpg 4000w'>"
                    "<img src='/tiny.png' width='16' height='16'>"
                    "<img src='data:image/png;base64,iVBOR'>"
                    "<img src='/a.jpg'>" /* again */
                    "<img srcset='/x1.jpg 1x, /x2.jpg 2x'>"
                    "<p>End</p>";
    char *t = html_to_text_imgs(h, strlen(h));
    char **urls = NULL;
    int n = html_take_images(&t, "https://site.example/news/1.html", 12, &urls);
    CHECK(n == 4);
    if (n == 4) {
        CHECK_STR(urls[0], "https://site.example/a.jpg");
        CHECK_STR(urls[1], "https://site.example/news/b.jpg");
        CHECK_STR(urls[2], "https://site.example/m.jpg");
        CHECK_STR(urls[3], "https://site.example/x2.jpg");
    }
    CHECK_STR(t, "Intro paragraph text.\n\x1E" "0\nMiddle\n\x1E" "1\n\x1E" "2\n\x1E" "3\nEnd");
    char *plain = html_strip_images(t);
    CHECK_STR(plain, "Intro paragraph text.\nMiddle\nEnd");
    CHECK(html_text_chars(t) == html_text_chars(plain));
    free(plain);
    for (int i = 0; i < n; i++)
        free(urls[i]);
    free(urls);
    free(t);
    /* Without _imgs, pictures leave no trace. */
    t = html_to_text(h, strlen(h));
    CHECK(strchr(t, '\x1E') == NULL);
    free(t);
    /* At most max pictures are kept. */
    t = html_to_text_imgs(h, strlen(h));
    n = html_take_images(&t, "https://site.example/", 2, &urls);
    CHECK(n == 2);
    for (int i = 0; i < n; i++)
        free(urls[i]);
    free(urls);
    free(t);
}

int main(void)
{
    test_article_text();
    test_dates();
    test_rss_ar();
    test_atom();
    test_rdf();
    test_broken_and_encodings();
    test_html();
    test_images();
    CHECK_DONE();
}
