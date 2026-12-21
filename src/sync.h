/* sync: the Refresh action. Re-syncs the imported sources file, then
 * downloads every feed (one failing feed never stops the others), saves new
 * articles with their full text and image, and prunes old ones.
 *
 * The refresh runs in a worker thread; its progress is published in a
 * mutex-guarded status table that the screen reads. */
#ifndef SYNC_H
#define SYNC_H

#include <stddef.h>

typedef struct {
    int new_articles;
    int ok_sources;      /* done, with or without new articles */
    int partial_sources; /* some articles or images failed */
    int failed_sources;
    int skipped_sources; /* not finished because the refresh was cancelled */
    int import_status;   /* 0 = no import URL, 1 = synced, -1 = failed */
    int import_count;
    int cancelled;
} sync_result_t;

/* State of one line of the refresh overlay. */
typedef enum {
    SS_WAITING = 0,
    SS_FEED,     /* downloading the feed (or the sources file) */
    SS_ARTICLES, /* downloading articles: done of total */
    SS_DONE,     /* all total articles downloaded (or the sources file read) */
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
    int is_import;    /* the sources file line */
    sync_state_t state;
    int done, ok, total; /* articles processed, fully downloaded, to download */
    sync_error_t error;
} sync_row_t;

/* Shared between the refresh (worker thread) and the screen (main thread). */
typedef struct sync_status sync_status_t;

/* One line for the sources file (if one is set) and one per source. */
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

/* Downloads the import JSON (http(s) or a file) and replaces the imported
 * sources. Returns the number of sources in the file, or -1 (*err says why;
 * err may be NULL). */
int sync_import(const char *url);
int sync_import_ex(const char *url, sync_error_t *err);

/* Runs a full refresh: the sources file first, then every source (one
 * failing source never stops the others), saving as it goes. Progress and
 * the outcome are published in st. Returns 0, or -1 if nothing could be
 * downloaded. */
int sync_run(sync_status_t *st, sync_result_t *res);

/* Builds article text for one feed item (exposed for tests): uses the
 * feed's full content when it is substantial, else the page text if given. */
char *sync_article_text(const char *title, const char *content_html, const char *summary_html,
                        const char *page_html, size_t page_len);

#endif
