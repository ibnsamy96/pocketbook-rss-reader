/* update: checks the project's GitHub Releases for a newer version and
 * installs it in place (see docs/releasing.md).
 *
 * A release has update.json and each installed file as its own asset. Files
 * are downloaded next to their targets as "<path>.new" and checked (size and
 * SHA-256); only when all are good are they renamed over the installed ones,
 * so a failed update leaves the app as it was. While they are put in place
 * each old file is kept as "<path>.old", so a cancel or a failure during the
 * install also puts everything back. The running binary can be
 * replaced: the process keeps its old copy until it exits. */
#ifndef UPDATE_H
#define UPDATE_H

#include <stddef.h>

typedef struct {
    char *asset; /* file name in the release */
    char *path;  /* where it goes, relative to the applications folder */
    long size;
    char sha256[65];
    int optional; /* updated only if already installed (the debug app) */
} update_file_t;

typedef struct {
    char version[32];
    char *notes;
    update_file_t *files;
    int nfiles;
    char **remove; /* paths to delete after installing ("remove" in update.json) */
    int nremove;
} update_info_t;

typedef enum {
    UPD_OK = 0,      /* update_check: a newer version is available */
    UPD_LATEST,      /* update_check: this is the newest version */
    UPD_NO_SERVER,   /* could not download (no network, 404: e.g. a private repository) */
    UPD_BAD_RELEASE, /* update.json or a file is wrong (format, size, checksum) */
    UPD_WRITE_FAILED, /* could not write the files (memory full?) */
    UPD_CANCELLED     /* update_install: stopped by the cancel flag; nothing changed */
} update_result_t;

/* Compares "X.Y.Z" versions numerically: <0, 0 or >0. A missing part counts as 0. */
int version_cmp(const char *a, const char *b);
/* 1 for "X.Y.Z" with only digits and dots. */
int version_valid(const char *v);
/* 1 if path may be written by an update: relative, no "..", and one of
 * rssreader.app, rssreader-debug.app or something inside rssreader/. */
int update_path_ok(const char *path);

/* 1 if path may be deleted by an update: as update_path_ok, or a folder
 * inside rssreader/ written with a trailing "/" (removed when empty). The
 * user's data (settings, sources, articles, images) is refused. */
int update_remove_path_ok(const char *path);

/* Deletes paths (relative to apps_dir, checked with update_remove_path_ok)
 * in order; a missing one is fine. Returns how many were deleted. */
int update_remove_paths(const char *apps_dir, const char *const *paths, int n);
/* Deletes the files older versions installed and this one no longer ships
 * (packaging/removed-files.txt), and the leftovers of an interrupted update
 * (update_clean_leftovers). Run on every start. */
int update_remove_obsolete(const char *apps_dir);

/* Leftovers of an update stopped by a power cut: "<x>.new" files are deleted,
 * "<x>.old" files are put back if <x> is missing, otherwise deleted. Only the
 * app's programs and the files inside rssreader/ (not articles or images).
 * Returns how many were handled. */
int update_clean_leftovers(const char *apps_dir);

/* Parses update.json. Returns 0, or -1 if it is malformed or unsafe. */
int update_parse(const char *json, size_t len, update_info_t *out);
void update_info_free(update_info_t *u);

/* Replaces UPDATE_BASE_URL (tests). NULL restores it. */
void update_set_base_url(const char *url);

/* Downloads update.json and compares it with APP_VERSION (or current, when
 * not NULL). On UPD_OK, out holds the release; free it with update_info_free. */
update_result_t update_check(const char *current, update_info_t *out);

/* What update_install is doing when it reports progress. */
typedef enum {
    UPD_PHASE_DOWNLOAD, /* done and total are bytes; file is 1..files */
    UPD_PHASE_INSTALL,  /* done and total are steps (one per file, then the final write to storage) */
} update_phase_t;

typedef void (*update_progress_fn)(update_phase_t phase, long done, long total, int file, int files, void *ud);

/* Installs u into apps_dir (the folder that holds rssreader.app). progress,
 * when not NULL, is called during downloads (often: throttle drawing) and
 * once per install step. The install phase starts only after every file
 * was downloaded and checked; its last steps delete u->remove.
 * cancel, when not NULL, is read during the download and before each install
 * step (from another thread: set it with __atomic_store_n). When set,
 * downloads stop, installed files are put back from their ".old" copies and
 * UPD_CANCELLED is returned with the app as it was. Once the last file is in
 * place it is too late: the update finishes. */
update_result_t update_install(const update_info_t *u, const char *apps_dir, update_progress_fn progress, void *ud,
                               const int *cancel);

#endif
