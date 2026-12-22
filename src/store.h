/* store: settings, sources and downloaded articles, kept in the app folder.
 *
 * Layout inside the data directory:
 *   settings.json          language, import URL, ignored imported sources
 *   sources.json           {"sources":[{"name","url","imported"}]}
 *   articles/index.json    article metadata, newest first
 *   articles/<id>.txt      article body as plain text ('\n' between paragraphs)
 *   images/<id>.*          downloaded image and its cached thumbnails
 *   deleted.json           ids of articles the user deleted (not downloaded again)
 */
#ifndef STORE_H
#define STORE_H

#include "i18n.h"

#include <stddef.h>
#include <stdint.h>

#define STORE_MAX_PER_SOURCE 50

typedef struct {
    char *name;
    char *url;
    int imported; /* came from the import JSON file */
} source_t;

typedef struct {
    char id[17];
    char *source_url;
    char *source_name;
    char *title;
    char *link;
    char *summary;   /* first ~300 bytes of text, for the list */
    char *image_url; /* may be NULL */
    int64_t date;    /* publication time (UTC), 0 if unknown */
    int64_t fetched; /* when it was downloaded */
    int has_image;   /* image downloaded to images/<id> */
    int read;        /* marked as read by the user */
} article_t;

typedef enum { SRC_ADDED = 0, SRC_DUPLICATE, SRC_INVALID } src_result;

int store_init(const char *data_dir);
void store_shutdown(void);
const char *store_dir(void);

/* ---- settings */
lang_t store_lang(void);
void store_set_lang(lang_t lang);
const char *store_import_url(void); /* NULL if not set */
void store_set_import_url(const char *url);
/* Chosen font: NULL family/regular means the bundled default. bold may be
 * NULL (the regular file is then drawn bolder). */
const char *store_font_family(void);
const char *store_font_regular(void);
const char *store_font_bold(void);
void store_set_font(const char *family, const char *regular, const char *bold);
int store_save_settings(void);

/* ---- sources */
int store_source_count(void);
const source_t *store_source(int i);
src_result store_add_source(const char *name, const char *url, int imported);
/* Removes a source and its articles. An imported source is remembered as
 * ignored, so the next sync does not bring it back. */
void store_remove_source(int i);
int store_save_sources(void);
/* Changes a source's name and URL. Changing the URL deletes the articles of
 * the old one. An edited imported source becomes a manual one (and its old
 * URL is ignored by later syncs if it changed). Returns SRC_ADDED on
 * success, SRC_DUPLICATE if another source has the URL, SRC_INVALID. */
src_result store_update_source(int i, const char *name, const char *url);
/* Number of stored articles of a source; *newest gets the latest date. */
int store_source_articles(const char *url, int64_t *newest);
/* Adds the sources of a JSON document once, as manual sources. Returns how
 * many were added (*skipped gets the rest), or -1 if the document is invalid. */
int store_merge_sources_json(const char *json, size_t len, int *skipped);
/* Writes all sources as a sources JSON document (importable again). */
int store_export_sources(const char *path);
/* First run only (no sources.json yet): adds the default feeds and saves
 * them. Returns how many were added. Deleted defaults never come back. */
int store_add_defaults_if_new(void);
/* Turns imported sources into manual ones (used when syncing is stopped). */
void store_detach_imported(void);

/* Parses a sources JSON document ({"sources":[{"name","url"}]}).
 * Invalid entries and duplicates are skipped. Returns the number of valid
 * sources, or -1 if the document is not valid JSON with a "sources" array.
 * names/urls receive malloc'd arrays of malloc'd strings (may be NULL). */
int sources_parse_json(const char *json, size_t len, char ***names, char ***urls);
void sources_free(char **names, char **urls, int n);

/* Replaces the imported sources with the ones in the JSON document. Manually
 * added sources are kept. Returns the number of sources in the document or -1. */
int store_sync_imported(const char *json, size_t len);

/* ---- articles (sorted newest first) */
int store_article_count(void);
const article_t *store_article(int i);
int store_find_article(const char *id); /* index or -1 */
/* Adds an article (copied) and writes its body. Returns 0 if added,
 * 1 if it already existed, -1 on error. */
int store_add_article(const article_t *a, const char *body);
void store_set_has_image(const char *id, int has_image);
void store_set_read(int i, int read);
/* Deletes articles (by id) with their files, and remembers the ids so a
 * refresh does not download them again. Saves the index. */
void store_delete_articles(char *const *ids, int n);
/* 1 if the user deleted this article id. */
int store_is_deleted(const char *id);
char *store_load_body(const char *id); /* malloc'd or NULL */
/* Keeps the newest max_per_source articles of each source, drops articles of
 * removed sources and deletes unreferenced body and image files. */
void store_prune(int max_per_source);
int store_save_index(void);

/* Builds paths inside the data directory. */
void store_path(char *buf, size_t n, const char *rel);
void store_image_path(char *buf, size_t n, const char *id, const char *suffix);

#endif
