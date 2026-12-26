/* util: small string, file and hashing helpers. */
#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>
#include <stdint.h>

char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);
/* Trims ASCII and Unicode-space whitespace in place; returns s. */
char *str_trim(char *s);
int str_starts_with_ci(const char *s, const char *prefix);

/* Dynamic string buffer. */
typedef struct {
    char *s;
    size_t len, cap;
} strbuf;
void sb_init(strbuf *b);
void sb_append(strbuf *b, const char *s, size_t n);
void sb_puts(strbuf *b, const char *s);
void sb_putc(strbuf *b, char c);
/* Returns the string (caller frees) and resets the buffer. */
char *sb_take(strbuf *b);
void sb_free(strbuf *b);

/* Reads a whole file; returns malloc'd, NUL-terminated data or NULL. */
char *file_read(const char *path, size_t *len);
/* Writes atomically (temp file + rename). Returns 0 on success. */
int file_write(const char *path, const void *data, size_t len);
/* Like file_write, for files that matter: flushed to the storage before it
 * replaces path, and the previous version is kept as path.bak. */
int file_write_safe(const char *path, const void *data, size_t len);
int file_exists(const char *path);
int mkdir_p(const char *path);

/* 64-bit FNV-1a as 16 lowercase hex chars + NUL. */
void hash_hex(const char *s, char out[17]);

/* 1 for an http:// or https:// URL with a host. */
int url_is_valid(const char *url);
/* Local file references: "file:///path" or a plain absolute "/path". */
int url_is_file(const char *url);
/* The file path of a local reference (points into url), or NULL. */
const char *url_file_path(const char *url);
/* Valid sources-file location: http(s) link or local file. */
int import_url_is_valid(const char *url);
/* Normalized form used for duplicate detection (lowercase scheme/host, no trailing slash). */
char *url_normalize(const char *url);
/* The host of a URL without "www." (a source's name when it has none). malloc'd. */
char *url_host(const char *url);
/* Resolves a possibly relative URL against base. Returns malloc'd string. */
char *url_resolve(const char *base, const char *ref);

/* Truncates UTF-8 to at most max_bytes without splitting a character. */
void utf8_truncate(char *s, size_t max_bytes);
/* Words in an article body: runs between spaces that hold a letter or digit
 * (any script). Picture lines ("\x1E<k>") are skipped. */
int count_words(const char *s);
/* Estimated reading time in minutes (at least 1) at 200 words a minute. */
int reading_minutes(int words);

#endif
