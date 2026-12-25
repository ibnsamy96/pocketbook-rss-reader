/* Check feeds in two steps against feeds served locally (run_sync_test.sh):
 * headlines, turned-off and failing sources, suggested words, seen ids,
 * downloading only the picked ones, deleted articles not offered again, and
 * downloading one again from its note. */
#include "check.h"
#include "net.h"
#include "notes.h"
#include "store.h"
#include "tags.h"
#include "sync.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <base-url>\n", argv[0]);
        return 2;
    }
    char dir[] = "/tmp/pbrss-sync-XXXXXX";
    if (!mkdtemp(dir))
        return 1;
    net_init(NULL);
    CHECK(store_init(dir) == 0);
    char a[512], bad[512], off[512];
    snprintf(a, sizeof(a), "%s/check.xml", argv[1]);
    snprintf(bad, sizeof(bad), "%s/no-such-feed.xml", argv[1]);
    snprintf(off, sizeof(off), "%s/rss_ar.xml", argv[1]);
    CHECK(store_add_source("A", a, NULL) == SRC_ADDED);
    CHECK(store_add_source("Missing", bad, NULL) == SRC_ADDED);
    CHECK(store_add_source("Off", off, NULL) == SRC_ADDED);
    store_set_source_disabled(2, 1);
    store_add_keyword("solar");
    store_set_suggest_mode(SUGGEST_TICK);

    /* Step 1 */
    sync_status_t *st = sync_status_new();
    headlines_t hl;
    sync_result_t res;
    CHECK(sync_check(st, &hl, &res) == 0);
    CHECK(hl.n == 3);
    CHECK(res.headlines == 3 && res.new_headlines == 3);
    CHECK(res.ok_sources == 1 && res.failed_sources == 1);
    CHECK(hl.nok == 1 && hl.nok && !strcmp(hl.ok_sources[0], a));
    sync_row_t *rows;
    int nrows, finished;
    sync_status_get(st, &rows, &nrows, &finished, NULL);
    CHECK(nrows == 2 && finished); /* the turned-off source has no line */
    if (nrows == 2) {
        CHECK(rows[0].state == SS_HEADLINES && rows[0].total == 3 && rows[0].done == 3);
        CHECK(rows[1].state == SS_FAILED);
    }
    free(rows);
    sync_status_free(st);
    int suggested = -1;
    for (int i = 0; i < hl.n; i++) {
        CHECK(!strcmp(hl.items[i].source_url, a));
        CHECK(hl.items[i].is_new);
        if (hl.items[i].suggested)
            suggested = i;
    }
    CHECK(suggested >= 0 && hl.items[suggested].picked);
    CHECK(suggested >= 0 && strstr(hl.items[suggested].title, "Solar") != NULL);
    for (int i = 0; i < hl.n; i++)
        if (i != suggested)
            CHECK(!hl.items[i].picked && !hl.items[i].suggested);
    CHECK(hl.items[0].content != NULL); /* kept for step 2: no second download of the feed */

    /* Step 2: only the picked one is saved. */
    st = sync_status_new_download(&hl);
    sync_status_get(st, &rows, &nrows, &finished, NULL);
    CHECK(nrows == 1 && !finished);
    free(rows);
    CHECK(sync_download(st, &hl, &res) == 0);
    CHECK(res.new_articles == 1 && res.ok_sources == 1);
    sync_status_get(st, &rows, &nrows, &finished, NULL);
    CHECK(nrows == 1 && finished && rows[0].state == SS_DONE && rows[0].total == 1);
    free(rows);
    sync_status_free(st);
    CHECK(store_article_count() == 1);
    char *body = store_load_body(hl.items[suggested].id);
    CHECK(body && strstr(body, "Solar panels") != NULL);
    free(body);

    /* Shown on the page: seen. The next check offers the other two, not new. */
    for (int i = 0; i < hl.n; i++)
        store_seen_mark(hl.items[i].id, hl.items[i].source_url);
    char deleted_id[17];
    memcpy(deleted_id, hl.items[suggested].id, 17);
    headlines_free(&hl);
    CHECK(sync_check(NULL, &hl, &res) == 0);
    CHECK(hl.n == 2 && res.new_headlines == 0);
    for (int i = 0; i < hl.n; i++)
        CHECK(!hl.items[i].is_new && strcmp(hl.items[i].id, deleted_id) != 0);

    /* Deleted by the user: not offered again either. */
    char *ids[1] = {deleted_id};
    store_delete_articles(ids, 1);
    CHECK(store_article_count() == 0);
    headlines_free(&hl);
    CHECK(sync_check(NULL, &hl, &res) == 0);
    CHECK(hl.n == 2);
    for (int i = 0; i < hl.n; i++)
        CHECK(strcmp(hl.items[i].id, deleted_id) != 0);

    /* An excluded word wins over a suggested one: never suggested or ticked. */
    {
        headlines_t ex;
        store_add_word(KW_SUGGEST, "weather");
        store_add_word(KW_EXCLUDE, "WEATHER");
        CHECK(sync_check(NULL, &ex, &res) == 0);
        int found = 0;
        for (int i = 0; i < ex.n; i++) {
            int w = strstr(ex.items[i].title, "weather") != NULL;
            found += w;
            CHECK(ex.items[i].excluded == w);
            if (w)
                CHECK(!ex.items[i].suggested && !ex.items[i].picked);
        }
        CHECK(found == 1);
        headlines_free(&ex);
        store_remove_word(KW_EXCLUDE, 0);
        store_remove_word(KW_SUGGEST, store_words_count(KW_SUGGEST) - 1);
    }

    /* Seen ids a feed no longer has are forgotten. */
    char keep[1][17];
    memcpy(keep[0], hl.items[0].id, 17);
    store_seen_prune_source(a, (const char(*)[17])keep, 1);
    CHECK(store_seen_count() == 1 && store_seen(keep[0]));
    CHECK(store_save_seen() == 0);
    CHECK(store_save_sources() == 0);
    store_shutdown();
    CHECK(store_init(dir) == 0);
    CHECK(store_seen_count() == 1 && store_seen(keep[0]));

    /* Both steps at once (command-line tools): all of them. The source's
     * tag goes on every article it downloads. */
    int tag = 0;
    CHECK(tags_add("Feed A", TAG_BLUE, &tag) == TAG_OK);
    store_set_source_tag(0, tag); /* "A" */
    CHECK(sync_run(NULL, &res) == 0); /* -1 only when nothing could be read */
    CHECK(res.new_articles == 2 && res.failed_sources == 1);
    CHECK(res.new_articles == 2);
    CHECK(store_article_count() == 2);
    CHECK(store_tag_article_count(tag) == 2);

    /* A deleted article downloaded again from its note: from its feed, with
     * its tag from the source, and the highlight moved to its text. */
    int ci = -1;
    for (int i = 0; i < store_article_count(); i++)
        if (!strcmp(store_article(i)->title, "Council agrees on a new budget"))
            ci = i;
    CHECK(ci >= 0);
    if (ci >= 0) {
        char cid[17], *ids[1] = {cid};
        memcpy(cid, store_article(ci)->id, 17);
        CHECK(notes_add(cid, 2, 9, "three hours", "how long") >= 0);
        store_delete_articles(ids, 1);
        CHECK(store_find_article(cid) < 0 && store_is_deleted(cid));
        CHECK(notes_article_deleted(notes_get(0)));
        sync_error_t e;
        CHECK(sync_download_one(cid, NULL, "Council agrees on a new budget", a, "A", &e) >= 0);
        int k = store_find_article(cid);
        CHECK(k >= 0 && !store_is_deleted(cid) && !store_article(k)->kept);
        CHECK(k >= 0 && store_article_has_tag(k, tag) && !store_article_hand_tagged(k));
        CHECK(!notes_article_deleted(notes_get(0)));
        char *body = store_load_body(cid);
        CHECK(body && notes_reanchor(cid, body) == 1);
        const note_t *n = notes_get(0);
        CHECK(n && n->end - n->start == 11 && n->start != 2);
        CHECK(notes_reanchor(cid, "nothing of it") == 0);
        free(body);
        /* Already saved: nothing to do. */
        CHECK(sync_download_one(cid, NULL, NULL, a, "A", NULL) == 1);

        /* Its source deleted: from its page, kept so it is not pruned. */
        char page[512];
        snprintf(page, sizeof(page), "%s/page_cp1256.html", argv[1]);
        store_delete_articles(ids, 1);
        store_remove_source(0, 0);
        store_prune();
        CHECK(sync_download_one(cid, page, "Council", a, "A", &e) >= 0);
        k = store_find_article(cid);
        CHECK(k >= 0 && store_article(k)->kept);
        store_prune();
        CHECK(store_find_article(cid) >= 0);
        /* No link and no source: nothing to download from. */
        store_delete_articles(ids, 1);
        CHECK(sync_download_one(cid, NULL, "Council", a, "A", &e) == -1 && e == SE_NOT_FOUND);
        CHECK(store_is_deleted(cid));
        /* A page that does not answer. */
        snprintf(page, sizeof(page), "%s/no-such-page.html", argv[1]);
        CHECK(sync_download_one(cid, page, "Council", a, "A", &e) == -1 && e != SE_NONE);
        CHECK(store_find_article(cid) < 0 && store_is_deleted(cid));
    }
    headlines_free(&hl);
    store_shutdown();
    net_shutdown();
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    if (system(cmd)) {
    }
    CHECK_DONE();
}
