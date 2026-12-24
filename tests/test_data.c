/* 1.4 data: stars, reading position, excluded words, preferences, notes and
 * reading statistics. */
#include "cJSON.h"
#include "export.h"
#include "check.h"
#include "notes.h"
#include "prefs.h"
#include "stats.h"
#include "store.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static article_t mk(const char *seed, const char *src, int64_t date)
{
    article_t a;
    memset(&a, 0, sizeof(a));
    hash_hex(seed, a.id);
    a.source_url = (char *)src;
    a.source_name = "S";
    a.title = (char *)seed;
    a.link = "https://x/";
    a.summary = "sum";
    a.date = date;
    a.words = -1;
    return a;
}

static void test_articles(const char *dir)
{
    CHECK(store_init(dir) == 0);
    const char *src = "https://a.example/rss";
    CHECK(store_add_source("A", src, NULL) == SRC_ADDED);
    for (int i = 0; i < 6; i++) {
        char seed[16];
        snprintf(seed, sizeof(seed), "art%d", i);
        article_t a = mk(seed, src, 1000 + i);
        CHECK(store_add_article(&a, "one two three") == 0);
    }
    /* Newest first: index 5 is art0, the oldest. */
    int oldest = store_article_count() - 1;
    store_set_starred(oldest, 1);
    store_set_position(0, 120, 40);
    store_set_position(0, 30, 20); /* progress keeps the furthest */
    store_set_last_read(0, 5555);
    store_set_read(1, 1);
    CHECK(store_article(0)->pos == 30 && store_article(0)->progress == 40);
    CHECK(store_article(1)->progress == 100);
    store_set_read(1, 0);
    CHECK(store_article(1)->progress == 100); /* unread keeps the position */
    char starred_id[17];
    memcpy(starred_id, store_article(oldest)->id, 17);
    /* Star filter */
    store_set_filter_star(FILTER_STAR_ONLY);
    CHECK(store_filter_active());
    CHECK(store_article_matches(oldest) && !store_article_matches(0));
    store_set_filter_star(FILTER_STAR_NOT);
    CHECK(!store_article_matches(oldest) && store_article_matches(0));
    store_save_index();
    store_save_sources();
    store_save_settings();
    store_shutdown();
    CHECK(store_init(dir) == 0);
    CHECK(store_filter_star() == FILTER_STAR_NOT);
    store_set_filter_star(FILTER_STAR_ALL);
    CHECK(!store_filter_active());
    int k = store_find_article(starred_id);
    CHECK(k >= 0 && store_article(k)->starred);
    CHECK(store_article(0)->pos == 30 && store_article(0)->progress == 40 && store_article(0)->last_read == 5555);
    /* Pruning to 2 per source keeps the starred one too, without counting it. */
    store_prune(2);
    CHECK(store_article_count() == 3);
    CHECK(store_find_article(starred_id) >= 0);
    store_shutdown();
}

static void test_excluded(const char *dir)
{
    CHECK(store_init(dir) == 0);
    CHECK(store_words_count(KW_EXCLUDE) == 0);
    CHECK(store_add_word(KW_EXCLUDE, " Football ") == 1);
    CHECK(store_add_word(KW_EXCLUDE, "football") == 0);
    CHECK(store_add_word(KW_SUGGEST, "football") == 1); /* separate lists */
    CHECK(store_title_excluded("FOOTBALL scores"));
    CHECK(!store_title_excluded("Weather"));
    /* Arabic: كرة القدم, matched with hamza and diacritics folded */
    CHECK(store_add_word(KW_EXCLUDE, "\xD8\xA7\xD9\x84\xD8\xA3\xD9\x87\xD9\x84\xD9\x8A") == 1); /* الأهلي */
    CHECK(store_title_excluded("\xD9\x81\xD9\x88\xD8\xB2 \xD8\xA7\xD9\x84\xD8\xA7\xD9\x87\xD9\x84\xD9\x8A")); /* فوز الاهلي */
    store_save_settings();
    store_shutdown();
    CHECK(store_words_count(KW_EXCLUDE) == 0);
    CHECK(store_init(dir) == 0);
    CHECK(store_words_count(KW_EXCLUDE) == 2 && store_words_count(KW_SUGGEST) == 1);
    CHECK_STR(store_word(KW_EXCLUDE, 0), "Football");
    store_remove_word(KW_EXCLUDE, 0);
    CHECK(!store_title_excluded("football"));
    store_shutdown();
}

static void test_prefs(const char *dir)
{
    CHECK(store_init(dir) == 0);
    /* Defaults (also for 1.3 settings without these keys) */
    CHECK(prefs_theme_mode() == THEME_DEVICE && prefs_reading_mode() == RM_STANDARD);
    CHECK(prefs_reading()->body == 100 && prefs_reading()->align == ALIGN_START);
    CHECK(!prefs_zen() && prefs_notes_view() == NOTES_BY_ARTICLE);
    CHECK(prefs_set_custom_colors(255, 200) == -1); /* too close */
    CHECK(prefs_set_custom_colors(0, 0xDD) == 0);
    prefs_set_theme_mode(THEME_CUSTOM);
    prefs_set_reading_mode(RM_EASY);
    CHECK(prefs_reading()->line == 165 && prefs_reading()->word == 35);
    reading_prefs_t r = *prefs_reading();
    r.body = 120;
    prefs_set_reading(&r);
    CHECK(prefs_reading_mode() == RM_CUSTOM);
    r = *prefs_mode_preset(RM_LARGE);
    prefs_set_reading(&r);
    CHECK(prefs_reading_mode() == RM_LARGE); /* values equal to a preset are that mode */
    r.body = 9999;
    r.line = 1;
    prefs_set_reading(&r);
    CHECK(prefs_reading()->body == READ_SIZE_MAX && prefs_reading()->line == 100);
    prefs_set_zen(1);
    prefs_set_notes_view(NOTES_ALL);
    notes_export_prefs_t e = {NEXP_MD, NGROUP_DATE, 0, 0};
    prefs_set_notes_export(&e);
    CHECK(prefs_notes_export()->include == NINC_QUOTES); /* never nothing */
    store_save_settings();
    store_shutdown();
    CHECK(prefs_theme_mode() == THEME_DEVICE);
    CHECK(store_init(dir) == 0);
    CHECK(prefs_theme_mode() == THEME_CUSTOM && prefs_custom_bg() == 0 && prefs_custom_fg() == 0xDD);
    CHECK(prefs_reading()->body == READ_SIZE_MAX && prefs_reading_mode() == RM_CUSTOM);
    CHECK(prefs_zen() && prefs_notes_view() == NOTES_ALL);
    CHECK(prefs_notes_export()->format == NEXP_MD && prefs_notes_export()->group == NGROUP_DATE);
    store_shutdown();
}

/* export.c saves files there; only the text exports are tested here. */
const char *platform_storage_root(void);
const char *platform_storage_root(void) { return "/tmp"; }

static void test_notes(const char *dir)
{
    CHECK(store_init(dir) == 0);
    const char *src = "https://n.example/rss";
    store_add_source("N", src, NULL);
    article_t a = mk("noted", src, 2000);
    a.title = "A noted article";
    CHECK(store_add_article(&a, "Hello wonderful world") == 0);
    CHECK(notes_add(a.id, 6, 15, "wonderful", NULL) == 0);
    CHECK(notes_add(a.id, 0, 5, "Hello", "a greeting") == 1);
    CHECK(notes_add(a.id, 5, 5, "x", NULL) == -1);     /* empty range */
    CHECK(notes_add("0000000000000000", 0, 1, "x", NULL) == -1); /* unknown article */
    CHECK(notes_add(a.id, 0, 1, "", NULL) == -1);
    int wn;
    CHECK(notes_count_for(a.id, &wn) == 2 && wn == 1);
    const note_t *n = notes_get(1);
    CHECK_STR(n->note, "a greeting");
    CHECK(n->created > 0 && n->edited == 0);
    CHECK_STR(n->article_title, "A noted article");
    notes_set_note(0, "  ");
    CHECK(notes_get(0)->note != NULL); /* kept as typed (trimmed by the UI) */
    notes_set_note(0, "");
    CHECK(notes_get(0)->note == NULL && notes_get(0)->edited > 0);
    char id1[17];
    memcpy(id1, notes_get(1)->id, 17);
    CHECK(strcmp(notes_get(0)->id, id1) != 0);
    /* Text and Markdown exports: in text order inside an article, with the
     * parts asked for. */
    {
        int all[2] = {0, 1};
        char *md = export_notes_text(all, 2, 1, NGROUP_ARTICLE, 1, NINC_QUOTES | NINC_NOTES | NINC_SOURCE);
        CHECK(md && strstr(md, "## A noted article") && strstr(md, "> Hello") && strstr(md, "> wonderful"));
        CHECK(md && strstr(md, "> Hello") < strstr(md, "> wonderful"));
        CHECK(md && strstr(md, "a greeting") && strstr(md, "<https://"));
        free(md);
        char *txt = export_notes_text(all, 2, 0, NGROUP_NONE, 1, NINC_NOTES);
        CHECK(txt && !strstr(txt, "wonderful") && strstr(txt, "a greeting") && !strstr(txt, "=="));
        free(txt);
    }
    CHECK(notes_save() == 0);
    /* Deleting the article keeps its notes. */
    char *ids[1] = {a.id};
    store_delete_articles(ids, 1);
    CHECK(notes_count() == 2 && notes_article_deleted(notes_get(0)));
    store_shutdown();
    CHECK(notes_count() == 0);
    CHECK(store_init(dir) == 0);
    CHECK(notes_count() == 2);
    int k = notes_find(id1);
    CHECK(k >= 0 && !strcmp(notes_get(k)->quote, "Hello") && notes_get(k)->start == 0 && notes_get(k)->end == 5);
    CHECK_STR(notes_get(k)->article_title, "A noted article");
    CHECK(notes_article_deleted(notes_get(k)));
    notes_remove(k);
    CHECK(notes_count() == 1 && notes_find(id1) < 0);
    notes_remove(7);
    CHECK(notes_count() == 1);
    store_shutdown();
}

static time_t at(int y, int m, int d, int h)
{
    struct tm tm;
    memset(&tm, 0, sizeof(tm));
    tm.tm_year = y - 1900;
    tm.tm_mon = m - 1;
    tm.tm_mday = d;
    tm.tm_hour = h;
    tm.tm_isdst = -1;
    return mktime(&tm);
}

static void test_stats(const char *dir)
{
    CHECK(store_init(dir) == 0);
    stats_summary_t s;
    time_t now = at(2026, 12, 24, 21);
    stats_compute(&s, now);
    CHECK(s.total_sec == 0 && s.streak == 0 && s.wpm == 0);
    /* Read on Dec 20, 21 (a two-day run), then 23 and 24 (the current streak). */
    stats_page_view("aaaaaaaaaaaaaaaa", "srcA", 120, at(2026, 12, 20, 8));
    stats_page_view("aaaaaaaaaaaaaaaa", "srcA", 9999, at(2026, 12, 21, 8)); /* capped */
    stats_page_view("bbbbbbbbbbbbbbbb", "srcB", 60, at(2026, 12, 23, 22));
    stats_page_view("bbbbbbbbbbbbbbbb", "srcB", 240, at(2026, 12, 24, 22));
    stats_opened("aaaaaaaaaaaaaaaa", "srcA", at(2026, 12, 20, 8));
    stats_opened("bbbbbbbbbbbbbbbb", "srcB", at(2026, 12, 23, 22));
    stats_finished("aaaaaaaaaaaaaaaa", "srcA", 840, at(2026, 12, 21, 9));
    stats_finished("aaaaaaaaaaaaaaaa", "srcA", 9999, at(2026, 12, 22, 9)); /* once only */
    stats_page_view("aaaaaaaaaaaaaaaa", "srcA", 0, now); /* nothing */
    stats_downloaded(5, 2, at(2026, 12, 24, 7));
    stats_deleted(3);
    stats_compute(&s, now);
    CHECK(s.total_sec == 120 + STATS_PAGE_CAP + 60 + 240);
    CHECK(s.today_sec == 240);
    CHECK(s.week_sec == s.total_sec);
    CHECK(s.reading_days == 4 && s.streak == 2 && s.best_streak == 2);
    CHECK(s.last14[13] == 240 && s.last14[12] == 60 && s.last14[11] == 0 && s.last14[9] == 120);
    CHECK(s.hours[8] == 120 + STATS_PAGE_CAP && s.hours[22] == 300);
    CHECK(s.opened == 2 && s.finished == 1);
    CHECK(s.words_read == 840 && s.wpm == 840 * 60 / (120 + STATS_PAGE_CAP));
    CHECK(s.longest_words == 840 && !strcmp(s.longest_id, "aaaaaaaaaaaaaaaa"));
    CHECK(s.downloaded == 5 && s.suggested_downloaded == 2 && s.deleted == 3 && s.downloads12[11] == 5);
    CHECK(stats_source_seconds("srcB") == 300 && stats_source_finished("srcA") == 1);
    CHECK(stats_article_seconds("bbbbbbbbbbbbbbbb") == 300);
    /* A week later without reading: the streak is gone, the best stays. */
    stats_compute(&s, at(2027, 1, 2, 12));
    CHECK(s.streak == 0 && s.best_streak == 2 && s.week_sec == 0);
    CHECK(stats_save() == 0);
    store_shutdown();
    CHECK(store_init(dir) == 0);
    stats_compute(&s, now);
    CHECK(s.total_sec == 120 + STATS_PAGE_CAP + 60 + 240 && s.streak == 2 && s.finished == 1 && s.deleted == 3);
    CHECK(s.weekdays[4] == 240); /* Dec 24 2026 is a Thursday */
    store_shutdown();
}

static char *tmpdir(void)
{
    static char d[64];
    snprintf(d, sizeof(d), "/tmp/pbrss-data-XXXXXX");
    return mkdtemp(d) ? d : NULL;
}

int main(void)
{
    setenv("TZ", "UTC", 1);
    tzset();
    char *d;
    char cmd[128];
#define RUN(fn)                                                                                    \
    if ((d = tmpdir())) {                                                                          \
        fn(d);                                                                                     \
        snprintf(cmd, sizeof(cmd), "rm -rf '%s'", d);                                              \
        if (system(cmd)) {                                                                         \
        }                                                                                          \
    }
    RUN(test_articles);
    RUN(test_excluded);
    RUN(test_prefs);
    RUN(test_notes);
    RUN(test_stats);
    CHECK_DONE();
}
