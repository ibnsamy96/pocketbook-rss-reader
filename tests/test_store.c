#define _GNU_SOURCE /* memmem */
#include "fonts.h"
#include "check.h"
#include "search.h"
#include "export.h"
#include "pdf.h"
#include "store.h"
#include "sha256.h"
#include "sync.h"
#include "tags.h"
#include "update.h"
#include "util.h"
#include "whatsnew.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void test_util(void)
{
    CHECK(url_is_valid("https://example.com/feed.xml"));
    CHECK(url_is_valid("HTTP://example.com"));
    CHECK(!url_is_valid("ftp://example.com"));
    CHECK(!url_is_valid("https://"));
    CHECK(!url_is_valid("https://exa mple.com"));
    CHECK(!url_is_valid("example.com/feed"));
    CHECK(!url_is_valid(NULL));

    char *n = url_normalize("  HTTPS://Example.COM/Feed/ ");
    CHECK_STR(n, "https://example.com/Feed");
    free(n);

    char *r = url_resolve("https://a.com/news/item.html?x=1", "img/p.jpg");
    CHECK_STR(r, "https://a.com/news/img/p.jpg");
    free(r);
    r = url_resolve("https://a.com/news/item.html", "/img/p.jpg");
    CHECK_STR(r, "https://a.com/img/p.jpg");
    free(r);
    r = url_resolve("https://a.com/news/", "//cdn.b.com/p.jpg");
    CHECK_STR(r, "https://cdn.b.com/p.jpg");
    free(r);
    r = url_resolve("https://a.com", "p.jpg");
    CHECK_STR(r, "https://a.com/p.jpg");
    free(r);

    char t[64];
    strcpy(t, "\xC2\xA0  مرحبا  \n");
    CHECK_STR(str_trim(t), "مرحبا");
    strcpy(t, "مرحبا");
    utf8_truncate(t, 3); /* must not split the 2-byte letters */
    CHECK_STR(t, "م");

    char h1[17], h2[17];
    hash_hex("a", h1);
    hash_hex("b", h2);
    CHECK(strlen(h1) == 16 && strcmp(h1, h2) != 0);
}

/* Imports a JSON sources file, as Add sources → Import a JSON file does. */
static int import_json(const char *txt, size_t len, int *skipped)
{
    srcfile_t f;
    if (srcfile_read_json(txt, len, &f) < 0)
        return -1;
    int added = store_import_sources(&f, 1, skipped, NULL);
    srcfile_free(&f);
    return added;
}

static void test_parse_json(void)
{
    const char *doc = "\xEF\xBB\xBF{\"sources\":["
                      "{\"name\":\"BBC عربي\",\"url\":\"https://feeds.bbci.co.uk/arabic/rss.xml\"},"
                      "{\"name\":\"Dup\",\"url\":\"https://FEEDS.bbci.co.uk/arabic/rss.xml/\"},"
                      "{\"name\":\"No URL\"},"
                      "{\"name\":\"Bad\",\"url\":\"not a url\"},"
                      "{\"name\":5,\"url\":\"https://example.com/a.xml\"},"
                      "\"just a string\", 42, null,"
                      "{\"name\":\"  \",\"url\":\"https://www.example.org/b.xml\"}"
                      "]}";
    char **names, **urls;
    int n = sources_parse_json(doc, strlen(doc), &names, &urls);
    CHECK(n == 3);
    if (n == 3) {
        CHECK_STR(names[0], "BBC عربي");
        CHECK_STR(names[1], "example.com"); /* non-string name: host fallback */
        CHECK_STR(names[2], "example.org");
        CHECK_STR(urls[2], "https://www.example.org/b.xml");
    }
    sources_free(names, urls, n);

    CHECK(sources_parse_json("{broken", 7, &names, &urls) == -1);
    CHECK(sources_parse_json("{\"feeds\":[]}", 12, &names, &urls) == -1);
    CHECK(sources_parse_json("{\"sources\":{}}", 14, &names, &urls) == -1);
    CHECK(sources_parse_json("{\"sources\":[]}", 14, &names, &urls) == 0);
    sources_free(names, urls, 0);
    CHECK(sources_parse_json(NULL, 0, &names, &urls) == -1);
}

#define SF "https://example.com/sources.json"

static article_t mk(const char *id_seed, const char *src, int64_t date)
{
    article_t a;
    memset(&a, 0, sizeof(a));
    hash_hex(id_seed, a.id);
    a.source_url = (char *)src;
    a.source_name = "S";
    a.title = (char *)id_seed;
    a.link = "https://x/";
    a.summary = "sum";
    a.date = date;
    return a;
}

static void test_store(const char *dir)
{
    CHECK(store_init(dir) == 0);
    CHECK(store_lang() == LANG_EN);
    CHECK(store_add_source("Manual", "https://m.com/rss", 0) == SRC_ADDED);
    CHECK(store_add_source("Again", "https://M.com/rss/", 0) == SRC_DUPLICATE);
    CHECK(store_add_source("Bad", "m.com", 0) == SRC_INVALID);
    CHECK(store_add_source("", "https://www.noname.com/feed", 0) == SRC_ADDED);
    CHECK_STR(store_source(1)->name, "noname.com");

    const char *list1 = "{\"sources\":[{\"name\":\"A\",\"url\":\"https://a.com/rss\"},"
                        "{\"name\":\"B\",\"url\":\"https://b.com/rss\"},"
                        "{\"name\":\"M dup\",\"url\":\"https://m.com/rss\"}]}";
    CHECK(store_sync_imported(SF, list1, strlen(list1), NULL, NULL) == 3);
    CHECK(store_source_count() == 4); /* m.com stays manual, not duplicated */
    CHECK(!store_source(0)->sync_url);

    /* Articles: 55 for a.com, 2 for b.com */
    for (int i = 0; i < 55; i++) {
        char seed[32];
        snprintf(seed, sizeof(seed), "a%d", i);
        article_t a = mk(seed, "https://a.com/rss", 1000 + i);
        CHECK(store_add_article(&a, "body\nsecond paragraph") == 0);
    }
    article_t b1 = mk("b1", "https://b.com/rss", 5000), b2 = mk("b2", "https://b.com/rss", 0);
    b2.fetched = 3000;
    CHECK(store_add_article(&b1, "b") == 0);
    CHECK(store_add_article(&b1, "b") == 1); /* duplicate */
    CHECK(store_add_article(&b2, NULL) == 0);
    CHECK(store_article_count() == 57);
    CHECK_STR(store_article(0)->title, "b1"); /* newest first */
    CHECK_STR(store_article(1)->title, "b2"); /* unknown date sorts by fetch time */
    CHECK_STR(store_article(2)->title, "a54");

    /* Orphan image file and an image for a kept article. */
    char p[1024];
    store_image_path(p, sizeof(p), "0123456789abcdef", ".img");
    file_write(p, "x", 1);
    store_image_path(p, sizeof(p), store_article(0)->id, ".img");
    file_write(p, "x", 1);

    store_prune();
    CHECK(store_article_count() == 57); /* no maximum: nothing deleted */
    store_set_source_max(2, 50);           /* a.com */
    CHECK(store_source_over_max(2, 50) == 5);
    store_prune();
    CHECK(store_article_count() == 52);
    CHECK(store_find_article(mk("a0", "", 0).id) < 0);    /* oldest dropped */
    CHECK(store_find_article(mk("a54", "", 0).id) >= 0);
    store_image_path(p, sizeof(p), "0123456789abcdef", ".img");
    CHECK(!file_exists(p));
    store_image_path(p, sizeof(p), store_article(0)->id, ".img");
    CHECK(file_exists(p));
    char *body = store_load_body(mk("a54", "", 0).id);
    CHECK_STR(body, "body\nsecond paragraph");
    free(body);

    /* Removing the imported source B: its articles go, and sync won't re-add it. */
    int bi = -1;
    for (int i = 0; i < store_source_count(); i++)
        if (strcmp(store_source(i)->url, "https://b.com/rss") == 0)
            bi = i;
    CHECK(bi >= 0);
    store_remove_source(bi, 0);
    CHECK(store_article_count() == 50);
    CHECK(store_sync_imported(SF, list1, strlen(list1), NULL, NULL) == 3);
    CHECK(store_source_count() == 3);

    /* A changed list drops A (imported) and adds C. */
    const char *list2 = "{\"sources\":[{\"name\":\"C\",\"url\":\"https://c.com/rss\"}]}";
    CHECK(store_sync_imported(SF, list2, strlen(list2), NULL, NULL) == 1);
    CHECK(store_source_count() == 3); /* Manual, noname, C */
    CHECK(store_article_count() == 0); /* A's articles removed */

    store_set_lang(LANG_AR);
    CHECK(store_add_sync_file(SF) == 0);
    CHECK(store_save_settings() == 0);
    CHECK(store_save_sources() == 0);
    article_t c1 = mk("c1", "https://c.com/rss", 42);
    c1.image_url = "https://c.com/i.jpg";
    c1.has_image = 1;
    store_add_article(&c1, "نص المقال");
    CHECK(store_save_index() == 0);
    store_shutdown();

    /* Reload from disk. */
    CHECK(store_init(dir) == 0);
    CHECK(store_lang() == LANG_AR);
    CHECK(store_sync_file_count() == 1);
    CHECK_STR(store_sync_file(0)->url, SF);
    CHECK_STR(store_source(2)->sync_url, SF);
    CHECK(store_source_count() == 3);
    CHECK(store_source(2)->sync_url);
    CHECK(store_article_count() == 1);
    CHECK_STR(store_article(0)->image_url, "https://c.com/i.jpg");
    CHECK(store_article(0)->has_image);
    CHECK(store_article(0)->date == 42);
    body = store_load_body(store_article(0)->id);
    CHECK_STR(body, "نص المقال");
    free(body);
    store_shutdown();
}

static void test_defaults(const char *dir)
{
    CHECK(store_init(dir) == 0);
    CHECK(store_add_defaults_if_new() == 2);
    CHECK(store_source_count() == 2);
    CHECK_STR(store_source(0)->name, "الجزيرة نت");
    CHECK_STR(store_source(1)->url, "https://feeds.bbci.co.uk/news/rss.xml");
    CHECK(!store_source(0)->sync_url);
    CHECK(store_add_defaults_if_new() == 0); /* already saved */
    store_remove_source(1, 0);
    store_remove_source(0, 0);
    CHECK(store_save_sources() == 0);
    store_shutdown();

    CHECK(store_init(dir) == 0);
    CHECK(store_add_defaults_if_new() == 0); /* deleted defaults stay deleted */
    CHECK(store_source_count() == 0);
    store_shutdown();
}

static void test_manage(const char *dir)
{
    CHECK(store_init(dir) == 0);
    CHECK(store_add_source("One", "https://one.com/rss", 0) == SRC_ADDED);
    CHECK(store_add_source("Two", "https://two.com/rss", 0) == SRC_ADDED);
    const char *imp = "{\"sources\":[{\"name\":\"Imp\",\"url\":\"https://imp.com/rss\"}]}";
    CHECK(store_sync_imported(SF, imp, strlen(imp), NULL, NULL) == 1);
    CHECK(store_source(2)->sync_url);

    article_t a1 = mk("m1", "https://one.com/rss", 100);
    article_t a2 = mk("m2", "https://one.com/rss", 200);
    store_add_article(&a1, "x");
    store_add_article(&a2, "y");
    int64_t newest = 0;
    CHECK(store_source_articles("https://one.com/rss", &newest) == 2);
    CHECK(newest == 200);

    /* Rename keeps articles and updates their source name. */
    CHECK(store_update_source(0, "Uno", "https://one.com/rss") == SRC_ADDED);
    CHECK_STR(store_source(0)->name, "Uno");
    CHECK(store_source_articles("https://one.com/rss", NULL) == 2);
    CHECK_STR(store_article(0)->source_name, "Uno");
    /* Duplicate and invalid URLs are refused. */
    CHECK(store_update_source(0, "Uno", "https://TWO.com/rss/") == SRC_DUPLICATE);
    CHECK(store_update_source(0, "Uno", "ftp://x") == SRC_INVALID);
    /* A new URL drops the old articles. */
    CHECK(store_update_source(0, "Uno", "https://uno.com/feed") == SRC_ADDED);
    CHECK(store_source_articles("https://one.com/rss", NULL) == 0);
    CHECK(store_article_count() == 0);
    /* Editing an imported source detaches it; a changed URL is ignored by sync. */
    CHECK(store_update_source(2, "Mine", "https://imp2.com/rss") == SRC_ADDED);
    CHECK(!store_source(2)->sync_url);
    CHECK(store_sync_imported(SF, imp, strlen(imp), NULL, NULL) == 1);
    CHECK(store_source_count() == 3); /* imp.com not re-added */

    /* Export, then merge the export into an empty store. */
    char path[1200];
    snprintf(path, sizeof(path), "%s/export.json", dir);
    CHECK(store_export_sources(path, SOURCES_JSON) == 0);
    size_t len;
    char *txt = file_read(path, &len);
    CHECK(txt != NULL);
    int skipped = -1;
    CHECK(import_json(txt, len, &skipped) == 0); /* all present */
    CHECK(skipped == 3);
    while (store_source_count())
        store_remove_source(0, 0);
    CHECK(import_json(txt, len, &skipped) == 3);
    CHECK(skipped == 0);
    CHECK(!store_source(0)->sync_url);
    free(txt);
    const char *mixed = "{\"sources\":[{\"name\":\"N\",\"url\":\"https://new.com/rss\"},{\"url\":\"bad\"},{}]}";
    CHECK(import_json(mixed, strlen(mixed), &skipped) == 1);
    CHECK(skipped == 2);
    CHECK(import_json("nope", 4, &skipped) == -1);

    /* A sources file on the reader, synced through a file:// link. */
    char fpath[1200], furl[1300];
    snprintf(fpath, sizeof(fpath), "%s/my-sources.json", dir);
    const char *two = "{\"sources\":[{\"name\":\"F1\",\"url\":\"https://f1.com/rss\"},"
                      "{\"name\":\"F2\",\"url\":\"https://f2.com/rss\"}]}";
    CHECK(file_write(fpath, two, strlen(two)) == 0);
    snprintf(furl, sizeof(furl), "file://%s", fpath);
    int before = store_source_count();
    CHECK(sync_import(furl) == 2);
    CHECK(store_source_count() == before + 2);
    CHECK(sync_import(fpath) == 2); /* plain path works too */
    CHECK(store_source_count() == before + 2);
    snprintf(furl, sizeof(furl), "file://%s/missing.json", dir);
    CHECK(sync_import(furl) == -1);
    CHECK(store_source_count() == before + 2); /* kept on failure */
    store_shutdown();

    /* File links. */
    CHECK_STR(url_file_path("file:///mnt/ext1/s.json"), "/mnt/ext1/s.json");
    CHECK_STR(url_file_path("file://localhost/a.json"), "/a.json");
    CHECK_STR(url_file_path("/mnt/ext1/s.json"), "/mnt/ext1/s.json");
    CHECK(url_file_path("https://a.com/s.json") == NULL);
    CHECK(url_file_path("file://relative") == NULL);
    CHECK(import_url_is_valid("file:///x.json"));
    CHECK(import_url_is_valid("https://a.com/s.json"));
    CHECK(!import_url_is_valid("file:///"));
    CHECK(!import_url_is_valid("a.com/s.json"));
}

static void test_search(const char *dir)
{
    char *n;
    /* Arabic variants, diacritics, tatweel, Latin case, spaces. */
    n = search_normalize("أحمد إبراهيم آمال ٱلله");
    CHECK_STR(n, "احمد ابراهيم امال الله");
    free(n);
    n = search_normalize("مدرسة على مُحَمَّدٌ العــربية");
    CHECK_STR(n, "مدرسه علي محمد العربيه");
    free(n);
    n = search_normalize("  Hello\n  WORLD Élan  ");
    CHECK_STR(n, "hello world élan");
    free(n);

    CHECK(store_init(dir) == 0);
    CHECK(store_add_source("S", "https://s.com/rss", 0) == SRC_ADDED);
    article_t a = mk("Apple opens a new store", "https://s.com/rss", 300);
    article_t b = mk("مُدَرِّسَةٌ في القاهرة", "https://s.com/rss", 200);
    article_t c = mk("Weather", "https://s.com/rss", 100);
    b.summary = "خبر عن التعليم";
    store_add_article(&a, "Body text about phones.");
    store_add_article(&b, "نص المقال عن إصلاح المدارس.");
    store_add_article(&c, "Nothing to see. مستشفى جديد");
    int *r = NULL;
    CHECK(search_articles("apple", &r) == 1 && r && r[0] == 0); /* case-insensitive title */
    free(r);
    CHECK(search_articles("مدرسه", &r) == 1 && r && r[0] == 1); /* ة/ه and tashkeel */
    free(r);
    CHECK(search_articles("التعليم", &r) == 1); /* description */
    free(r);
    CHECK(search_articles("اصلاح", &r) == 1); /* body, إ -> ا */
    free(r);
    CHECK(search_articles("مستشفي", &r) == 1 && r && r[0] == 2); /* ى/ي */
    free(r);
    CHECK(search_articles("PHONES", &r) == 1); /* body, case */
    free(r);
    CHECK(search_articles("e", &r) == 2 && r && r[0] == 0 && r[1] == 2); /* newest first */
    free(r);
    CHECK(search_articles("zebra", &r) == 0 && r == NULL);
    CHECK(search_articles("   ", &r) == -1);
    store_shutdown();
}

/* Read flag and deleting articles (tombstones keep them from coming back). */
static void test_read_delete(const char *dir)
{
    CHECK(store_init(dir) == 0);
    CHECK(store_add_source("A", "https://a.com/rss", 0) == SRC_ADDED);
    CHECK(store_add_source("B", "https://b.com/rss", 0) == SRC_ADDED);
    article_t a1 = mk("r1", "https://a.com/rss", 100), a2 = mk("r2", "https://a.com/rss", 200),
              b1 = mk("r3", "https://b.com/rss", 300);
    store_add_article(&a1, "one");
    store_add_article(&a2, "two");
    store_add_article(&b1, "three");
    char p[1024];
    store_image_path(p, sizeof(p), a2.id, ".thumb");
    file_write(p, "x", 1);
    store_picture_path(p, sizeof(p), a2.id, 0);
    file_write(p, "x", 1);
    store_set_read(store_find_article(a1.id), 1);
    CHECK(store_article(store_find_article(a1.id))->read == 1);
    CHECK(store_article(store_find_article(a2.id))->read == 0);
    char *ids[2] = {a2.id, b1.id};
    store_delete_articles(ids, 2);
    CHECK(store_article_count() == 1);
    CHECK(store_is_deleted(a2.id) && store_is_deleted(b1.id) && !store_is_deleted(a1.id));
    store_picture_path(p, sizeof(p), a2.id, 0);
    CHECK(!file_exists(p));
    store_image_path(p, sizeof(p), a2.id, ".thumb");
    CHECK(!file_exists(p));
    CHECK(store_load_body(a2.id) == NULL);
    store_save_sources();
    store_shutdown();

    /* Reload: the read flag and the tombstones persist. */
    CHECK(store_init(dir) == 0);
    CHECK(store_article_count() == 1);
    CHECK(store_article(0)->read == 1);
    CHECK(store_is_deleted(a2.id) && store_is_deleted(b1.id));
    /* Removing source B forgets its tombstones at the next prune. */
    store_remove_source(1, 0);
    store_prune();
    CHECK(store_is_deleted(a2.id) && !store_is_deleted(b1.id));
    store_shutdown();
}

/* Several sources files, each synced on its own; and migration from the
 * single import_url of older versions. */
static void test_sync_files(const char *dir)
{
    CHECK(store_init(dir) == 0);
    const char *f1 = "https://one.example/s.json", *f2 = "file:///mnt/ext1/two.json";
    CHECK(store_add_sync_file(f1) == 0);
    CHECK(store_add_sync_file(f2) == 0);
    CHECK(store_add_sync_file("https://ONE.example/s.json") == 1); /* same link */
    CHECK(store_add_sync_file("one.example/s.json") == -1);
    CHECK(store_sync_file(0)->last_sync == 0);
    CHECK(store_add_source("Mine", "https://mine.com/rss", NULL) == SRC_ADDED);

    const char *j1 = "{\"sources\":[{\"name\":\"A\",\"url\":\"https://a.com/rss\"},"
                     "{\"name\":\"Shared\",\"url\":\"https://shared.com/rss\"},"
                     "{\"name\":\"Mine dup\",\"url\":\"https://mine.com/rss\"}]}";
    const char *j2 = "{\"sources\":[{\"name\":\"B\",\"url\":\"https://b.com/rss\"},"
                     "{\"name\":\"Shared 2\",\"url\":\"https://shared.com/rss\"}]}";
    int added = -1, removed = -1;
    CHECK(store_sync_imported(f1, j1, strlen(j1), &added, &removed) == 3);
    CHECK(added == 2 && removed == 0); /* mine.com stays the user's own */
    CHECK(store_sync_file(0)->count == 3 && store_sync_file(0)->last_sync > 0);
    CHECK(store_sync_file(1)->last_sync == 0); /* the other file is untouched */
    CHECK(store_sync_imported(f2, j2, strlen(j2), &added, &removed) == 2);
    CHECK(added == 1 && removed == 0); /* shared.com already belongs to file 1 */
    CHECK(store_source_count() == 4);

    /* File 2 no longer lists B: only B goes, file 1's sources stay. */
    const char *j2b = "{\"sources\":[]}";
    CHECK(store_sync_imported(f2, j2b, strlen(j2b), &added, &removed) == 0);
    CHECK(added == 0 && removed == 1);
    CHECK(store_source_count() == 3);
    /* A failed sync changes nothing. */
    CHECK(store_sync_imported(f1, "oops", 4, &added, &removed) == -1);
    CHECK(store_source_count() == 3);

    /* Removing file 1 keeps its sources, as the user's own. */
    store_remove_sync_file(0);
    CHECK(store_sync_file_count() == 1);
    CHECK_STR(store_sync_file(0)->url, f2);
    for (int i = 0; i < store_source_count(); i++)
        CHECK(store_source(i)->sync_url == NULL);
    store_save_settings();
    store_save_sources();
    store_shutdown();

    CHECK(store_init(dir) == 0);
    CHECK(store_sync_file_count() == 1);
    CHECK(store_source_count() == 3);
    store_shutdown();

    /* Files written by an older version: one import_url, "imported":true. */
    char path[1200];
    snprintf(path, sizeof(path), "%s/settings.json", dir);
    const char *old_settings = "{\"lang\":\"en\",\"import_url\":\"https://old.example/s.json\",\"ignored\":[]}";
    CHECK(file_write(path, old_settings, strlen(old_settings)) == 0);
    snprintf(path, sizeof(path), "%s/sources.json", dir);
    const char *old_sources = "{\"sources\":[{\"name\":\"Own\",\"url\":\"https://own.com/rss\"},"
                              "{\"name\":\"Imp\",\"url\":\"https://imp.com/rss\",\"imported\":true}]}";
    CHECK(file_write(path, old_sources, strlen(old_sources)) == 0);
    CHECK(store_init(dir) == 0);
    CHECK(store_sync_file_count() == 1);
    CHECK_STR(store_sync_file(0)->url, "https://old.example/s.json");
    CHECK(store_source(0)->sync_url == NULL);
    CHECK_STR(store_source(1)->sync_url, "https://old.example/s.json");
    store_shutdown();
    /* Saved in the new format at once. */
    char *txt = file_read(path, NULL);
    CHECK(txt && strstr(txt, "\"sync\":\"https://old.example/s.json\"") && !strstr(txt, "imported"));
    free(txt);
}

/* export.c saves under the reader's storage folder (unused here). */
const char *platform_storage_root(void) { return "/tmp"; }

static void test_export_names(const char *dir)
{
    char b[400];
    /* 2025-03-05 12:00 UTC: the date is local, any zone gives the 5th or nearby */
    export_file_name("Hello: a/b \"test\"?", 1741176000, b, sizeof(b));
    CHECK(strlen(b) > 11 && strcmp(b + 11, "Hello a b test") == 0);
    CHECK(strncmp(b, "2025-03-0", 9) == 0);
    export_file_name("", 0, b, sizeof(b));
    CHECK_STR(b, "Article");
    export_file_name("...", 0, b, sizeof(b));
    CHECK_STR(b, "Article");
    /* Arabic is kept, long titles are cut at 80 bytes on a character boundary. */
    char longt[400] = "";
    for (int i = 0; i < 30; i++)
        strcat(longt, "مقال ");
    export_file_name(longt, 0, b, sizeof(b));
    CHECK(strlen(b) <= 80);
    CHECK(strncmp(b, "مقال مقال", strlen("مقال مقال")) == 0);
    CHECK(((unsigned char)b[strlen(b) - 1] & 0xC0) != 0xC0); /* no cut sequence */

    /* A minimal PDF: valid header, pages, trailer. */
    char path[1024];
    snprintf(path, sizeof(path), "%s/t.pdf", dir);
    pdf_t *p = pdf_new();
    pdf_page_begin(p, 200, 300);
    pdf_color(p, 0x336699);
    pdf_rect(p, 10, 10, 50, 50);
    pdf_page_end(p);
    pdf_page_begin(p, 200, 300);
    pdf_page_end(p);
    CHECK(pdf_save(p, path, "Título مقال") == 0);
    pdf_free(p);
    size_t len;
    char *d = file_read(path, &len);
    CHECK(d && len > 100 && memcmp(d, "%PDF-1.7", 8) == 0);
    CHECK(d && memmem(d, len, "/Count 2", 8) != NULL);
    CHECK(d && memcmp(d + len - 6, "%%EOF\n", 6) == 0);
    free(d);
    int w, h, c;
    CHECK(pdf_jpeg_info(path, &w, &h, &c) == -1);
}


static int last_count = -1;
static void count_progress(update_phase_t phase, long done, long total, int file, int files, void *ud)
{
    (void)done;
    (void)total;
    (void)file;
    if (phase == UPD_PHASE_DOWNLOAD)
        last_count = files;
    ++*(int *)ud;
}

static void test_update(void)
{
    /* Versions */
    CHECK(version_cmp("1.0.0", "1.0.0") == 0);
    CHECK(version_cmp("1.0.0", "1.0.1") < 0);
    CHECK(version_cmp("1.0.1", "1.1.0") < 0);
    CHECK(version_cmp("1.1.0", "10.0.0") < 0);
    CHECK(version_cmp("2.0.0", "1.9.9") > 0);
    CHECK(version_cmp("1.0.10", "1.0.9") > 0);
    CHECK(version_valid("1.0.0"));
    CHECK(version_valid("12.34.56"));
    CHECK(!version_valid("1.0"));
    CHECK(!version_valid("1.0.0.0"));
    CHECK(!version_valid("v1.0.0"));
    CHECK(!version_valid("1..0"));
    CHECK(!version_valid("1.0.0-beta"));
    CHECK(!version_valid(""));
    CHECK(!version_valid(NULL));

    /* SHA-256 test vectors (FIPS 180-4) */
    char h[65];
    sha256_hex("", 0, h);
    CHECK_STR(h, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    sha256_hex("abc", 3, h);
    CHECK_STR(h, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const char *two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    sha256_hex(two, strlen(two), h);
    CHECK_STR(h, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    char *mil = malloc(1000000);
    memset(mil, 'a', 1000000);
    sha256_ctx c;
    sha256_init(&c);
    for (int i = 0; i < 1000000; i += 999) /* odd chunks cross block borders */
        sha256_update(&c, mil + i, i + 999 <= 1000000 ? 999 : 1000000 - i);
    unsigned char d[32];
    sha256_final(&c, d);
    CHECK(d[0] == 0xcd && d[1] == 0xc7 && d[31] == 0xd0);
    sha256_hex(mil, 1000000, h);
    CHECK_STR(h, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(file_write("/tmp/pbrss-sha-test", mil, 1000000) == 0);
    CHECK(sha256_file_hex("/tmp/pbrss-sha-test", h) == 0);
    CHECK_STR(h, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    unlink("/tmp/pbrss-sha-test");
    CHECK(sha256_file_hex("/tmp/pbrss-no-such-file", h) == -1);
    free(mil);

    /* Paths an update may write */
    CHECK(update_path_ok("rssreader.app"));
    CHECK(update_path_ok("rssreader-debug.app"));
    CHECK(update_path_ok("rssreader/cacert.pem"));
    CHECK(update_path_ok("rssreader/fonts/IBMPlexSansArabic-Regular.ttf"));
    CHECK(!update_path_ok("rssreader/"));
    CHECK(!update_path_ok("rssreader/../../etc/passwd"));
    CHECK(!update_path_ok("../rssreader.app"));
    CHECK(!update_path_ok("/etc/passwd"));
    CHECK(!update_path_ok("other.app"));
    CHECK(!update_path_ok("rssreaderX/a"));
    CHECK(!update_path_ok(""));

    /* Manifest */
    const char *sha = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    char js[2048];
    snprintf(js, sizeof(js),
             "{\"version\":\"1.2.3\",\"notes\":\"Fixes\",\"files\":["
             "{\"asset\":\"rssreader.app\",\"path\":\"rssreader.app\",\"size\":0,\"sha256\":\"%s\"},"
             "{\"asset\":\"cacert.pem\",\"path\":\"rssreader/cacert.pem\",\"size\":0,\"sha256\":\"%s\"}]}",
             sha, sha);
    update_info_t u;
    CHECK(update_parse(js, strlen(js), &u) == 0);
    CHECK_STR(u.version, "1.2.3");
    CHECK_STR(u.notes, "Fixes");
    CHECK(u.nfiles == 2);
    if (u.nfiles == 2) {
        CHECK_STR(u.files[1].path, "rssreader/cacert.pem");
        CHECK_STR(u.files[1].asset, "cacert.pem");
    }
    update_info_free(&u);

    /* The debug app is optional: updated only where it is installed. */
    snprintf(js, sizeof(js),
             "{\"version\":\"1.2.3\",\"files\":["
             "{\"asset\":\"rssreader-app.bin\",\"path\":\"rssreader.app\",\"size\":0,\"sha256\":\"%s\",\"optional\":true},"
             "{\"asset\":\"rssreader-debug-app.bin\",\"path\":\"rssreader-debug.app\",\"size\":5,\"sha256\":\"%s\",\"optional\":true}]}",
             sha, sha);
    CHECK(update_parse(js, strlen(js), &u) == 0);
    CHECK(u.nfiles == 2 && !u.files[0].optional && u.files[1].optional); /* never the app itself */
    {
        char apps[] = "/tmp/pbrss-upd-XXXXXX", p[600];
        if (mkdtemp(apps)) {
            snprintf(p, sizeof(p), "%s/rssreader.app", apps);
            FILE *f = fopen(p, "wb"); /* empty: its sha256 is the one above */
            if (f)
                fclose(f);
            int calls = 0;
            CHECK(update_install(&u, apps, count_progress, &calls, NULL) == UPD_OK); /* nothing to download */
            snprintf(p, sizeof(p), "%s/rssreader-debug.app", apps);
            CHECK(!file_exists(p));
            CHECK(last_count == 0);
            remove(p);
            snprintf(p, sizeof(p), "%s/rssreader.app", apps);
            remove(p);
            rmdir(apps);
        }
    }
    update_info_free(&u);
    const char *bad[] = {
        "{\"version\":\"1.2.3\",\"files\":[{\"asset\":\"x\",\"path\":\"../x\",\"size\":0,\"sha256\":\"%s\"}]}",
        "{\"version\":\"1.2.3\",\"files\":[{\"asset\":\"x\",\"path\":\"/etc/x\",\"size\":0,\"sha256\":\"%s\"}]}",
        "{\"version\":\"1.2.3\",\"files\":[{\"asset\":\"x\",\"path\":\"other.app\",\"size\":0,\"sha256\":\"%s\"}]}",
        /* no rssreader.app */
        "{\"version\":\"1.2.3\",\"files\":[{\"asset\":\"x\",\"path\":\"rssreader/x\",\"size\":0,\"sha256\":\"%s\"}]}",
        /* asset with a slash */
        "{\"version\":\"1.2.3\",\"files\":[{\"asset\":\"a/b\",\"path\":\"rssreader.app\",\"size\":0,\"sha256\":\"%s\"}]}",
        "{\"version\":\"v1\",\"files\":[{\"asset\":\"x\",\"path\":\"rssreader.app\",\"size\":0,\"sha256\":\"%s\"}]}",
        "{\"version\":\"1.2.3\",\"files\":[{\"asset\":\"x\",\"path\":\"rssreader.app\",\"size\":0,\"sha256\":\"%.10s\"}]}",
        "{\"version\":\"1.2.3\",\"files\":[{\"asset\":\"x\",\"path\":\"rssreader.app\",\"size\":-1,\"sha256\":\"%s\"}]}",
        "{\"version\":\"1.2.3\",\"files\":[]}%s",
        "not json %s",
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        snprintf(js, sizeof(js), bad[i], sha);
        int rc = update_parse(js, strlen(js), &u);
        CHECK(rc == -1);
        if (rc == 0)
            fprintf(stderr, "accepted bad manifest %zu\n", i);
        update_info_free(&u);
    }

    /* Files an update deletes */
    CHECK(update_remove_path_ok("rssreader/LICENSE.txt"));
    CHECK(update_remove_path_ok("rssreader/fonts/"));
    CHECK(update_remove_path_ok("rssreader-debug.app"));
    CHECK(!update_remove_path_ok("rssreader/"));
    CHECK(!update_remove_path_ok("rssreader/settings.json"));
    CHECK(!update_remove_path_ok("rssreader/sources.json"));
    CHECK(!update_remove_path_ok("rssreader/deleted.json"));
    CHECK(!update_remove_path_ok("rssreader/articles"));
    CHECK(!update_remove_path_ok("rssreader/articles/"));
    CHECK(!update_remove_path_ok("rssreader/articles/0123.txt"));
    CHECK(!update_remove_path_ok("rssreader/tags.json"));
    CHECK(!update_remove_path_ok("rssreader/notes.json.bak"));
    CHECK(!update_remove_path_ok("rssreader/sources.json.broken"));
    CHECK(!update_remove_path_ok("rssreader/reading.json"));
    CHECK(update_remove_path_ok("rssreader/tags.jsonx"));
    CHECK(!update_remove_path_ok("rssreader/images/a.jpg"));
    CHECK(update_remove_path_ok("rssreader/articlesX"));
    CHECK(!update_remove_path_ok("../x"));
    CHECK(!update_remove_path_ok("/etc/passwd"));
    snprintf(js, sizeof(js),
             "{\"version\":\"1.2.3\",\"files\":["
             "{\"asset\":\"rssreader.app\",\"path\":\"rssreader.app\",\"size\":0,\"sha256\":\"%s\"}],"
             "\"remove\":[\"rssreader/LICENSE.txt\",\"rssreader/fonts/a.ttf\",\"rssreader/fonts/\"]}",
             sha);
    CHECK(update_parse(js, strlen(js), &u) == 0);
    CHECK(u.nremove == 3);
    if (u.nremove == 3)
        CHECK_STR(u.remove[2], "rssreader/fonts/");
    update_info_free(&u);
    const char *bad_rm[] = {
        "\"remove\":[\"rssreader/settings.json\"]",
        "\"remove\":[\"../x\"]",
        "\"remove\":[\"rssreader.app\"]", /* a file the update installs */
        "\"remove\":\"rssreader/x\"",
        "\"remove\":[1]",
    };
    for (size_t i = 0; i < sizeof(bad_rm) / sizeof(bad_rm[0]); i++) {
        snprintf(js, sizeof(js),
                 "{\"version\":\"1.2.3\",\"files\":["
                 "{\"asset\":\"rssreader.app\",\"path\":\"rssreader.app\",\"size\":0,\"sha256\":\"%s\"}],%s}",
                 sha, bad_rm[i]);
        int rc = update_parse(js, strlen(js), &u);
        CHECK(rc == -1);
        if (rc == 0)
            fprintf(stderr, "accepted bad remove %zu\n", i);
        update_info_free(&u);
    }

    /* Deleting: files, an empty folder, a missing file; user data stays. */
    char tdir[] = "/tmp/pbrss-rm-XXXXXX";
    CHECK(mkdtemp(tdir) != NULL);
    char p[1200];
    snprintf(p, sizeof(p), "%s/rssreader/fonts", tdir);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/rssreader/articles", tdir);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/rssreader/licenses", tdir);
    mkdir_p(p);
    const char *mk[] = {"rssreader/LICENSE.txt", "rssreader/log.txt", "rssreader/fonts/IBMPlexSansArabic-Regular.ttf",
                        "rssreader/fonts/IBMPlexSansArabic-Bold.ttf", "rssreader/fonts/OFL.txt",
                        "rssreader/NOTICES", "rssreader/licenses/NOTICES", "rssreader/licenses/OFL-IBM-Plex-Sans-Arabic",
                        "rssreader/settings.json", "rssreader/articles/a.txt", "rssreader/run.log"};
    for (size_t i = 0; i < sizeof(mk) / sizeof(mk[0]); i++) {
        snprintf(p, sizeof(p), "%s/%s", tdir, mk[i]);
        file_write(p, "x", 1);
    }
    /* LICENSE.txt, log.txt, and since 1.8.0 fonts/OFL.txt and NOTICES (the
     * Library listed the .txt; the licenses moved to licenses/) */
    CHECK(update_remove_obsolete(tdir) == 4);
    CHECK(update_remove_obsolete(tdir) == 0); /* again: nothing left, no error */
    const char *gone[] = {"rssreader/LICENSE.txt", "rssreader/log.txt", "rssreader/fonts/OFL.txt", "rssreader/NOTICES"};
    for (size_t i = 0; i < sizeof(gone) / sizeof(gone[0]); i++) {
        snprintf(p, sizeof(p), "%s/%s", tdir, gone[i]);
        CHECK(access(p, F_OK) != 0);
    }
    /* The app's font is shipped again (1.4.1): never removed; nor the licenses. */
    const char *kept[] = {"rssreader/settings.json", "rssreader/articles/a.txt", "rssreader/run.log",
                          "rssreader/fonts/IBMPlexSansArabic-Regular.ttf", "rssreader/fonts/IBMPlexSansArabic-Bold.ttf",
                          "rssreader/licenses/NOTICES", "rssreader/licenses/OFL-IBM-Plex-Sans-Arabic"};
    for (size_t i = 0; i < sizeof(kept) / sizeof(kept[0]); i++) {
        snprintf(p, sizeof(p), "%s/%s", tdir, kept[i]);
        CHECK(access(p, F_OK) == 0);
    }
    /* A folder that isn't empty stays. */
    snprintf(p, sizeof(p), "%s/rssreader/fonts", tdir);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/rssreader/fonts/mine.ttf", tdir);
    file_write(p, "x", 1);
    const char *rmdir_list[] = {"rssreader/fonts/", "rssreader/articles/"};
    CHECK(update_remove_paths(tdir, rmdir_list, 2) == 0);
    CHECK(access(p, F_OK) == 0);
    snprintf(p, sizeof(p), "rm -rf %s", tdir);
    CHECK(system(p) == 0);
}

/* The automatic font pick: Arabic first, Latin-only when nothing has Arabic. */
static void test_fonts_auto(void)
{
    const char *dv = "/usr/share/fonts/truetype/dejavu";
    if (access(dv, F_OK) != 0) {
        fprintf(stderr, "skip fonts test: %s missing\n", dv);
        return;
    }
    fonts_add_dir(dv, FONT_DEVICE);
    CHECK(fonts_scan() >= 3);
    CHECK(fonts_get(0) && fonts_get(0)->origin == FONT_AUTO);
    CHECK(fonts_find(NULL) == 0);
    CHECK(fonts_arabic_ok());
    CHECK(fonts_fallback() && !strcmp(fonts_fallback()->family, "DejaVu Sans"));
    CHECK(fonts_fallback() && fonts_fallback()->bold != NULL);
    CHECK(fonts_auto_main() == NULL); /* DejaVu Sans has Latin too */
    CHECK_STR(fonts_auto_name(), "DejaVu Sans");
    for (int i = 1; i < fonts_count(); i++)
        if (!strcmp(fonts_get(i)->family, "DejaVu Serif"))
            CHECK(!fonts_get(i)->arabic && fonts_get(i)->latin);
    fonts_shutdown();

    /* The app's own font wins over the reader's (tests run in the source folder). */
    fonts_add_dir("fonts", FONT_BUNDLED);
    fonts_add_dir(dv, FONT_DEVICE);
    fonts_scan();
    CHECK(fonts_fallback() && !strcmp(fonts_fallback()->family, "IBM Plex Sans Arabic"));
    CHECK(fonts_fallback() && fonts_fallback()->origin == FONT_BUNDLED && fonts_fallback()->bold);
    CHECK(fonts_auto_main() == NULL);
    CHECK_STR(fonts_auto_name(), "IBM Plex Sans Arabic");
    fonts_shutdown();

    /* Only a font without Arabic letters. */
    char tdir[] = "/tmp/pbrss-fonts-XXXXXX";
    CHECK(mkdtemp(tdir) != NULL);
    char p[1200];
    snprintf(p, sizeof(p), "%s/DejaVuSerif.ttf", tdir);
    CHECK(symlink("/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf", p) == 0);
    fonts_add_dir(tdir, FONT_DEVICE);
    CHECK(fonts_scan() == 2);
    CHECK(!fonts_arabic_ok());
    CHECK(fonts_fallback() && !strcmp(fonts_fallback()->family, "DejaVu Serif"));
    CHECK_STR(fonts_auto_name(), "DejaVu Serif");
    fonts_shutdown();
    unlink(p);
    rmdir(tdir);

    /* No font at all. */
    fonts_add_dir("/tmp/pbrss-no-such-dir", FONT_DEVICE);
    CHECK(fonts_scan() == 0);
    CHECK(fonts_fallback() == NULL);
    CHECK(fonts_apply() == -1);
    CHECK_STR(fonts_auto_name(), "");
    fonts_shutdown();
}

/* Bodies and pictures move between Library-hidden and visible extensions. */
static void test_library(const char *dir)
{
    char p[1400];
    /* Files of an older version (.txt, .jpg) before the first start. */
    snprintf(p, sizeof(p), "%s/articles", dir);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/images", dir);
    mkdir_p(p);
    snprintf(p, sizeof(p), "%s/articles/0123456789abcdef.txt", dir);
    file_write(p, "old body", 8);
    snprintf(p, sizeof(p), "%s/images/0123456789abcdef_0.jpg", dir);
    file_write(p, "pic", 3);
    snprintf(p, sizeof(p), "%s/images/0123456789abcdef.thumb", dir);
    file_write(p, "th", 2);

    CHECK(store_init(dir) == 0);
    CHECK(store_library_visible() == 0);
    snprintf(p, sizeof(p), "%s/articles/0123456789abcdef.rsa", dir);
    CHECK(file_exists(p));
    snprintf(p, sizeof(p), "%s/articles/0123456789abcdef.txt", dir);
    CHECK(!file_exists(p));
    store_picture_path(p, sizeof(p), "0123456789abcdef", 0);
    CHECK(strstr(p, "_0.rsp") && file_exists(p));
    snprintf(p, sizeof(p), "%s/images/0123456789abcdef.thumb", dir);
    CHECK(file_exists(p)); /* left alone */
    CHECK(store_apply_library_visibility() == 0); /* nothing more to do */

    CHECK(store_add_source("A", "https://a.com/rss", 0) == SRC_ADDED);
    article_t a = mk("lib1", "https://a.com/rss", 100);
    store_add_article(&a, "hidden body");
    store_picture_path(p, sizeof(p), a.id, -1);
    file_write(p, "hero", 4);
    CHECK(strstr(p, ".rsp") != NULL);

    store_save_index();
    store_set_library_visible(1);
    CHECK(store_save_settings() == 0);
    store_shutdown();
    CHECK(store_init(dir) == 0);
    CHECK(store_library_visible() == 1);
    char *b = store_load_body(a.id);
    CHECK(b && strcmp(b, "hidden body") == 0);
    free(b);
    store_picture_path(p, sizeof(p), a.id, -1);
    CHECK(strstr(p, ".jpg") && file_exists(p));
    snprintf(p, sizeof(p), "%s/articles/0123456789abcdef.txt", dir);
    CHECK(file_exists(p));

    store_set_library_visible(0);
    b = store_load_body(a.id);
    CHECK(b && strcmp(b, "hidden body") == 0);
    free(b);
    char *ids[1] = {a.id};
    store_delete_articles(ids, 1);
    store_picture_path(p, sizeof(p), a.id, -1);
    CHECK(!file_exists(p));
    CHECK(store_load_body(a.id) == NULL);

    CHECK(strcmp(store_last_version(), "") == 0);
    store_set_last_version("1.1.0");
    store_save_settings();
    store_shutdown();
    CHECK(store_init(dir) == 0);
    CHECK(strcmp(store_last_version(), "1.1.0") == 0 && store_library_visible() == 0);
    store_shutdown();
}

/* "What's new": which versions are listed. */
static void test_whatsnew(void)
{
    char out[4096];
    CHECK(whatsnew_count >= 1);
    for (int i = 0; i < whatsnew_count; i++) {
        CHECK(version_valid(whatsnew_table[i].version));
        CHECK(whatsnew_table[i].en[0] && whatsnew_table[i].ar[0]);
        if (i > 0) /* newest first */
            CHECK(version_cmp(whatsnew_table[i - 1].version, whatsnew_table[i].version) > 0);
    }
    const char *newest = whatsnew_table[0].version;
    CHECK(whatsnew_collect("1.0.1", newest, 0, "Version %s", out, sizeof(out)) >= 1);
    CHECK(strstr(out, "guide") != NULL);
    CHECK(whatsnew_collect("1.0.1", newest, 1, "Version %s", out, sizeof(out)) >= 1);
    CHECK(strstr(out, "دليل") != NULL);
    CHECK(whatsnew_collect(newest, newest, 0, "%s", out, sizeof(out)) == 0 && out[0] == 0); /* nothing newer */
    CHECK(whatsnew_collect("", "1.0.1", 0, "%s", out, sizeof(out)) == 0);  /* 1.1.0 is newer than the app */
    CHECK(whatsnew_collect("", newest, 0, "%s", out, sizeof(out)) == whatsnew_count); /* old install */
    CHECK(whatsnew_collect("junk", newest, 0, "%s", out, sizeof(out)) == whatsnew_count);
    char small[16];
    whatsnew_collect("1.0.1", newest, 0, "%s", small, sizeof(small));
    CHECK(strlen(small) < sizeof(small));
}

/* Word counts, and deleting a source while keeping its articles. */
static void test_words_keep(const char *dir)
{
    CHECK(count_words(NULL) == 0 && count_words("") == 0 && count_words("   \n ") == 0);
    CHECK(count_words("Hello world, again.") == 3);
    CHECK(count_words("مرحبا بالعالم، مرة أخرى") == 4);
    CHECK(count_words("BBC عربي 2026 — news") == 4); /* the dash alone is no word */
    CHECK(count_words("one\n\x1E" "0\ntwo") == 2);    /* picture line skipped */
    CHECK(count_words("a\xC2\xA0" "b") == 2);         /* no-break space */
    CHECK(reading_minutes(0) == 1 && reading_minutes(99) == 1 && reading_minutes(300) == 2 &&
          reading_minutes(1000) == 5);

    CHECK(store_init(dir) == 0);
    CHECK(store_add_source("A", "https://a.com/rss", 0) == SRC_ADDED);
    CHECK(store_add_source("B", "https://b.com/rss", 0) == SRC_ADDED);
    article_t a1 = mk("k1", "https://a.com/rss", 100), b1 = mk("k2", "https://b.com/rss", 200);
    store_add_article(&a1, "one two three");
    store_add_article(&b1, "four five");
    CHECK(store_article_words(store_find_article(a1.id)) == 3);
    store_remove_source(0, 1); /* A, keep */
    store_remove_source(0, 0); /* B, delete */
    store_prune();
    store_save_sources();
    store_save_index();
    CHECK(store_source_count() == 0);
    CHECK(store_find_article(a1.id) >= 0 && store_find_article(b1.id) < 0);
    store_shutdown();
    CHECK(store_init(dir) == 0);
    int i = store_find_article(a1.id);
    CHECK(i >= 0 && store_article(i)->kept && store_article(i)->words == 3);
    store_prune();
    CHECK(store_find_article(a1.id) >= 0);
    char *b = store_load_body(a1.id);
    CHECK(b && strcmp(b, "one two three") == 0);
    free(b);
    char *ids[1] = {a1.id};
    store_delete_articles(ids, 1);
    CHECK(store_find_article(a1.id) < 0 && store_load_body(a1.id) == NULL);
    store_shutdown();
}

/* Filters: matching, and saved across a restart. */
static void test_filters(const char *dir)
{
    CHECK(store_init(dir) == 0);
    CHECK(!store_filter_active());
    store_add_source("A", "https://a.com/rss", 0);
    store_add_source("B", "https://b.com/rss", 0);
    article_t a1 = mk("f1", "https://a.com/rss", 100), a2 = mk("f2", "https://a.com/rss", 200),
              b1 = mk("f3", "https://b.com/rss", 300);
    store_add_article(&a1, "x");
    store_add_article(&a2, "x");
    store_add_article(&b1, "x");
    store_set_read(store_find_article(a2.id), 1);
    store_save_sources();
    store_save_index();
    const char *only_a[] = {"https://a.com/rss", "https://a.com/rss"};
    store_set_filter(FILTER_READ_UNREAD, only_a, 2);
    CHECK(store_filter_active() && store_filter_source_count() == 1);
    CHECK(store_article_matches(store_find_article(a1.id)));
    CHECK(!store_article_matches(store_find_article(a2.id))); /* read */
    CHECK(!store_article_matches(store_find_article(b1.id))); /* other source */
    store_save_settings();
    store_shutdown();

    CHECK(store_init(dir) == 0);
    CHECK(store_filter_read() == FILTER_READ_UNREAD && store_filter_source_count() == 1 &&
          strcmp(store_filter_source(0), "https://a.com/rss") == 0);
    store_set_filter(FILTER_READ_READ, NULL, 0);
    CHECK(store_article_matches(store_find_article(a2.id)) && !store_article_matches(store_find_article(a1.id)));
    /* A source that is gone with all its articles leaves the filters. */
    const char *gone[] = {"https://b.com/rss", "https://gone.example/rss"};
    store_set_filter(FILTER_READ_ALL, gone, 2);
    CHECK(store_filter_prune() == 1 && store_filter_source_count() == 1);
    store_set_filter(FILTER_READ_ALL, NULL, 0);
    CHECK(!store_filter_active());
    store_save_settings();
    store_shutdown();
    CHECK(store_init(dir) == 0);
    CHECK(!store_filter_active());
    store_shutdown();
}

/* Sources turned off: saved, loaded, exported, imported, kept by a sync. */
static void test_disabled(const char *dir)
{
    CHECK(store_init(dir) == 0);
    store_add_source("A", "https://a.com/rss", NULL);
    store_add_source("B", "https://b.com/rss", NULL);
    CHECK(store_enabled_source_count() == 2);
    store_set_source_disabled(1, 1);
    CHECK(store_source(1)->disabled && !store_source(0)->disabled);
    CHECK(store_enabled_source_count() == 1);
    CHECK(store_source_url_disabled("https://b.com/rss") && !store_source_url_disabled("https://a.com/rss"));
    CHECK(!store_source_url_disabled("https://none.example/rss"));
    store_save_sources();
    store_shutdown();
    CHECK(store_init(dir) == 0);
    CHECK(store_source_count() == 2 && store_source(1)->disabled && !store_source(0)->disabled);

    /* Export, then import into an empty list. */
    char path[1200];
    snprintf(path, sizeof(path), "%s/exported.json", dir);
    CHECK(store_export_sources(path, SOURCES_JSON) == 0);
    size_t len;
    char *txt = file_read(path, &len);
    CHECK(txt && strstr(txt, "\"disabled\"") != NULL);
    store_remove_source(1, 0);
    store_remove_source(0, 0);
    CHECK(store_source_count() == 0);
    int skipped = -1;
    CHECK(import_json(txt, len, &skipped) == 2 && skipped == 0);
    CHECK(store_source_count() == 2);
    CHECK(store_source_url_disabled("https://b.com/rss") && !store_source_url_disabled("https://a.com/rss"));
    free(txt);

    /* A synced file: a source turned off stays off after the next sync. */
    const char *sj = "{\"sources\":[{\"name\":\"C\",\"url\":\"https://c.com/rss\"}]}";
    CHECK(store_add_sync_file("https://files.example/s.json") == 0);
    CHECK(store_sync_imported("https://files.example/s.json", sj, strlen(sj), NULL, NULL) == 1);
    int c = -1;
    for (int i = 0; i < store_source_count(); i++)
        if (!strcmp(store_source(i)->url, "https://c.com/rss"))
            c = i;
    CHECK(c >= 0);
    store_set_source_disabled(c, 1);
    CHECK(store_sync_imported("https://files.example/s.json", sj, strlen(sj), NULL, NULL) == 1);
    CHECK(store_source_url_disabled("https://c.com/rss"));
    store_shutdown();
}

/* Suggested words: matching, saving, the two modes. */
/* Export as JSON or OPML, and import them back. */
static void test_import_export(const char *dir)
{
    CHECK(store_init(dir) == 0);
    int tech = 0;
    CHECK(tags_add("Tech", TAG_BLUE, &tech) == TAG_OK);
    CHECK(store_add_source("A", "https://a.com/rss", NULL) == SRC_ADDED);
    CHECK(store_add_source("B", "https://b.com/rss", NULL) == SRC_ADDED);
    CHECK(store_add_source("C", "https://c.com/rss", NULL) == SRC_ADDED);
    store_set_source_tag(0, tech);
    store_set_source_max(0, 25);
    store_set_source_disabled(1, 1);
    CHECK(tags_find(" tech ") == tech && tags_find("TECH") == tech);
    CHECK(tags_find("Nope") == 0 && tags_find(NULL) == 0);

    char json[1200], opml[1200];
    snprintf(json, sizeof(json), "%s/s.json", dir);
    snprintf(opml, sizeof(opml), "%s/s.opml", dir);
    CHECK(store_export_sources(json, SOURCES_JSON) == 0);
    CHECK(store_export_sources(opml, SOURCES_OPML) == 0);
    size_t jl = 0, ol = 0;
    char *jt = file_read(json, &jl), *ot = file_read(opml, &ol);
    CHECK(jt && ot);

    /* The sources and their tag go: the JSON brings everything back. */
    while (store_source_count())
        store_remove_source(0, 0);
    CHECK(tags_delete(tech) == TAG_OK && tags_count() == 0);
    srcfile_t f;
    int skipped = -1, made = -1;
    CHECK(srcfile_read_json(jt, jl, &f) == 3);
    CHECK(store_import_sources(&f, 1, &skipped, &made) == 3);
    srcfile_free(&f);
    CHECK(skipped == 0 && made == 1);
    CHECK(store_source_count() == 3);
    const tag_t *t = store_source_count() == 3 ? tags_by_id(store_source(0)->tag) : NULL;
    CHECK(t && strcmp(t->name, "Tech") == 0);
    CHECK(store_source_max(0) == 25 && store_source_max(1) == 0);
    CHECK(store_source(1)->disabled && !store_source(0)->disabled && !store_source(2)->disabled);
    CHECK(store_source(2)->tag == 0);

    /* The OPML: its folder becomes a tag only when asked. */
    while (store_source_count())
        store_remove_source(0, 0);
    CHECK(srcfile_read_opml(ot, ol, &f) == 3);
    CHECK(f.nfolders == 1);
    CHECK(store_import_sources(&f, 0, &skipped, &made) == 3 && made == 0);
    for (int i = 0; i < store_source_count(); i++)
        CHECK(store_source(i)->tag == 0 && !store_source(i)->disabled && store_source_max(i) == 0);
    CHECK(store_import_sources(&f, 1, &skipped, &made) == 0 && skipped == 3); /* all there already */
    while (store_source_count())
        store_remove_source(0, 0);
    int tags_before = tags_count();
    CHECK(store_import_sources(&f, 1, &skipped, &made) == 3 && made == 0); /* Tech is there */
    CHECK(tags_count() == tags_before);
    CHECK(store_source(0)->tag == tags_find("Tech") && store_source(1)->tag == 0);
    srcfile_free(&f);

    /* With no room for more tags, a new folder's sources come in untagged. */
    for (int i = 0; tags_count() < TAGS_MAX; i++) {
        char nm[16];
        snprintf(nm, sizeof(nm), "T%d", i);
        CHECK(tags_add(nm, TAG_RED, NULL) == TAG_OK);
    }
    const char *more = "<opml><body><outline text=\"Full\"><outline text=\"D\" xmlUrl=\"https://d.com/rss\"/></outline></body></opml>";
    CHECK(srcfile_read_opml(more, strlen(more), &f) == 1);
    CHECK(store_import_sources(&f, 1, &skipped, &made) == 1 && made == 0);
    CHECK(store_source(store_source_count() - 1)->tag == 0);
    srcfile_free(&f);
    free(jt);
    free(ot);
    store_shutdown();
}

static void test_keywords(const char *dir)
{
    CHECK(store_init(dir) == 0);
    CHECK(store_keyword_count() == 0 && store_suggest_mode() == SUGGEST_HIGHLIGHT);
    CHECK(!store_title_suggested("Anything"));
    CHECK(store_add_keyword("  Climate ") == 1);
    CHECK_STR(store_keyword(0), "Climate");
    CHECK(store_add_keyword("climate") == 0); /* same word */
    CHECK(store_add_keyword("   ") == 0);
    CHECK(store_add_keyword(NULL) == 0);
    /* Arabic with hamza and diacritics */
    CHECK(store_add_keyword("\xD8\xA3\xD9\x81\xD8\xBA\xD8\xA7\xD9\x86\xD8\xB3\xD8\xAA\xD8\xA7\xD9\x86") == 1); /* أفغانستان */
    CHECK(store_keyword_count() == 2);
    CHECK(store_title_suggested("New CLIMATE report"));
    CHECK(store_title_suggested("Climatechange")); /* part of a word counts too */
    CHECK(!store_title_suggested("Weather today"));
    /* افغانستان without hamza, with a diacritic: still matches */
    CHECK(store_title_suggested("\xD8\xA7\xD9\x84\xD8\xB9\xD9\x88\xD8\xAF\xD8\xA9 \xD8\xA5\xD9\x84\xD9\x89 "
                                "\xD8\xA7\xD9\x81\xD9\x8E\xD8\xBA\xD8\xA7\xD9\x86\xD8\xB3\xD8\xAA\xD8\xA7\xD9\x86"));
    CHECK(!store_title_suggested(""));
    CHECK(!store_title_suggested(NULL));
    store_set_suggest_mode(SUGGEST_TICK);
    store_save_settings();
    store_shutdown();
    CHECK(store_keyword_count() == 0 && store_suggest_mode() == SUGGEST_HIGHLIGHT);
    CHECK(store_init(dir) == 0);
    CHECK(store_keyword_count() == 2 && store_suggest_mode() == SUGGEST_TICK);
    CHECK_STR(store_keyword(0), "Climate");
    store_remove_keyword(0);
    CHECK(store_keyword_count() == 1 && !store_title_suggested("climate"));
    store_remove_keyword(5); /* out of range: nothing */
    CHECK(store_keyword_count() == 1);
    for (int i = 0; i < STORE_MAX_KEYWORDS + 5; i++) {
        char w[16];
        snprintf(w, sizeof(w), "w%d", i);
        store_add_keyword(w);
    }
    CHECK(store_keyword_count() == STORE_MAX_KEYWORDS);
    store_shutdown();
}


static void write_text(const char *dir, const char *rel, const char *txt)
{
    char p[600];
    snprintf(p, sizeof(p), "%s/%s", dir, rel);
    FILE *f = fopen(p, "w");
    if (f) {
        fputs(txt, f);
        fclose(f);
    }
}

/* Saves keep a backup; a damaged file falls back to it; with no usable copy
 * nothing is deleted automatically. */
static void test_safe_files(const char *dir)
{
    char p[600];
    CHECK(store_init(dir) == 0);
    CHECK(store_add_source("A", "https://a.example/feed.xml", NULL) == SRC_ADDED);
    CHECK(store_save_sources() == 0);
    CHECK(store_add_source("B", "https://b.example/feed.xml", NULL) == SRC_ADDED);
    CHECK(store_save_sources() == 0); /* the first save is now sources.json.bak */
    store_shutdown();
    snprintf(p, sizeof(p), "%s/sources.json.bak", dir);
    CHECK(file_exists(p));

    write_text(dir, "sources.json", ""); /* power lost while saving */
    CHECK(store_init(dir) == 0);
    CHECK(store_source_count() == 1); /* from the backup */
    CHECK(!store_data_damaged());
    store_shutdown();

    write_text(dir, "sources.json", "{\"sources\":[");
    write_text(dir, "sources.json.bak", "garbage");
    write_text(dir, "articles/0123456789abcdef.rsa", "body");
    CHECK(store_init(dir) == 0);
    CHECK(store_source_count() == 0);
    CHECK(store_data_damaged());
    snprintf(p, sizeof(p), "%s/sources.json.broken", dir);
    CHECK(file_exists(p));
    CHECK(store_add_defaults_if_new() == 0); /* not mistaken for a first start */
    store_prune();
    snprintf(p, sizeof(p), "%s/articles/0123456789abcdef.rsa", dir);
    CHECK(file_exists(p)); /* the unknown article file is not deleted */
    store_shutdown();
}

int main(void)
{
    char dir[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir))
        return 1;
    test_util();
    test_update();
    test_fonts_auto();
    test_whatsnew();
    test_parse_json();
    test_store(dir);
    char dir2[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir2))
        return 1;
    test_defaults(dir2);
    char dir3[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir3))
        return 1;
    test_manage(dir3);
    char dir4[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir4))
        return 1;
    test_search(dir4);
    char cmd0[256];
    char dir5[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir5))
        return 1;
    test_read_delete(dir5);
    char dir6[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir6))
        return 1;
    test_sync_files(dir6);
    test_export_names(dir6);
    char dir7[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir7))
        return 1;
    test_library(dir7);
    char dir8[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir8))
        return 1;
    test_words_keep(dir8);
    char dir9[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir9))
        return 1;
    test_filters(dir9);
    char dir10[] = "/tmp/pbrss-test-XXXXXX";
    if (!mkdtemp(dir10))
        return 1;
    test_disabled(dir10);
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir10);
    if (system(cmd0)) {
    }
    if (!mkdtemp(strcpy(dir10, "/tmp/pbrss-test-XXXXXX")))
        return 1;
    test_keywords(dir10);
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir10);
    if (system(cmd0)) {
    }
    if (!mkdtemp(strcpy(dir10, "/tmp/pbrss-test-XXXXXX")))
        return 1;
    test_import_export(dir10);
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir10);
    if (system(cmd0)) {
    }
    if (!mkdtemp(strcpy(dir10, "/tmp/pbrss-test-XXXXXX")))
        return 1;
    test_safe_files(dir10);
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir10);
    if (system(cmd0)) {
    }
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir9);
    if (system(cmd0)) {
    }
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir8);
    if (system(cmd0)) {
    }
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir7);
    if (system(cmd0)) {
    }
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir6);
    if (system(cmd0)) {
    }
    snprintf(cmd0, sizeof(cmd0), "rm -rf '%s'", dir5);
    if (system(cmd0)) {
    }
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir4);
    if (system(cmd)) {
    }
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir3);
    if (system(cmd)) {
    }
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir2);
    if (system(cmd)) {
    }
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    if (system(cmd)) {
    }
    CHECK_DONE();
}
