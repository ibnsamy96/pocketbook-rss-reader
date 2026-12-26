/* srcfile: sources files, read and written. Two formats:
 *   - the app's JSON, a full backup:
 *     {"sources":[{"name","url","tag","max","disabled"}]}
 *     (tag is the tag's name, max the most articles kept, disabled true for a
 *     source that is turned off; only url is required);
 *   - OPML, the format RSS readers use to move their feeds: outline elements
 *     with an xmlUrl, at any depth, in folders (outlines without one).
 * Pure functions: the store adds what they read (store_import_sources) and
 * gives them what to write (store_export_sources). */
#ifndef SRCFILE_H
#define SRCFILE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    char *name;   /* never empty: the given name, else the link's host */
    char *url;    /* a valid http(s) link */
    char *folder; /* the OPML folder it is in, or its tag in the JSON; NULL: none */
    int disabled; /* JSON only: turned off */
    int max;      /* JSON only: most articles kept, 0: no limit */
    char *key;    /* internal: the normalized link, for finding duplicates */
} srcfile_entry_t;

typedef struct {
    srcfile_entry_t *items;
    int n;
    int total;    /* entries in the file, invalid and duplicate ones included */
    int nfolders; /* the readers: different folder names among items (case ignored) */
} srcfile_t;

/* Most entries read from one file; the rest count as skipped. */
#define SRCFILE_MAX 5000

/* Reads a JSON sources file. Entries without a valid link and links already
 * read are skipped; a tag that isn't a name (the ids of sources.json) is
 * ignored. Returns how many entries were read, or -1 if the text is not JSON
 * with a "sources" array. */
int srcfile_read_json(const char *data, size_t len, srcfile_t *out);

/* Reads the feeds of an OPML file. A feed's name is its title, else its text,
 * else the host of its link; its folder is the name of the nearest outline
 * around it that has no xmlUrl. Skips feeds as above. Feeds read before an
 * XML error are kept. Returns how many were read, or -1 if the root element
 * is not opml. */
int srcfile_read_opml(const char *data, size_t len, srcfile_t *out);

/* The sources as JSON (indented, easy to edit by hand), or as OPML 2.0 with
 * this title and, when now is not 0, that creation date. In OPML each folder
 * is written where its first source is, with all its sources in it.
 * malloc'd text, or NULL. */
char *srcfile_write_json(const srcfile_t *f);
char *srcfile_write_opml(const srcfile_t *f, const char *title, int64_t now);

/* Adds an entry (strings copied; name NULL or empty: the link's host). Returns
 * 0, 1 if the link was already there, -1 if it is not a valid link (or the
 * list already has SRCFILE_MAX entries). */
int srcfile_add(srcfile_t *f, const char *name, const char *url, const char *folder, int disabled, int max);
void srcfile_free(srcfile_t *f);

#endif
