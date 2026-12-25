/* The user's data in the app's folder (applications/rssreader). The updater
 * never removes these, and the sources-file picker doesn't list them. Their
 * .bak, .tmp and .broken copies count as the same file. */
#ifndef DATAFILES_H
#define DATAFILES_H

#include <string.h>

static const char *const data_files[] = {"settings.json", "sources.json", "notes.json", "reading.json",
                                         "tags.json",     "seen.json",    "deleted.json"};
static const char *const data_folders[] = {"articles", "images"};

/* 1 if name (a file name, no folder) is one of data_files or a copy of one. */
static inline int data_file_name(const char *name)
{
    for (size_t i = 0; i < sizeof(data_files) / sizeof(data_files[0]); i++) {
        size_t k = strlen(data_files[i]);
        if (!strncmp(name, data_files[i], k) && (name[k] == 0 || name[k] == '.'))
            return 1;
    }
    return 0;
}

#endif
