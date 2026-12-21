/* sync: the Refresh action. Re-syncs the imported sources file, then
 * downloads every feed (one failing feed never stops the others), saves new
 * articles with their full text and image, and prunes old ones. */
#ifndef SYNC_H
#define SYNC_H

#include <stddef.h>

typedef struct {
    int new_articles;
    int failed_sources;
    int import_status; /* 0 = no import URL, 1 = synced, -1 = failed */
    int import_count;
} sync_result_t;

/* Called before each step. done/total count sources; label is the source
 * name (or NULL while syncing the import file). Returning non-zero cancels. */
typedef int (*sync_progress_fn)(int done, int total, const char *label, void *ud);

/* Downloads the import JSON and replaces the imported sources.
 * Returns the number of sources in the file, or -1. */
int sync_import(const char *url);

/* Runs a full refresh. Returns 0, or -1 if nothing could be downloaded. */
int sync_refresh(sync_progress_fn progress, void *ud, sync_result_t *res);

/* Builds article text for one feed item (exposed for tests): uses the
 * feed's full content when it is substantial, else the page text if given. */
char *sync_article_text(const char *title, const char *content_html, const char *summary_html,
                        const char *page_html, size_t page_len);

#endif
