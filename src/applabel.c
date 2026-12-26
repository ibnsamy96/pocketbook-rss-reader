#include "applabel.h"

#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* The app's two launchers, in both spellings seen in guides. */
static const applabel_entry_t entries_en[] = {
    {"Rssreader", "Al-Saheefa"},
    {"rssreader", "Al-Saheefa"},
    {"Rssreader-debug", "Al-Saheefa debug"},
    {"rssreader-debug", "Al-Saheefa debug"},
};
static const applabel_entry_t entries_ar[] = {
    {"Rssreader", "\xD8\xA7\xD9\x84\xD8\xB5\xD8\xAD\xD9\x8A\xD9\x81\xD8\xA9"},
    {"rssreader", "\xD8\xA7\xD9\x84\xD8\xB5\xD8\xAD\xD9\x8A\xD9\x81\xD8\xA9"},
    /* الصحيفة (تشخيص) */
    {"Rssreader-debug", "\xD8\xA7\xD9\x84\xD8\xB5\xD8\xAD\xD9\x8A\xD9\x81\xD8\xA9 (\xD8\xAA\xD8\xB4\xD8\xAE\xD9\x8A\xD8\xB5)"},
    {"rssreader-debug", "\xD8\xA7\xD9\x84\xD8\xB5\xD8\xAD\xD9\x8A\xD9\x81\xD8\xA9 (\xD8\xAA\xD8\xB4\xD8\xAE\xD9\x8A\xD8\xB5)"},
};
#define NENTRIES 4

static int blank(const char *s)
{
    for (; s && *s; s++)
        if (*s != ' ' && *s != '\t' && *s != '\r' && *s != '\n')
            return 0;
    return 1;
}

static void put_entry(strbuf *b, const applabel_entry_t *e, const char *eol)
{
    sb_putc(b, '@');
    sb_puts(b, e->key);
    sb_putc(b, '=');
    sb_puts(b, e->value);
    sb_puts(b, eol);
}

/* The entry index of a line "@key=..." of the app's, or -1. */
static int entry_of(const char *line, size_t len, const applabel_entry_t *e, int n)
{
    const char *eq = len > 1 && line[0] == '@' ? memchr(line, '=', len) : NULL;
    if (!eq)
        return -1;
    size_t kl = (size_t)(eq - line - 1);
    for (int i = 0; i < n; i++)
        if (kl == strlen(e[i].key) && !strncmp(line + 1, e[i].key, kl))
            return i;
    return -1;
}

char *applabel_merge(const char *old, const char *first_line, const applabel_entry_t *e, int n)
{
    strbuf b = {0};
    if (!old || blank(old)) {
        if (!first_line || blank(first_line))
            return NULL;
        sb_puts(&b, first_line);
        sb_putc(&b, '\n');
        for (int i = 0; i < n; i++)
            put_entry(&b, &e[i], "\n");
        return sb_take(&b);
    }
    char found[32] = {0};
    if (n > (int)sizeof(found))
        return NULL;
    const char *eol = strstr(old, "\r\n") ? "\r\n" : "\n";
    int changed = 0, head = 1; /* head: before the first [section] */
    for (const char *p = old; *p;) {
        const char *nl = strchr(p, '\n');
        size_t raw = nl ? (size_t)(nl - p) + 1 : strlen(p); /* with its ending */
        size_t len = nl ? (size_t)(nl - p) : raw;
        if (len && p[len - 1] == '\r')
            len--;
        int first = p == old;
        if (!first && head && len && p[0] == '[') {
            /* The missing entries go just before the first section. */
            for (int i = 0; i < n; i++)
                if (!found[i]) {
                    put_entry(&b, &e[i], eol);
                    found[i] = changed = 1;
                }
            head = 0;
        }
        int mine = !first && head ? entry_of(p, len, e, n) : -1;
        if (mine >= 0) {
            const char *val = memchr(p, '=', len) + 1;
            size_t vl = (size_t)(p + len - val);
            if (vl != strlen(e[mine].value) || strncmp(val, e[mine].value, vl) || !nl)
                changed = 1;
            found[mine] = 1;
            put_entry(&b, &e[mine], eol);
        } else {
            sb_append(&b, p, raw);
        }
        p += raw;
    }
    if (head) { /* no section: at the end, after a line ending */
        int missing = 0;
        for (int i = 0; i < n; i++)
            missing |= !found[i];
        if (missing) {
            if (b.len && b.s[b.len - 1] != '\n')
                sb_puts(&b, eol);
            for (int i = 0; i < n; i++)
                if (!found[i])
                    put_entry(&b, &e[i], eol);
            changed = 1;
        }
    }
    if (!changed) {
        sb_free(&b);
        return NULL;
    }
    return sb_take(&b);
}

static int lang_ok(const char *lang)
{
    size_t n = lang ? strlen(lang) : 0;
    if (n == 0 || n > 15)
        return 0;
    for (size_t i = 0; i < n; i++) {
        char c = lang[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-'))
            return 0;
    }
    return 1;
}

/* The first line of the firmware's file for lang, without its ending. */
static char *stock_first_line(const char *lang, const char *const *dirs, int ndirs)
{
    for (int i = 0; i < ndirs; i++) {
        char path[1100];
        snprintf(path, sizeof(path), "%s/%s.txt", dirs[i], lang);
        size_t len = 0;
        char *s = file_read(path, &len);
        if (!s)
            continue;
        size_t k = strcspn(s, "\r\n");
        s[k] = 0;
        if (!blank(s))
            return s;
        free(s);
    }
    return NULL;
}

applabel_result_t applabel_update(const char *lang, const char *user_dir, const char *const *system_dirs, int ndirs)
{
    if (!lang_ok(lang))
        return APPLABEL_BAD_LANG;
    const applabel_entry_t *e = !strncmp(lang, "ar", 2) ? entries_ar : entries_en;
    char path[1100];
    snprintf(path, sizeof(path), "%s/%s.txt", user_dir, lang);
    size_t len = 0;
    char *old = file_read(path, &len);
    if (old && strlen(old) != len) { /* the merge works on text: never cut such a file short */
        free(old);
        return APPLABEL_NOT_TEXT;
    }
    char *first = NULL;
    if (!old || blank(old)) {
        first = stock_first_line(lang, system_dirs, ndirs);
        if (!first) {
            free(old);
            return APPLABEL_NO_STOCK;
        }
    }
    char *out = applabel_merge(old, first, e, NENTRIES);
    free(old);
    free(first);
    if (!out)
        return APPLABEL_UNCHANGED;
    int rc = mkdir_p(user_dir) == 0 || file_exists(user_dir) ? file_write(path, out, strlen(out)) : -1;
    free(out);
    if (rc)
        return APPLABEL_FAILED;
    sync(); /* a system file: on the storage before the reader may be turned off */
    return APPLABEL_WRITTEN;
}

const char *applabel_result_name(applabel_result_t r)
{
    switch (r) {
    case APPLABEL_UNCHANGED: return "already set";
    case APPLABEL_WRITTEN: return "written";
    case APPLABEL_NO_STOCK: return "no language file to start from";
    case APPLABEL_BAD_LANG: return "unknown language";
    case APPLABEL_NOT_TEXT: return "the language file is not plain text, left alone";
    default: return "cannot write";
    }
}
