/* Sources files: the app's JSON and OPML, read and written (src/srcfile.c). */
#include "check.h"
#include "srcfile.h"

#include <stdlib.h>
#include <string.h>

static void test_json(void)
{
    const char *doc = "\xEF\xBB\xBF{\"sources\":["
                      "{\"name\":\" A \",\"url\":\" https://a.com/rss \",\"tag\":\"Tech\",\"max\":30,\"disabled\":true},"
                      "{\"url\":\"https://www.b.com/feed\"},"
                      "{\"url\":\"bad\"},"
                      "{},"
                      "\"text\","
                      "{\"name\":\"Again\",\"url\":\"https://A.com/rss/\"},"
                      "{\"name\":\"C\",\"url\":\"https://c.com/rss\",\"tag\":5,\"max\":-3},"
                      "{\"name\":\"D\",\"url\":\"https://d.com/rss\",\"tag\":\"tech\",\"max\":1e12}]}";
    srcfile_t f;
    CHECK(srcfile_read_json(doc, strlen(doc), &f) == 4);
    CHECK(f.total == 8);
    CHECK_STR(f.items[0].name, "A");
    CHECK_STR(f.items[0].url, "https://a.com/rss");
    CHECK_STR(f.items[0].folder, "Tech");
    CHECK(f.items[0].max == 30 && f.items[0].disabled == 1);
    CHECK_STR(f.items[1].name, "b.com"); /* no name: the host */
    CHECK(f.items[1].folder == NULL && f.items[1].max == 0 && f.items[1].disabled == 0);
    CHECK(f.items[2].folder == NULL); /* a tag id from sources.json means nothing elsewhere */
    CHECK(f.items[2].max == 0);
    CHECK(f.items[3].max == 1000000);
    CHECK(f.nfolders == 1); /* Tech and tech */
    srcfile_free(&f);

    CHECK(srcfile_read_json("nope", 4, &f) == -1);
    CHECK(srcfile_read_json("{\"feeds\":[]}", 12, &f) == -1);
    CHECK(srcfile_read_json(NULL, 0, &f) == -1);
    CHECK(srcfile_read_json("{\"sources\":[]}", 14, &f) == 0);
    CHECK(f.total == 0);
    srcfile_free(&f);
}

static const char *OPML = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                          "<opml version=\"2.0\"><head><title>Mine</title></head><body>\n"
                          "<outline text=\"Top\" type=\"rss\" xmlUrl=\"https://top.com/rss\"/>\n"
                          "<outline text=\"Tech\" title=\"Tech\">\n"
                          "  <outline title=\"Ars &amp; Co\" text=\"not this\" xmlUrl=\"https://ars.com/feed\"/>\n"
                          "  <outline text=\"Deep\">\n"
                          "    <outline xmlUrl=\"https://www.deep.com/rss\"/>\n"
                          "    <outline><outline text=\"Deeper, no name around\" xmlUrl=\"https://n.com/rss\"/></outline>\n"
                          "  </outline>\n"
                          "  <outline text=\"A folder without feeds\"/>\n"
                          "  <outline text=\"Bad\" xmlUrl=\"ftp://bad\"/>\n"
                          "  <outline text=\"Empty\" xmlUrl=\"\"/>\n"
                          "</outline>\n"
                          "<outline text=\"أخبار\"><outline text=\"الجزيرة\" xmlurl=\"https://aljazeera.net/rss\"/></outline>\n"
                          "<outline text=\"Dup\" xmlUrl=\"https://TOP.com/rss/\"/>\n"
                          "<outline text=\"Caf&eacute; R&D&nbsp;!\" xmlUrl=\"https://cafe.com/rss?a=1&amp;b=2\"/>\n"
                          "</body></opml>\n";

static void test_opml_read(void)
{
    srcfile_t f;
    CHECK(srcfile_read_opml(OPML, strlen(OPML), &f) == 6);
    CHECK(f.total == 9);
    CHECK_STR(f.items[0].name, "Top");
    CHECK(f.items[0].folder == NULL);
    CHECK_STR(f.items[1].name, "Ars & Co"); /* the title before the text */
    CHECK_STR(f.items[1].folder, "Tech");
    CHECK_STR(f.items[2].name, "deep.com");
    CHECK_STR(f.items[2].folder, "Deep"); /* the nearest folder */
    CHECK_STR(f.items[3].folder, "Deep"); /* past an outline with no name */
    CHECK_STR(f.items[4].name, "الجزيرة");
    CHECK_STR(f.items[4].folder, "أخبار");
    CHECK_STR(f.items[5].url, "https://cafe.com/rss?a=1&b=2");
    CHECK(strncmp(f.items[5].name, "Caf\xC3\xA9 R&D", 9) == 0); /* HTML entity, bare & */
    CHECK(f.nfolders == 3);
    for (int i = 0; i < f.n; i++)
        CHECK(f.items[i].max == 0 && f.items[i].disabled == 0);
    srcfile_free(&f);

    /* Not OPML. */
    CHECK(srcfile_read_opml("<rss><channel/></rss>", 21, &f) == -1);
    CHECK(f.n == 0 && f.items == NULL);
    CHECK(srcfile_read_opml("garbage", 7, &f) == -1);
    CHECK(srcfile_read_opml("", 0, &f) == -1);
    CHECK(srcfile_read_opml(NULL, 0, &f) == -1);

    /* An Arabic name in windows-1256. */
    const char *w = "<?xml version=\"1.0\" encoding=\"windows-1256\"?><opml><body>"
                    "<outline text=\"\xC7\xE1\xCC\xD2\xED\xD1\xC9\" xmlUrl=\"https://x.com/rss\"/></body></opml>";
    CHECK(srcfile_read_opml(w, strlen(w), &f) == 1);
    CHECK_STR(f.items[0].name, "الجزيرة");
    srcfile_free(&f);

    /* Cut off: the feeds before the error stay. */
    const char *cut = "<opml><body><outline text=\"One\" xmlUrl=\"https://one.com/rss\"/><outline text=\"Two\" xmlU";
    CHECK(srcfile_read_opml(cut, strlen(cut), &f) == 1);
    CHECK_STR(f.items[0].name, "One");
    srcfile_free(&f);
}

static void test_write(void)
{
    srcfile_t f;
    memset(&f, 0, sizeof(f));
    CHECK(srcfile_add(&f, "A \"quoted\" <b> & co", "https://a.com/rss", NULL, 0, 0) == 0);
    CHECK(srcfile_add(&f, "B", "https://b.com/rss", "Tech", 1, 40) == 0);
    CHECK(srcfile_add(&f, "", "https://www.c.com/rss", NULL, 0, 0) == 0);
    CHECK(srcfile_add(&f, "D", "https://d.com/rss", "Tech", 0, 0) == 0);
    CHECK(srcfile_add(&f, "E\nline", "https://e.com/rss", "علوم", 0, 0) == 0);
    CHECK(srcfile_add(&f, "B again", "https://B.com/rss/", NULL, 0, 0) == 1);
    CHECK(srcfile_add(&f, "Bad", "nope", NULL, 0, 0) == -1);
    CHECK(f.n == 5);
    CHECK_STR(f.items[2].name, "c.com");
    CHECK_STR(f.items[4].name, "E line");

    /* JSON keeps everything. */
    char *json = srcfile_write_json(&f);
    CHECK(json != NULL);
    srcfile_t j;
    CHECK(srcfile_read_json(json, strlen(json), &j) == 5);
    for (int i = 0; i < 5 && j.n == 5; i++) {
        CHECK_STR(j.items[i].name, f.items[i].name);
        CHECK_STR(j.items[i].url, f.items[i].url);
        CHECK((j.items[i].folder == NULL) == (f.items[i].folder == NULL));
        if (f.items[i].folder)
            CHECK_STR(j.items[i].folder, f.items[i].folder);
        CHECK(j.items[i].max == f.items[i].max && j.items[i].disabled == f.items[i].disabled);
    }
    srcfile_free(&j);
    free(json);

    /* OPML: each folder where its first source is, with all its sources. */
    char *opml = srcfile_write_opml(&f, "Al-Saheefa & co", 1798848000); /* Sat 2 Jan 2027 00:00 UTC */
    CHECK(opml != NULL);
    CHECK(strstr(opml, "<opml version=\"2.0\">") != NULL);
    CHECK(strstr(opml, "<title>Al-Saheefa &amp; co</title>") != NULL);
    CHECK(strstr(opml, "<dateCreated>Sat, 02 Jan 2027 00:00:00 GMT</dateCreated>") != NULL);
    CHECK(strstr(opml, "text=\"A &quot;quoted&quot; &lt;b&gt; &amp; co\"") != NULL);
    srcfile_t o;
    CHECK(srcfile_read_opml(opml, strlen(opml), &o) == 5);
    static const char *const order[] = {"https://a.com/rss", "https://b.com/rss", "https://d.com/rss",
                                        "https://www.c.com/rss", "https://e.com/rss"};
    for (int i = 0; i < 5 && o.n == 5; i++)
        CHECK_STR(o.items[i].url, order[i]);
    if (o.n == 5) {
        CHECK_STR(o.items[0].name, "A \"quoted\" <b> & co");
        CHECK_STR(o.items[1].folder, "Tech");
        CHECK_STR(o.items[2].folder, "Tech");
        CHECK(o.items[3].folder == NULL);
        CHECK_STR(o.items[4].folder, "علوم");
        CHECK(o.items[1].max == 0 && o.items[1].disabled == 0); /* OPML has neither */
    }
    CHECK(o.nfolders == 2);
    srcfile_free(&o);
    free(opml);

    opml = srcfile_write_opml(&f, "x", 0);
    CHECK(strstr(opml, "dateCreated") == NULL);
    free(opml);
    srcfile_free(&f);

    /* An empty list is still a valid file. */
    opml = srcfile_write_opml(&f, "Empty", 0);
    CHECK(srcfile_read_opml(opml, strlen(opml), &o) == 0);
    srcfile_free(&o);
    free(opml);
}

int main(void)
{
    test_json();
    test_opml_read();
    test_write();
    CHECK_DONE();
}
