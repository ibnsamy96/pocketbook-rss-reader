/* store: settings, sources and downloaded articles, kept in the app folder.
 *
 * Layout inside the data directory:
 *   settings.json          language, font, sources files, ignored synced sources
 *   sources.json           {"sources":[{"name","url","sync"}]}
 *   articles/index.json    article metadata, newest first
 *   articles/<id>.rsa      article body as plain text ('\n' between paragraphs)
 *   images/<id>.rsp        downloaded picture (JPEG), <id>_<k>.rsp pictures in the
 *                          text, <id>.thumb the list thumbnail
 * Bodies and pictures get extensions the reader's Library doesn't know, so they
 * stay out of it. With "show in Library" on they are .txt and .jpg instead.
 *   deleted.json           ids of articles the user deleted (not downloaded again)
 */
#ifndef STORE_H
#define STORE_H

#include "i18n.h"
#include "srcfile.h"

#include <stddef.h>
#include <stdint.h>

/* Highest maximum a source can have (articles kept). */
#define STORE_MAX_ARTICLES_LIMIT 9999

typedef struct {
    char *name;
    char *url;
    char *sync_url; /* the sources file it came from, NULL if added by the user */
    int disabled;   /* not checked by Check feeds; its articles stay */
    int tag;        /* tag id given to its new articles, 0: none */
    int max_articles; /* most articles kept (starred and hand-tagged ones not
                       * counted), the oldest deleted first; 0: no limit */
} source_t;

/* A sources file the user syncs with (only when they tap its Sync). */
typedef struct {
    char *url;         /* http(s)://, file:// or an absolute path */
    int64_t last_sync; /* 0: never synced */
    int count;         /* sources in the file at the last sync */
} sync_file_t;

#define ARTICLE_TAGS_MAX 8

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
    int kept;        /* its source was deleted but the article kept: never pruned */
    int words;       /* words in the body, -1 if not counted yet */
    int starred;     /* starred by the user: never pruned */
    int pos;         /* char offset of the first text on the page the user left */
    int progress;    /* 0-100: the furthest point reached */
    int64_t last_read; /* last time it was open, 0 never */
    int ntags;
    int tags[ARTICLE_TAGS_MAX]; /* tag ids (tags.h) */
    unsigned auto_tags;         /* bit k: tags[k] came from its source, not added by hand */
} article_t;

typedef enum { SRC_ADDED = 0, SRC_DUPLICATE, SRC_INVALID } src_result;

int store_init(const char *data_dir);
/* JSON files in the data folder (rel: path inside it), for notes.c and stats.c. */
struct cJSON;
struct cJSON *store_json_load(const char *rel);
int store_json_save(const char *rel, struct cJSON *root);
void store_shutdown(void);
const char *store_dir(void);

/* ---- settings */
lang_t store_lang(void);
void store_set_lang(lang_t lang);
/* ---- sources files */
int store_sync_file_count(void);
const sync_file_t *store_sync_file(int i);
int store_find_sync_file(const char *url); /* index or -1 */
/* Adds a sources file link. Returns 0, 1 if already listed, -1 if invalid. */
int store_add_sync_file(const char *url);
/* Removes a sources file link; its sources become the user's own. */
void store_remove_sync_file(int i);
/* Chosen font: NULL family/regular means Automatic. bold may be
 * NULL (the regular file is then drawn bolder). */
const char *store_font_family(void);
const char *store_font_regular(void);
const char *store_font_bold(void);
void store_set_font(const char *family, const char *regular, const char *bold);
int store_save_settings(void);
/* Whether downloaded articles show in the reader's Library (default no). */
int store_library_visible(void);
/* Changes it and renames the files already downloaded. Save settings after. */
void store_set_library_visible(int visible);
/* Renames bodies and pictures whose extension doesn't match the setting
 * (safe to run again). Returns how many files were renamed. */
int store_apply_library_visibility(void);
/* 1 if settings.json existed when the store was opened. */
int store_settings_existed(void);
/* The version that last ran ("" before 1.1.0 or on a fresh install). */
const char *store_last_version(void);
void store_set_last_version(const char *v);
/* PDF export choices. The PDF font follows the app's font until one is
 * picked for PDFs (store_pdf_font_set); regular NULL there is Automatic. */
int store_pdf_template(void);
int store_pdf_theme(void);
void store_set_pdf_style(int template_, int theme);
int store_pdf_font_set(void);
const char *store_pdf_font_family(void);
const char *store_pdf_font_regular(void);
const char *store_pdf_font_bold(void);
void store_set_pdf_font(const char *family, const char *regular, const char *bold);

/* ---- word lists: suggested words (headlines whose title contains one are
 * suggested) and excluded words (such headlines are hidden, never downloaded
 * by Download all). Same rules: trimmed, at most 60 chars, no duplicates
 * after search_normalize. */
typedef enum { KW_SUGGEST = 0, KW_EXCLUDE = 1, KW_KINDS } kw_kind_t;
int store_words_count(kw_kind_t k);
const char *store_word(kw_kind_t k, int i);
int store_add_word(kw_kind_t k, const char *word);
void store_remove_word(kw_kind_t k, int i);
int store_title_excluded(const char *title);
/* Suggested words (the KW_SUGGEST list). */
#define STORE_MAX_KEYWORDS 50
typedef enum { SUGGEST_HIGHLIGHT = 0, SUGGEST_TICK = 1 } suggest_mode_t;
int store_keyword_count(void);
const char *store_keyword(int i);
/* Adds a word (trimmed; ignored when empty, already there, or the list is
 * full). Returns 1 if added. */
int store_add_keyword(const char *word);
void store_remove_keyword(int i);
suggest_mode_t store_suggest_mode(void);
void store_set_suggest_mode(suggest_mode_t m);
/* 1 if title contains one of the words, ignoring case, Arabic letter forms
 * and diacritics (search_normalize). */
int store_title_suggested(const char *title);

/* ---- headlines already shown on a headlines page (seen.json), so the
 * next check can mark the others as new */
int store_seen(const char *id);
void store_seen_mark(const char *id, const char *source_url);
/* Drops the ids of source_url that are not in ids (its feed no longer has
 * them). */
void store_seen_prune_source(const char *source_url, const char (*ids)[17], int n);
int store_seen_count(void);
int store_save_seen(void);

/* ---- sources */
int store_source_count(void);
const source_t *store_source(int i);
/* Turns a source off (not checked by Check feeds) or on again. */
void store_set_source_disabled(int i, int disabled);
int store_enabled_source_count(void);
/* 1 if url is a source that is turned off. */
int store_source_url_disabled(const char *url);
src_result store_add_source(const char *name, const char *url, const char *sync_url);
/* Removes a source and its articles. A synced source is remembered as
 * ignored, so the next sync does not bring it back. */
/* Removes source i. keep_articles keeps its downloaded articles (marked
 * kept, never pruned) instead of deleting them. */
void store_remove_source(int i, int keep_articles);
/* ---- article filters (saved in settings.json) */
enum { FILTER_READ_ALL, FILTER_READ_UNREAD, FILTER_READ_READ };
int store_filter_read(void);
int store_filter_source_count(void); /* 0: every source */
const char *store_filter_source(int i);
int store_filter_has_source(const char *url);
int store_filter_active(void);
enum { FILTER_STAR_ALL, FILTER_STAR_ONLY, FILTER_STAR_NOT };
int store_filter_star(void);
void store_set_filter_star(int star);
/* Replaces the filters (urls are copied). */
void store_set_filter(int read, const char *const *urls, int n);
/* Drops sources that have neither a source entry nor articles any more;
 * returns 1 if the filters changed. */
int store_filter_prune(void);
/* Tag filter: articles with any of these tags (and/or, with untagged, no
 * tag at all). n = 0 and !untagged: every article. */
int store_filter_tag_count(void);
int store_filter_tag(int i);
int store_filter_has_tag(int id);
int store_filter_untagged(void);
void store_set_filter_tags(const int *ids, int n, int untagged);
/* Whether article i passes the filters. */
int store_article_matches(int i);

/* Words in article i's body; counts (and remembers) it the first time. */
int store_article_words(int i);
int store_save_sources(void);
/* Changes a source's name and URL. Changing the URL deletes the articles of
 * the old one. An edited imported source becomes a manual one (and its old
 * URL is ignored by later syncs if it changed). Returns SRC_ADDED on
 * success, SRC_DUPLICATE if another source has the URL, SRC_INVALID. */
src_result store_update_source(int i, const char *name, const char *url);
/* Number of stored articles of a source; *newest gets the latest date. */
int store_source_articles(const char *url, int64_t *newest);
/* Adds the sources of a sources file (srcfile_read_json or _opml) that are
 * not here yet, as the user's own, turned off and with a maximum as the file
 * says. With use_folders each one gets the tag named like its folder, made
 * when there is none (while there is room for tags). Returns how many were
 * added; *skipped gets the file's other entries, *new_tags how many tags were
 * made (both may be NULL). Call store_save_sources, and tags_save if tags
 * were made. */
int store_import_sources(const srcfile_t *f, int use_folders, int *skipped, int *new_tags);
/* Writes every source to path: as JSON, a full backup (tag names, maximums,
 * turned-off sources), or as OPML for other RSS readers (a folder per tag).
 * Returns 0 or -1. */
typedef enum { SOURCES_JSON, SOURCES_OPML } sources_format_t;
int store_export_sources(const char *path, sources_format_t format);
/* First run only (no sources.json yet): adds the default feeds and saves
 * them. Returns how many were added. Deleted defaults never come back. */
int store_add_defaults_if_new(void);

/* Parses a sources JSON document ({"sources":[{"name","url"}]}).
 * Invalid entries and duplicates are skipped. Returns the number of valid
 * sources, or -1 if the document is not valid JSON with a "sources" array.
 * names/urls receive malloc'd arrays of malloc'd strings (may be NULL). */
int sources_parse_json(const char *json, size_t len, char ***names, char ***urls);
void sources_free(char **names, char **urls, int n);

/* Replaces the sources that came from sources file file_url with the ones in
 * the JSON document. Other sources are kept; a URL already used by another
 * source is skipped. Records the sync time and count if the file is listed.
 * Returns the number of sources in the document, or -1 (nothing changes).
 * added/removed (may be NULL) receive how many sources were added/removed. */
int store_sync_imported(const char *file_url, const char *json, size_t len, int *added, int *removed);

/* ---- articles (sorted newest first) */
int store_article_count(void);
const article_t *store_article(int i);
int store_find_article(const char *id); /* index or -1 */
/* Adds an article (copied) and writes its body. Returns 0 if added,
 * 1 if it already existed, -1 on error. */
int store_add_article(const article_t *a, const char *body);
void store_set_has_image(const char *id, int has_image);
/* Marking read also sets progress to 100; marking unread keeps the position. */
void store_set_read(int i, int read);
void store_set_starred(int i, int starred);
/* pos: char offset of the page's first text; progress only grows. */
void store_set_position(int i, int pos, int progress);
void store_set_last_read(int i, int64_t t);
/* Deletes articles (by id) with their files, and remembers the ids so a
 * refresh does not download them again. Saves the index. */
void store_delete_articles(char *const *ids, int n);
/* 1 if the user deleted this article id. */
int store_is_deleted(const char *id);
/* Forgets that the user deleted this id (it is being downloaded again). */
void store_undelete(const char *id);
char *store_load_body(const char *id); /* malloc'd or NULL */
/* Keeps the newest max_per_source articles of each source, drops articles of
 * removed sources and deletes unreferenced body and image files. */
/* Deletes the articles of deleted sources (unless kept), and for each source
 * with a maximum the oldest articles beyond it. Starred and hand-tagged
 * articles are never deleted and don't count toward the maximum. Notes stay. */
void store_prune(void);
/* 1 if the article is starred, has a tag added by hand, or was kept from a
 * deleted source: never deleted automatically. */
int store_article_protected(int i);
/* 1 if the article has a tag added by hand (not only its source's tag). */
int store_article_hand_tagged(int i);
/* Maximum articles of source i (0: no limit), and setting it (clamped to
 * 0..STORE_MAX_ARTICLES_LIMIT; call store_save_sources after). */
/* Index of the source with this feed URL, or -1. */
int store_source_index(const char *url);
int store_source_max(int i);
void store_set_source_max(int i, int max);
/* How many of source i's articles store_prune would delete with max. */
int store_source_over_max(int i, int max);
/* 1 when a data file couldn't be read at start (kept as <file>.broken): the
 * app then deletes nothing automatically until the next start. */
int store_data_damaged(void);
int store_save_index(void);

/* Builds paths inside the data directory. */
void store_path(char *buf, size_t n, const char *rel);
void store_image_path(char *buf, size_t n, const char *id, const char *suffix);
/* A downloaded picture: k < 0 for the article's main picture, else picture k
 * in the text. The extension follows store_library_visible. */
void store_picture_path(char *buf, size_t n, const char *id, int k);

/* ---- tags (the tags themselves are in tags.h) */
int store_article_has_tag(int i, int tag);
/* Adds (on) or removes a tag. Returns 1 if the article changed (0 also when
 * it already has ARTICLE_TAGS_MAX tags). Call store_save_index after. */
int store_article_set_tag(int i, int tag, int on);
int store_tag_article_count(int tag);
/* The tag new articles of source i get (0: none). Call store_save_sources. */
void store_set_source_tag(int i, int tag);
int store_tag_source_count(int tag);
/* Tags the source's downloaded articles; returns how many changed. */
int store_tag_source_articles(const char *url, int tag);
/* Takes a deleted tag off every article, source and the filters (tags.c). */
void store_untag_all(int tag);

#endif
