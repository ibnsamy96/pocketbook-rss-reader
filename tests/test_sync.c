/* Check feeds in two steps against feeds served locally (run_sync_test.sh):
 * headlines, turned-off and failing sources, suggested words, seen ids,
 * downloading only the picked ones, deleted articles not offered again, and
 * downloading one again from its note. Also an update from a fake release
 * (tests/data/download/v9.9.9): installed, cancelled while downloading, and
 * cancelled while installing (everything put back). */
#include "check.h"
#include "net.h"
#include "notes.h"
#include "store.h"
#include "tags.h"
#include "sha256.h"
#include "sync.h"
#include "update.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* ---- updates */

static const char *const upd_body[3] = {"new app\n", "new cert\n", "extra\n"};

static void upd_info(update_info_t *u, update_file_t *files)
{
    static const char *asset[3] = {"rssreader-app.bin", "cacert.pem", "extra.txt"};
    static const char *path[3] = {"rssreader.app", "rssreader/cacert.pem", "rssreader/extra.txt"};
    memset(u, 0, sizeof(*u));
    snprintf(u->version, sizeof(u->version), "9.9.9");
    for (int i = 0; i < 3; i++) {
        files[i].asset = (char *)asset[i];
        files[i].path = (char *)path[i];
        files[i].size = (long)strlen(upd_body[i]);
        files[i].optional = 0;
        sha256_hex(upd_body[i], strlen(upd_body[i]), files[i].sha256);
    }
    u->files = files;
    u->nfiles = 3;
}

/* An installed app: rssreader.app and rssreader/cacert.pem, the old ones. */
static void upd_apps(char *apps)
{
    char p[600];
    strcpy(apps, "/tmp/pbrss-upd-XXXXXX");
    if (!mkdtemp(apps))
        return;
    snprintf(p, sizeof(p), "%s/rssreader", apps);
    mkdir(p, 0755);
    snprintf(p, sizeof(p), "%s/rssreader.app", apps);
    file_write(p, "old app\n", 8);
    snprintf(p, sizeof(p), "%s/rssreader/cacert.pem", apps);
    file_write(p, "old cert\n", 9);
}

static int upd_is(const char *apps, const char *rel, const char *want)
{
    char p[600];
    snprintf(p, sizeof(p), "%s/%s", apps, rel);
    size_t len = 0;
    char *d = file_read(p, &len);
    int ok = want ? d && len == strlen(want) && !memcmp(d, want, len) : !d && !file_exists(p);
    free(d);
    return ok;
}

/* No .new or .old left next to the files. */
static int upd_clean(const char *apps)
{
    static const char *rel[] = {"rssreader.app", "rssreader/cacert.pem", "rssreader/extra.txt"};
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 2; k++) {
            char p[600];
            snprintf(p, sizeof(p), "%s/%s%s", apps, rel[i], k ? ".old" : ".new");
            if (file_exists(p))
                return 0;
        }
    return 1;
}

static void upd_rm(const char *apps)
{
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", apps);
    if (system(cmd)) {
    }
}

static int upd_flag;
static long upd_cancel_at; /* install step that sets the flag */

static void upd_progress(update_phase_t phase, long done, long total, int file, int files, void *ud)
{
    (void)total;
    (void)file;
    (void)files;
    (void)ud;
    if (phase == UPD_PHASE_INSTALL && done == upd_cancel_at)
        __atomic_store_n(&upd_flag, 1, __ATOMIC_RELAXED);
}

static void test_update(const char *base)
{
    update_set_base_url(base);
    update_info_t u;
    update_file_t files[3];
    upd_info(&u, files);
    char apps[64];

    /* Installed: the new files in place, nothing left over. */
    upd_apps(apps);
    upd_flag = 0;
    upd_cancel_at = -1;
    CHECK(update_install(&u, apps, upd_progress, NULL, &upd_flag) == UPD_OK);
    CHECK(upd_is(apps, "rssreader.app", "new app\n"));
    CHECK(upd_is(apps, "rssreader/cacert.pem", "new cert\n"));
    CHECK(upd_is(apps, "rssreader/extra.txt", "extra\n"));
    CHECK(upd_clean(apps));
    upd_rm(apps);

    /* Cancelled before anything was downloaded. */
    upd_apps(apps);
    upd_flag = 1;
    CHECK(update_install(&u, apps, upd_progress, NULL, &upd_flag) == UPD_CANCELLED);
    CHECK(upd_is(apps, "rssreader.app", "old app\n"));
    CHECK(upd_is(apps, "rssreader/cacert.pem", "old cert\n"));
    CHECK(upd_is(apps, "rssreader/extra.txt", NULL));
    CHECK(upd_clean(apps));
    upd_rm(apps);

    /* Cancelled while installing, after two of the three files: put back
     * (the old cacert.pem returns, the new extra.txt goes). */
    upd_apps(apps);
    upd_flag = 0;
    upd_cancel_at = 2;
    CHECK(update_install(&u, apps, upd_progress, NULL, &upd_flag) == UPD_CANCELLED);
    CHECK(upd_is(apps, "rssreader.app", "old app\n"));
    CHECK(upd_is(apps, "rssreader/cacert.pem", "old cert\n"));
    CHECK(upd_is(apps, "rssreader/extra.txt", NULL));
    CHECK(upd_clean(apps));
    upd_rm(apps);

    /* After the last file a cancel is too late: the update finishes. */
    upd_apps(apps);
    upd_flag = 0;
    upd_cancel_at = 3;
    CHECK(update_install(&u, apps, upd_progress, NULL, &upd_flag) == UPD_OK);
    CHECK(upd_is(apps, "rssreader.app", "new app\n"));
    CHECK(upd_clean(apps));

    /* Leftovers of a power cut: .new deleted, .old put back where its file
     * is missing and deleted where it is not; articles untouched. */
    {
        char p[600];
        snprintf(p, sizeof(p), "%s/rssreader.app.old", apps);
        file_write(p, "x", 1);
        snprintf(p, sizeof(p), "%s/rssreader/cacert.pem", apps);
        unlink(p);
        snprintf(p, sizeof(p), "%s/rssreader/cacert.pem.old", apps);
        file_write(p, "old cert\n", 9);
        snprintf(p, sizeof(p), "%s/rssreader/extra.txt.new", apps);
        file_write(p, "x", 1);
        snprintf(p, sizeof(p), "%s/rssreader/articles", apps);
        mkdir(p, 0755);
        snprintf(p, sizeof(p), "%s/rssreader/articles/a.new", apps);
        file_write(p, "x", 1);
        CHECK(update_clean_leftovers(apps) == 3);
        CHECK(upd_is(apps, "rssreader.app", "new app\n"));
        CHECK(upd_is(apps, "rssreader/cacert.pem", "old cert\n"));
        CHECK(upd_clean(apps));
        CHECK(upd_is(apps, "rssreader/articles/a.new", "x"));
    }
    upd_rm(apps);
    update_set_base_url(NULL);
}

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
    test_update(argv[1]);
    store_shutdown();
    net_shutdown();
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    if (system(cmd)) {
    }
    CHECK_DONE();
}
