/* whatsnew: what each version added, shown once after an update. */
#ifndef WHATSNEW_H
#define WHATSNEW_H

#include <stddef.h>

typedef struct {
    const char *version; /* X.Y.Z */
    const char *en;      /* bullets, one per line */
    const char *ar;
} whatsnew_t;

/* Newest first. */
extern const whatsnew_t whatsnew_table[];
extern const int whatsnew_count;

/* Writes the bullets of every version newer than since (NULL or "" = older
 * than all) and not newer than current into out, newest first. With more
 * than one version, each starts with a line holding version_fmt filled with
 * its version. Returns the number of versions written. */
int whatsnew_collect(const char *since, const char *current, int arabic, const char *version_fmt, char *out,
                     size_t n);

#endif
