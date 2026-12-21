#include "charset.h"

#include "charset_tables.h"
#include "util.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static int name_eq(const char *a, const char *b)
{
    /* Case-insensitive, ignoring '-' and '_'. */
    for (;;) {
        while (*a == '-' || *a == '_')
            a++;
        while (*b == '-' || *b == '_')
            b++;
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        if (!*a)
            return 1;
        a++;
        b++;
    }
}

const unsigned short *charset_table(const char *name)
{
    if (!name)
        return NULL;
    if (name_eq(name, "windows-1256") || name_eq(name, "cp1256"))
        return cs_windows_1256;
    if (name_eq(name, "windows-1252") || name_eq(name, "cp1252"))
        return cs_windows_1252;
    if (name_eq(name, "iso-8859-6") || name_eq(name, "arabic") || name_eq(name, "iso-ir-127"))
        return cs_iso_8859_6;
    if (name_eq(name, "iso-8859-1") || name_eq(name, "latin1") || name_eq(name, "us-ascii"))
        return cs_windows_1252; /* browsers treat latin1 as windows-1252 */
    return NULL;
}

int utf8_encode(unsigned c, char *b)
{
    if (c < 0x80) {
        b[0] = (char)c;
        return 1;
    }
    if (c < 0x800) {
        b[0] = (char)(0xC0 | (c >> 6));
        b[1] = (char)(0x80 | (c & 0x3F));
        return 2;
    }
    if (c < 0x10000) {
        b[0] = (char)(0xE0 | (c >> 12));
        b[1] = (char)(0x80 | ((c >> 6) & 0x3F));
        b[2] = (char)(0x80 | (c & 0x3F));
        return 3;
    }
    if (c > 0x10FFFF)
        return utf8_encode(0xFFFD, b);
    b[0] = (char)(0xF0 | (c >> 18));
    b[1] = (char)(0x80 | ((c >> 12) & 0x3F));
    b[2] = (char)(0x80 | ((c >> 6) & 0x3F));
    b[3] = (char)(0x80 | (c & 0x3F));
    return 4;
}

char *charset_to_utf8(const char *data, size_t len, const char *charset, size_t *out_len)
{
    const unsigned short *t = charset_table(charset);
    if (!t) {
        char *d = xstrndup(data, len);
        if (out_len)
            *out_len = len;
        return d;
    }
    char *out = malloc(len * 3 + 1);
    if (!out)
        return NULL;
    size_t n = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)data[i];
        if (c < 0x80)
            out[n++] = (char)c;
        else
            n += (size_t)utf8_encode(t[c - 0x80], out + n);
    }
    out[n] = 0;
    if (out_len)
        *out_len = n;
    return out;
}

/* Copies a charset token starting at p (after optional quotes). */
static int copy_token(const char *p, const char *end, char *out, size_t outsz)
{
    while (p < end && (*p == ' ' || *p == '"' || *p == '\'' || *p == '='))
        p++;
    size_t n = 0;
    while (p < end && n + 1 < outsz && (isalnum((unsigned char)*p) || *p == '-' || *p == '_'))
        out[n++] = *p++;
    out[n] = 0;
    return n > 0;
}

static const char *find_ci(const char *h, const char *end, const char *needle)
{
    size_t nl = strlen(needle);
    for (const char *p = h; p + nl <= end; p++)
        if (str_starts_with_ci(p, needle))
            return p;
    return NULL;
}

int charset_sniff(const char *data, size_t len, char *out, size_t outsz)
{
    /* Only look at the head of the document, like browsers do. */
    const char *end = data + (len > 4096 ? 4096 : len);
    const char *p;
    if (len > 5 && strncmp(data, "<?xml", 5) == 0) {
        const char *q = memchr(data, '>', (size_t)(end - data));
        if (q && (p = find_ci(data, q, "encoding")))
            return copy_token(p + 8, q, out, outsz);
        return 0;
    }
    for (p = data; (p = find_ci(p, end, "<meta")) != NULL; p += 5) {
        const char *q = memchr(p, '>', (size_t)(end - p));
        if (!q)
            break;
        const char *c = find_ci(p, q, "charset");
        if (c && copy_token(c + 7, q, out, outsz))
            return 1;
    }
    return 0;
}
