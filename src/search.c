#include "search.h"

#include "html.h"
#include "store.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

static uint32_t fold(uint32_t c)
{
    if (c >= 'A' && c <= 'Z')
        return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) /* Latin-1 capitals */
        return c + 32;
    switch (c) {
    case 0x0622: /* آ */
    case 0x0623: /* أ */
    case 0x0625: /* إ */
    case 0x0671: /* ٱ */
        return 0x0627; /* ا */
    case 0x0629: /* ة */
        return 0x0647; /* ه */
    case 0x0649: /* ى */
        return 0x064A; /* ي */
    case '\t':
    case '\n':
    case '\r':
    case 0xA0:
        return ' ';
    }
    return c;
}

/* Characters ignored when matching: tashkeel, tatweel, invisible marks. */
static int dropped(uint32_t c)
{
    return (c >= 0x064B && c <= 0x065F) || c == 0x0670 || c == 0x0640 || (c >= 0x200B && c <= 0x200F) ||
           (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069) || c == 0xFEFF;
}

static void put_utf8(strbuf *b, uint32_t c)
{
    char u[4];
    int n;
    if (c < 0x80) { u[0] = (char)c; n = 1; }
    else if (c < 0x800) { u[0] = (char)(0xC0 | (c >> 6)); u[1] = (char)(0x80 | (c & 0x3F)); n = 2; }
    else if (c < 0x10000) {
        u[0] = (char)(0xE0 | (c >> 12)); u[1] = (char)(0x80 | ((c >> 6) & 0x3F)); u[2] = (char)(0x80 | (c & 0x3F)); n = 3;
    } else {
        u[0] = (char)(0xF0 | (c >> 18)); u[1] = (char)(0x80 | ((c >> 12) & 0x3F));
        u[2] = (char)(0x80 | ((c >> 6) & 0x3F)); u[3] = (char)(0x80 | (c & 0x3F)); n = 4;
    }
    sb_append(b, u, (size_t)n);
}

char *search_normalize(const char *s)
{
    strbuf b;
    sb_init(&b);
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    int space = 1; /* drops leading spaces too */
    while (*p) {
        uint32_t c;
        int extra;
        if (*p < 0x80) { c = *p; extra = 0; }
        else if ((*p & 0xE0) == 0xC0) { c = *p & 0x1F; extra = 1; }
        else if ((*p & 0xF0) == 0xE0) { c = *p & 0x0F; extra = 2; }
        else if ((*p & 0xF8) == 0xF0) { c = *p & 0x07; extra = 3; }
        else { p++; continue; }
        p++;
        for (int i = 0; i < extra; i++) {
            if ((*p & 0xC0) != 0x80) { c = 0xFFFD; break; }
            c = (c << 6) | (*p++ & 0x3F);
        }
        if (dropped(c))
            continue;
        c = fold(c);
        if (c == ' ') {
            if (space)
                continue;
            space = 1;
        } else {
            space = 0;
        }
        put_utf8(&b, c);
    }
    while (b.len && b.s[b.len - 1] == ' ')
        b.s[--b.len] = 0;
    char *r = sb_take(&b);
    return r ? r : xstrdup("");
}

static int contains(const char *text, const char *needle)
{
    if (!text || !*text)
        return 0;
    char *n = search_normalize(text);
    int hit = strstr(n, needle) != NULL;
    free(n);
    return hit;
}

int search_articles(const char *query, int **out)
{
    *out = NULL;
    char *q = search_normalize(query);
    if (!*q) {
        free(q);
        return -1;
    }
    int n = 0, total = store_article_count();
    int *res = malloc(sizeof(int) * (total ? total : 1));
    for (int i = 0; res && i < total; i++) {
        const article_t *a = store_article(i);
        int hit = contains(a->title, q) || contains(a->summary, q);
        if (!hit) { /* the full text is read only when needed */
            char *body = store_load_body(a->id);
            char *text = body ? html_strip_images(body) : NULL; /* picture markers are not text */
            hit = contains(text, q);
            free(text);
            free(body);
        }
        if (hit)
            res[n++] = i;
    }
    free(q);
    if (!n) {
        free(res);
        res = NULL;
    }
    *out = res;
    return n;
}
