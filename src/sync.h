/* sync: Check feeds, and syncing a sources file.
 *
 * Check feeds works in two steps. sync_check downloads every turned-on feed
 * (one failing feed never stops the others) and collects the headlines that
 * are not saved yet. sync_download then saves the picked ones with their
 * full text and pictures, and prunes old articles.
 *
 * The refresh runs in a worker thread; its progress is published in a
 * mutex-guarded status table that the screen reads. */
#ifndef SYNC_H
#define SYNC_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int new_articles;    /* sync_download: saved */
    int headlines;       /* sync_check: headlines offered */
    int new_headlines;   /* sync_check: of those, not seen before */
    int ok_sources;      /* done, with or without new articles */
    int partial_sources; /* some articles or images failed */
    int failed_sources;
    int skipped_sources; /* not finished because the refresh was cancelled */
    int cancelled;
} sync_result_t;

/* State of one line of the refresh overlay. */
typedef enum {
    SS_WAITING = 0,
    SS_FEED,     /* downloading the feed */
    SS_ARTICLES, /* downloading articles: done of total */
    SS_DONE,     /* all total articles downloaded */
    SS_HEADLINES, /* feed read: total headlines offered, done of them new */
    SS_NO_NEW,   /* done, no new articles */
    SS_PARTIAL,  /* done, but some articles or images failed: ok of total */
    SS_FAILED,   /* error says why */
    SS_SKIPPED,  /* cancelled before it finished */
} sync_state_t;

typedef enum {
    SE_NONE = 0,
    SE_NO_INTERNET,
    SE_TIMEOUT,
    SE_NOT_FOUND,
    SE_INVALID_FEED,    /* not RSS or Atom */
    SE_INVALID_SOURCES, /* the sources file is not a valid sources JSON */
    SE_SERVER,
    SE_UNKNOWN,
} sync_error_t;

typedef struct {
    const char *name; /* valid until sync_status_free */
    sync_state_t state;
    int done, ok, total; /* articles processed, fully downloaded, to download */
    sync_error_t error;
} sync_row_t;

/* Shared between the refresh (worker thread) and the screen (main thread). */
typedef struct sync_status sync_status_t;

/* One line per source. */
sync_status_t *sync_status_new(void);
/* Only after the refresh has finished. */
void sync_status_free(sync_status_t *st);
/* Copies the lines (rows: malloc'd array) and the outcome. Returns a
 * number that changes whenever anything changed. */
unsigned sync_status_get(sync_status_t *st, sync_row_t **rows, int *nrows, int *finished, sync_result_t *res);
/* Asks the refresh to stop: downloads are aborted, unfinished lines become
 * skipped. Safe from any thread. */
void sync_status_cancel(sync_status_t *st);
/* Sets a line (used by the refresh, and by tests to stage the overlay). */
void sync_status_set(sync_status_t *st, int row, sync_state_t state, int done, int ok, int total,
                     sync_error_t error);
void sync_status_finish(sync_status_t *st, const sync_result_t *res);

/* Reads the sources file url (http(s), file:// or a path) and replaces the
 * sources that came from it. Returns the number of sources in the file, or
 * -1 (*err says why). err, added and removed may be NULL. */
int sync_import(const char *url);
int sync_import_ex(const char *url, sync_error_t *err, int *added, int *removed);

/* Both steps, downloading every headline (command-line tools): progress
 * of the check in st. Returns 0, or -1 if nothing could be downloaded. */
int sync_run(sync_status_t *st, sync_result_t *res);

/* One headline offered by sync_check. */
typedef struct {
    char *source_url, *source_name;
    char id[17];
    char *title, *link, *content, *summary, *image_url;
    int64_t date;
    int feed_pos;  /* position in its feed (keeps feed order for undated items) */
    int is_new;    /* not shown on a headlines page before (seen.json) */
    int suggested; /* the title has one of the suggested words (and no excluded one) */
    int excluded;  /* the title has one of the excluded words: hidden, never ticked */
    int picked;    /* to download */
} headline_t;

typedef struct {
    headline_t *items;
    int n;
    char **ok_sources; /* feeds read without error (for seen.json) */
    int nok;
} headlines_t;

void headlines_free(headlines_t *h);

/* Step 1: reads every turned-on feed, one status line each (SS_HEADLINES,
 * SS_NO_NEW or SS_FAILED), and fills out with the headlines that are not
 * saved and were not deleted by the user, from the newest 50 items of each
 * feed (or the source's maximum, when lower), grouped by source (sources order), new ones first. Suggested
 * ones are picked when the suggest mode is SUGGEST_TICK. Returns 0, or -1
 * if no feed could be read. */
int sync_check(sync_status_t *st, headlines_t *out, sync_result_t *res);

/* A status with one line per source that has picked headlines (step 2). */
sync_status_t *sync_status_new_download(const headlines_t *hl);

/* Step 2: downloads and saves the picked headlines, publishing progress per
 * source in st (from sync_status_new_download; NULL is fine), then prunes.
 * Returns 0, or -1 if nothing could be saved. */
int sync_download(sync_status_t *st, const headlines_t *hl, sync_result_t *res);

/* Downloads one article again (from a note whose article was deleted):
 * forgets that it was deleted, then saves it with its source (from the feed
 * when the item is still in it, else from its page), or as kept when the
 * source is gone. Returns 1 or 0 (some pictures failed) when saved, or -1
 * (*err says why; err may be NULL). */
int sync_download_one(const char *id, const char *link, const char *title, const char *source_url,
                      const char *source_name, sync_error_t *err);

/* Builds article text for one feed item (exposed for tests): uses the
 * feed's full content when it is substantial, else the page text if given. */
char *sync_article_text(const char *title, const char *content_html, const char *summary_html,
                        const char *page_html, size_t page_len);

#endif
