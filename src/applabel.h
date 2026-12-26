/* applabel: the app's name on the reader's Applications screen.
 *
 * The firmware shows a user app under its file name (rssreader.app becomes
 * "Rssreader") unless the language file of the reader's language has an
 * entry "@Rssreader=<label>". User language files are in system/language/
 * of the internal memory: the first line is the language's name, then
 * "@key=text" lines (before any "[section]" line). The firmware adds them to
 * its own translations. This is not documented by PocketBook; it is how
 * KOReader and other apps are renamed (MobileRead wiki, "Pocketbook
 * Configuration"; firmware 6.x).
 *
 * At each start the app makes sure the file of the reader's language names
 * it Al-Saheefa (الصحيفة in Arabic), changing only its own lines. The label
 * shows after the reader restarts. */
#ifndef APPLABEL_H
#define APPLABEL_H

typedef struct {
    const char *key; /* without the '@' */
    const char *value;
} applabel_entry_t;

/* The new content of a language file holding the entries, or NULL when the
 * file needs no change. old is the file's content (NULL: no file); a new
 * file starts with first_line (the language's name), and none is made
 * without it. Lines that aren't the app's are kept as they are. Caller frees. */
char *applabel_merge(const char *old, const char *first_line, const applabel_entry_t *e, int n);

typedef enum {
    APPLABEL_UNCHANGED = 0, /* already there */
    APPLABEL_WRITTEN,       /* the file was changed or made */
    APPLABEL_NO_STOCK,      /* no file, and the language's name is unknown */
    APPLABEL_BAD_LANG,      /* not a language code */
    APPLABEL_NOT_TEXT,      /* the file has a NUL byte: left alone */
    APPLABEL_FAILED,        /* cannot write */
} applabel_result_t;

/* Updates <user_dir>/<lang>.txt. The language's name for a new file comes
 * from the first line of <dir>/<lang>.txt in the firmware's folders. */
applabel_result_t applabel_update(const char *lang, const char *user_dir, const char *const *system_dirs, int ndirs);
const char *applabel_result_name(applabel_result_t r);

#endif
