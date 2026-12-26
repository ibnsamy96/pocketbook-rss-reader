#include "util.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

char *xstrdup(const char *s)
{
    return s ? xstrndup(s, strlen(s)) : NULL;
}

char *xstrndup(const char *s, size_t n)
{
    char *d = malloc(n + 1);
    if (!d)
        return NULL;
    memcpy(d, s, n);
    d[n] = 0;
    return d;
}

/* Length of a leading whitespace sequence at p (ASCII, NBSP, U+200x spaces). */
static size_t ws_len(const unsigned char *p)
{
    if (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\f' || *p == '\v')
        return 1;
    if (p[0] == 0xC2 && p[1] == 0xA0)
        return 2;
    if (p[0] == 0xE2 && p[1] == 0x80 && (p[2] <= 0x8B || p[2] == 0xAF))
        return 3;
    if (p[0] == 0xE3 && p[1] == 0x80 && p[2] == 0x80)
        return 3;
    return 0;
}

char *str_trim(char *s)
{
    if (!s)
        return s;
    unsigned char *p = (unsigned char *)s;
    size_t k;
    while (*p && (k = ws_len(p)))
        p += k;
    size_t len = strlen((char *)p);
    memmove(s, p, len + 1);
    /* Trim from the end: walk forward remembering the last non-space end. */
    unsigned char *q = (unsigned char *)s, *last = q;
    while (*q) {
        if ((k = ws_len(q)))
            q += k;
        else {
            q++;
            while ((*q & 0xC0) == 0x80)
                q++;
            last = q;
        }
    }
    *last = 0;
    return s;
}

int str_starts_with_ci(const char *s, const char *prefix)
{
    while (*prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix))
            return 0;
        s++;
        prefix++;
    }
    return 1;
}

void sb_init(strbuf *b)
{
    b->s = NULL;
    b->len = b->cap = 0;
}

void sb_append(strbuf *b, const char *s, size_t n)
{
    if (n == 0 || n > ((size_t)-1) / 4)
        return;
    if (b->len + n + 1 > b->cap) {
        size_t cap = b->cap ? b->cap : 256;
        while (cap < b->len + n + 1)
            cap *= 2;
        char *ns = realloc(b->s, cap);
        if (!ns)
            return;
        b->s = ns;
        b->cap = cap;
    }
    memcpy(b->s + b->len, s, n);
    b->len += n;
    b->s[b->len] = 0;
}

void sb_puts(strbuf *b, const char *s) { sb_append(b, s, strlen(s)); }
void sb_putc(strbuf *b, char c) { sb_append(b, &c, 1); }

char *sb_take(strbuf *b)
{
    char *s = b->s ? b->s : xstrdup("");
    sb_init(b);
    return s;
}

void sb_free(strbuf *b)
{
    free(b->s);
    sb_init(b);
}

char *file_read(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    strbuf b;
    sb_init(&b);
    char buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        sb_append(&b, buf, n);
    fclose(f);
    if (len)
        *len = b.len;
    return sb_take(&b);
}

/* Flushes the folder entry of path (the renames) to the storage. */
static void sync_dir_of(const char *path)
{
    char dir[1024];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (!slash)
        return;
    *slash = 0;
    int fd = open(dir[0] ? dir : "/", O_RDONLY);
    if (fd >= 0) {
        fsync(fd);
        close(fd);
    }
}

/* Writes path.tmp; with sync, also flushes it to the storage before use. */
static int write_tmp(const char *tmp, const void *data, size_t len, int sync_it)
{
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return -1;
    int ok = fwrite(data, 1, len, f) == len;
    ok = (fflush(f) == 0) && ok;
    if (sync_it)
        ok = (fsync(fileno(f)) == 0) && ok;
    ok = (fclose(f) == 0) && ok;
    if (!ok) {
        unlink(tmp);
        return -1;
    }
    return 0;
}

int file_write(const char *path, const void *data, size_t len)
{
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (write_tmp(tmp, data, len, 0))
        return -1;
    if (rename(tmp, path) != 0) {
        unlink(tmp);
        return -1;
    }
    return 0;
}

int file_write_safe(const char *path, const void *data, size_t len)
{
    char tmp[1024], bak[1024];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    snprintf(bak, sizeof(bak), "%s.bak", path);
    if (write_tmp(tmp, data, len, 1))
        return -1;
    /* The previous version becomes the backup. Between the two renames only
     * the backup exists, which the loaders fall back to. */
    if (file_exists(path) && rename(path, bak) != 0) {
        unlink(tmp);
        return -1;
    }
    if (rename(tmp, path) != 0) {
        rename(bak, path);
        unlink(tmp);
        return -1;
    }
    sync_dir_of(path);
    return 0;
}

int file_exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

int mkdir_p(const char *path)
{
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s", path);
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST)
                return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST)
        return -1;
    return 0;
}

void hash_hex(const char *s, char out[17])
{
    uint64_t h = 1469598103934665603ULL;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        h ^= *p;
        h *= 1099511628211ULL;
    }
    snprintf(out, 17, "%016llx", (unsigned long long)h);
}

int url_is_valid(const char *url)
{
    if (!url)
        return 0;
    const char *p;
    if (str_starts_with_ci(url, "http://"))
        p = url + 7;
    else if (str_starts_with_ci(url, "https://"))
        p = url + 8;
    else
        return 0;
    if (!*p || *p == '/' || *p == ':')
        return 0;
    for (const char *q = url; *q; q++)
        if ((unsigned char)*q <= ' ')
            return 0;
    return 1;
}

char *url_host(const char *url)
{
    const char *p = strstr(url, "://");
    p = p ? p + 3 : url;
    const char *e = p;
    while (*e && *e != '/' && *e != ':' && *e != '?')
        e++;
    if (e - p > 4 && strncmp(p, "www.", 4) == 0)
        p += 4;
    return xstrndup(p, (size_t)(e - p));
}

char *url_normalize(const char *url)
{
    char *u = xstrdup(url ? url : "");
    if (!u)
        return NULL;
    str_trim(u);
    char *host = strstr(u, "://");
    char *end = host ? strchr(host + 3, '/') : NULL;
    if (!end)
        end = u + strlen(u);
    for (char *p = u; p < end; p++)
        *p = (char)tolower((unsigned char)*p);
    size_t len = strlen(u);
    while (len > 0 && u[len - 1] == '/')
        u[--len] = 0;
    return u;
}

char *url_resolve(const char *base, const char *ref)
{
    if (!ref || !*ref)
        return NULL;
    if (strstr(ref, "://"))
        return xstrdup(ref);
    if (!base)
        return xstrdup(ref);
    const char *scheme_end = strstr(base, "://");
    if (!scheme_end)
        return xstrdup(ref);
    strbuf b;
    sb_init(&b);
    if (ref[0] == '/' && ref[1] == '/') {
        sb_append(&b, base, (size_t)(scheme_end - base) + 1);
        sb_puts(&b, ref);
        return sb_take(&b);
    }
    const char *host_end = strchr(scheme_end + 3, '/');
    if (!host_end)
        host_end = base + strlen(base);
    if (ref[0] == '/') {
        sb_append(&b, base, (size_t)(host_end - base));
        sb_puts(&b, ref);
        return sb_take(&b);
    }
    /* Relative path: strip the base's last path segment (and query). */
    const char *q = strpbrk(host_end, "?#");
    const char *path_end = q ? q : base + strlen(base);
    const char *slash = path_end;
    while (slash > host_end && *slash != '/')
        slash--;
    if (slash < host_end || *slash != '/') {
        sb_append(&b, base, (size_t)(host_end - base));
        sb_putc(&b, '/');
    } else {
        sb_append(&b, base, (size_t)(slash - base) + 1);
    }
    sb_puts(&b, ref);
    return sb_take(&b);
}

void utf8_truncate(char *s, size_t max_bytes)
{
    size_t len = strlen(s);
    if (len <= max_bytes)
        return;
    size_t n = max_bytes;
    while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80)
        n--;
    s[n] = 0;
}

const char *url_file_path(const char *url)
{
    if (!url)
        return NULL;
    if (url[0] == '/')
        return url;
    if (str_starts_with_ci(url, "file://")) {
        const char *p = url + 7;
        if (str_starts_with_ci(p, "localhost/"))
            p += 9;
        return p[0] == '/' ? p : NULL;
    }
    return NULL;
}

int url_is_file(const char *url) { return url_file_path(url) != NULL; }

int import_url_is_valid(const char *url)
{
    const char *p = url_file_path(url);
    if (p)
        return p[1] != 0;
    return url_is_valid(url);
}

/* Decodes one UTF-8 sequence at s; sets *len. Invalid bytes count as one. */
static unsigned utf8_next(const unsigned char *s, int *len)
{
    unsigned c = s[0];
    if (c < 0x80) {
        *len = 1;
        return c;
    }
    int n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    unsigned cp = n == 4 ? c & 7 : n == 3 ? c & 15 : c & 31;
    for (int i = 1; i < n; i++) {
        if ((s[i] & 0xC0) != 0x80) {
            *len = 1;
            return 0xFFFD;
        }
        cp = cp << 6 | (s[i] & 63);
    }
    *len = n;
    return n == 1 ? 0xFFFD : cp;
}

static int is_space_cp(unsigned c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v' || c == 0xA0 ||
           (c >= 0x2000 && c <= 0x200B) || c == 0x202F || c == 0x205F || c == 0x3000;
}

/* Letters and digits: ASCII alphanumerics, and anything else that isn't
 * punctuation, symbols or marks we know of. */
static int is_word_cp(unsigned c)
{
    if (c < 0x80)
        return (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z');
    if (c < 0xC0) /* Latin-1 punctuation and symbols */
        return 0;
    if (c >= 0x2000 && c <= 0x2BFF) /* general punctuation, arrows, symbols */
        return 0;
    switch (c) {
    case 0x060C: case 0x061B: case 0x061F: case 0x066A: case 0x066B: case 0x066C: case 0x066D: case 0x06D4:
    case 0x0640: /* tatweel */
    case 0xFD3E: case 0xFD3F: case 0xFFFD:
        return 0;
    }
    if (c >= 0x064B && c <= 0x065F) /* Arabic diacritics alone */
        return 0;
    return 1;
}

int count_words(const char *s)
{
    if (!s)
        return 0;
    const unsigned char *p = (const unsigned char *)s;
    int words = 0, in_word = 0, has_letter = 0, line_start = 1;
    while (*p) {
        if (line_start && *p == 0x1E) { /* picture line */
            while (*p && *p != '\n')
                p++;
            continue;
        }
        int len;
        unsigned c = utf8_next(p, &len);
        if (is_space_cp(c)) {
            if (in_word && has_letter)
                words++;
            in_word = has_letter = 0;
        } else {
            in_word = 1;
            if (is_word_cp(c))
                has_letter = 1;
        }
        line_start = c == '\n';
        p += len;
    }
    if (in_word && has_letter)
        words++;
    return words;
}

int reading_minutes(int words)
{
    int m = (words + 100) / 200;
    return m < 1 ? 1 : m;
}
