#include "html.h"

#include "charset.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* ------------------------------------------------------------ entities */

static const struct {
    const char *name;
    unsigned cp;
} entities[] = {
    {"amp", '&'},       {"lt", '<'},        {"gt", '>'},        {"quot", '"'},      {"apos", '\''},
    {"nbsp", 0xA0},     {"hellip", 0x2026}, {"mdash", 0x2014},  {"ndash", 0x2013},  {"lsquo", 0x2018},
    {"rsquo", 0x2019},  {"ldquo", 0x201C},  {"rdquo", 0x201D},  {"laquo", 0xAB},    {"raquo", 0xBB},
    {"copy", 0xA9},     {"reg", 0xAE},      {"trade", 0x2122},  {"bull", 0x2022},   {"middot", 0xB7},
    {"deg", 0xB0},      {"times", 0xD7},    {"divide", 0xF7},   {"shy", 0xAD},      {"zwnj", 0x200C},
    {"zwj", 0x200D},    {"lrm", 0x200E},    {"rlm", 0x200F},    {"euro", 0x20AC},   {"pound", 0xA3},
    {"cent", 0xA2},     {"yen", 0xA5},      {"sect", 0xA7},     {"para", 0xB6},     {"frac12", 0xBD},
    {"frac14", 0xBC},   {"frac34", 0xBE},   {"eacute", 0xE9},   {"egrave", 0xE8},   {"agrave", 0xE0},
    {"aacute", 0xE1},   {"ccedil", 0xE7},   {"uuml", 0xFC},     {"ouml", 0xF6},     {"auml", 0xE4},
    {"iacute", 0xED},   {"oacute", 0xF3},   {"uacute", 0xFA},   {"ntilde", 0xF1},   {"szlig", 0xDF},
    {"prime", 0x2032},  {"Prime", 0x2033},  {"thinsp", 0x2009}, {"ensp", 0x2002},   {"emsp", 0x2003},
    {"sbquo", 0x201A},  {"bdquo", 0x201E},  {"dagger", 0x2020}, {"rarr", 0x2192},   {"larr", 0x2190},
    {"minus", 0x2212},  {"plusmn", 0xB1},   {"iexcl", 0xA1},    {"iquest", 0xBF},   {"micro", 0xB5},
};

unsigned html_entity_lookup(const char *name, size_t len)
{
    for (size_t i = 0; i < sizeof(entities) / sizeof(entities[0]); i++)
        if (strlen(entities[i].name) == len && strncmp(entities[i].name, name, len) == 0)
            return entities[i].cp;
    return 0;
}

/* Decodes an entity at p ('&'). Returns the code point and sets *consumed,
 * or returns 0 if it is not a recognizable entity. */
static unsigned decode_entity(const char *p, const char *end, size_t *consumed)
{
    const char *q = p + 1;
    if (q < end && *q == '#') {
        q++;
        unsigned v = 0;
        int hex = q < end && (*q == 'x' || *q == 'X');
        if (hex)
            q++;
        const char *ds = q;
        while (q < end && (hex ? isxdigit((unsigned char)*q) : isdigit((unsigned char)*q)) && q - ds < 8) {
            int d = isdigit((unsigned char)*q) ? *q - '0' : (tolower((unsigned char)*q) - 'a' + 10);
            v = v * (hex ? 16 : 10) + (unsigned)d;
            q++;
        }
        if (q == ds)
            return 0;
        if (q < end && *q == ';')
            q++;
        *consumed = (size_t)(q - p);
        if (v == 0 || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF))
            v = 0xFFFD;
        /* Windows-1252 code points often appear as numeric references. */
        if (v >= 0x80 && v < 0xA0)
            v = charset_table("windows-1252")[v - 0x80];
        return v;
    }
    const char *ns = q;
    while (q < end && isalnum((unsigned char)*q) && q - ns < 10)
        q++;
    size_t nl = (size_t)(q - ns);
    if (!nl)
        return 0;
    for (size_t i = 0; i < sizeof(entities) / sizeof(entities[0]); i++) {
        if (strlen(entities[i].name) == nl && strncmp(entities[i].name, ns, nl) == 0) {
            if (q < end && *q == ';')
                q++;
            *consumed = (size_t)(q - p);
            return entities[i].cp;
        }
    }
    return 0;
}

/* ------------------------------------------------------------ tag parsing */

typedef struct {
    char name[16]; /* lowercase; empty for unknown/too long */
    int closing;
    int self_closing;
    const char *attrs, *attrs_end; /* raw attribute text */
} tag_t;

/* Parses a tag starting at p ('<'). Returns a pointer after '>' or NULL if
 * this is not a tag (the '<' is then treated as text). */
static const char *parse_tag(const char *p, const char *end, tag_t *t)
{
    const char *q = p + 1;
    memset(t, 0, sizeof(*t));
    if (q < end && *q == '/') {
        t->closing = 1;
        q++;
    }
    if (q >= end || !isalpha((unsigned char)*q))
        return NULL;
    size_t n = 0;
    while (q < end && (isalnum((unsigned char)*q) || *q == '-' || *q == ':')) {
        if (n + 1 < sizeof(t->name))
            t->name[n++] = (char)tolower((unsigned char)*q);
        q++;
    }
    t->name[n] = 0;
    t->attrs = q;
    char quote = 0;
    while (q < end) {
        if (quote) {
            if (*q == quote)
                quote = 0;
        } else if (*q == '"' || *q == '\'') {
            quote = *q;
        } else if (*q == '>') {
            break;
        }
        q++;
    }
    t->attrs_end = q;
    if (q > t->attrs && q[-1] == '/')
        t->self_closing = 1;
    return q < end ? q + 1 : end;
}

/* Gets an attribute value (entity-decoded). Returns malloc'd or NULL. */
static char *get_attr(const tag_t *t, const char *name)
{
    size_t nl = strlen(name);
    const char *p = t->attrs, *end = t->attrs_end;
    while (p < end) {
        while (p < end && (isspace((unsigned char)*p) || *p == '/'))
            p++;
        const char *ns = p;
        while (p < end && !isspace((unsigned char)*p) && *p != '=' && *p != '>')
            p++;
        size_t len = (size_t)(p - ns);
        while (p < end && isspace((unsigned char)*p))
            p++;
        const char *vs = NULL, *ve = NULL;
        if (p < end && *p == '=') {
            p++;
            while (p < end && isspace((unsigned char)*p))
                p++;
            if (p < end && (*p == '"' || *p == '\'')) {
                char qc = *p++;
                vs = p;
                while (p < end && *p != qc)
                    p++;
                ve = p;
                if (p < end)
                    p++;
            } else {
                vs = p;
                while (p < end && !isspace((unsigned char)*p))
                    p++;
                ve = p;
            }
        }
        if (len == nl && strncasecmp(ns, name, nl) == 0) {
            if (!vs)
                return xstrdup("");
            /* Decode entities like &amp; in URLs. */
            strbuf b;
            sb_init(&b);
            for (const char *c = vs; c < ve;) {
                size_t used;
                unsigned cp;
                if (*c == '&' && (cp = decode_entity(c, ve, &used))) {
                    char u[4];
                    sb_append(&b, u, (size_t)utf8_encode(cp, u));
                    c += used;
                } else {
                    sb_putc(&b, *c++);
                }
            }
            return sb_take(&b);
        }
        if (len == 0 && p < end)
            p++;
    }
    return NULL;
}

static int in_list(const char *name, const char *const *list)
{
    for (; *list; list++)
        if (strcmp(name, *list) == 0)
            return 1;
    return 0;
}

static const char *const void_tags[] = {"br", "img", "hr", "input", "meta", "link", "source", "wbr",
                                        "area", "base", "col", "embed", "param", "track", NULL};
/* Elements dropped with all their content. */
static const char *const skip_tags[] = {"script", "style", "noscript", "iframe", "svg", "nav", "aside",
                                        "form", "button", "select", "textarea", "template", "head",
                                        "header", "footer", "figcaption", "object", "video", "audio",
                                        "canvas", "math", "dialog", "menu", NULL};
/* Elements whose content is raw text (no tags inside). */
static const char *const raw_tags[] = {"script", "style", "textarea", "template", NULL};
static const char *const block_tags[] = {
    "p",     "div",   "br",   "h1",      "h2",   "h3",      "h4",     "h5",     "h6",   "li",
    "ul",    "ol",    "tr",   "table",   "blockquote", "section", "article", "main", "pre",
    "figure", "dd",   "dt",   "dl",      "hr",   "address", "center", "td",     "th",   "body",
    NULL};
/* Class/id words that mark boilerplate blocks. */
static const char *const junk_words[] = {
    "ad",       "ads",       "advert",     "advertisement", "adsbygoogle", "sponsored", "promo",
    "share",    "sharing",   "social",     "related",       "recommended", "comments",  "comment",
    "newsletter", "subscribe", "subscription", "cookie",    "cookies",     "breadcrumb", "breadcrumbs",
    "sidebar",  "popup",     "modal",      "outbrain",      "taboola",     "banner",    "toolbar",
    "share-buttons", "more-stories", "read-more", "readmore", "tags",      NULL};

/* Only these elements are dropped for junk-looking class/id names, so a
 * class on <body> or <article> never hides the whole page. */
static const char *const junk_checked_tags[] = {"div", "section", "ul", "ol", "span", "figure",
                                                "table", "p", "a", "li", NULL};

/* 1 if one class name (or id) is made of junk words, e.g. "in-article-ads". */
static int junk_name(const char *name, size_t len)
{
    char word[32];
    size_t w = 0;
    /* Utility classes like "[--x:var(--ad-h)]" or "md:hidden" carry no meaning. */
    for (size_t i = 0; i < len; i++)
        if (name[i] == '[' || name[i] == ':' || name[i] == '(' || name[i] == '=')
            return 0;
    for (size_t i = 0; i <= len; i++) {
        char ch = i < len ? name[i] : '-';
        if (ch == '-' || ch == '_') {
            if (w) {
                word[w] = 0;
                if (in_list(word, junk_words))
                    return 1;
            }
            w = 0;
        } else if (w + 1 < sizeof(word)) {
            word[w++] = (char)tolower((unsigned char)ch);
        }
    }
    return 0;
}

static int has_junk_class(const tag_t *t)
{
    static const char *const attrs[] = {"class", "id", NULL};
    if (!in_list(t->name, junk_checked_tags))
        return 0;
    for (int a = 0; attrs[a]; a++) {
        char *v = get_attr(t, attrs[a]);
        if (!v)
            continue;
        int junk = 0;
        for (char *p = v; *p && !junk;) {
            while (*p && isspace((unsigned char)*p))
                p++;
            char *e = p;
            while (*e && !isspace((unsigned char)*e))
                e++;
            if (e > p)
                junk = junk_name(p, (size_t)(e - p));
            p = e;
        }
        free(v);
        if (junk)
            return 1;
    }
    /* Explicit roles for navigation and complementary content. */
    char *role = get_attr(t, "role");
    int r = role && (strcasecmp(role, "navigation") == 0 || strcasecmp(role, "complementary") == 0 ||
                     strcasecmp(role, "banner") == 0 || strcasecmp(role, "contentinfo") == 0);
    free(role);
    return r;
}

/* ------------------------------------------------------------ converter */

enum { C_BODY = 0, C_ARTICLE, C_MAIN, C_COUNT }; /* container kinds, by priority */

typedef struct {
    char *text;
    int ids[C_COUNT];
    int is_image; /* an image marker paragraph: HTML_IMG_MARK + URL */
} para_t;

typedef struct {
    para_t *paras;
    int n, cap;
    strbuf cur;
    int pending_space;
    int word_break; /* after </time>: a space if a word follows */
    int list_item;
    /* container tracking: instance id and nesting depth per kind */
    int next_id;
    int cid[C_COUNT];
    int cdepth[C_COUNT];
    char ctag[C_COUNT][16];
    int no_junk_filter; /* retry mode: keep elements with junk-looking classes */
    int keep_images;    /* add a marker paragraph for each <img> */
} conv_t;

static void flush_para(conv_t *c)
{
    if (!c->cur.len) {
        c->pending_space = 0;
        return;
    }
    char *t = sb_take(&c->cur);
    str_trim(t);
    c->pending_space = 0;
    c->word_break = 0;
    if (!*t) {
        free(t);
        return;
    }
    if (c->n == c->cap) {
        int cap = c->cap ? c->cap * 2 : 32;
        para_t *np = realloc(c->paras, sizeof(para_t) * cap);
        if (!np) {
            free(t);
            return;
        }
        c->paras = np;
        c->cap = cap;
    }
    c->paras[c->n].text = t;
    memcpy(c->paras[c->n].ids, c->cid, sizeof(c->cid));
    c->paras[c->n].is_image = 0;
    c->n++;
}

/* Best image URL of an <img>: from srcset, the widest entry up to 1280px
 * (or the narrowest if all are wider); else a lazy-loading attribute, else
 * src. Returns malloc'd or NULL. */
static char *img_tag_url(const tag_t *t)
{
    char *best = NULL;
    int best_w = 0;
    static const char *const sets[] = {"data-srcset", "srcset", NULL};
    for (int a = 0; sets[a] && !best; a++) {
        char *ss = get_attr(t, sets[a]);
        if (!ss)
            continue;
        /* "url 640w, url 1280w"; density descriptors ("2x") count as 600px each. */
        for (char *p = ss; *p;) {
            while (*p == ',' || isspace((unsigned char)*p))
                p++;
            char *u = p;
            while (*p && !isspace((unsigned char)*p) && *p != ',')
                p++;
            size_t ul = (size_t)(p - u);
            while (*p && isspace((unsigned char)*p))
                p++;
            int w = 1;
            if (isdigit((unsigned char)*p)) {
                char *d;
                double v = strtod(p, &d);
                w = *d == 'x' ? (int)(v * 600) : (int)v;
            }
            while (*p && *p != ',')
                p++;
            if (!ul || strncmp(u, "data:", 5) == 0)
                continue;
            int better = !best || (w <= 1280 ? (best_w > 1280 || w > best_w) : (best_w > 1280 && w < best_w));
            if (better) {
                free(best);
                best = xstrndup(u, ul);
                best_w = w;
            }
        }
        free(ss);
    }
    static const char *const srcs[] = {"data-src", "data-lazy-src", "data-original", "src", NULL};
    for (int a = 0; srcs[a] && !best; a++) {
        char *u = get_attr(t, srcs[a]);
        if (u && *u && strncmp(u, "data:", 5) != 0)
            best = u;
        else
            free(u);
    }
    return best;
}

static int image_url_ok(const char *u);

/* Adds a marker paragraph for an image inside the text. */
static void add_image(conv_t *c, const tag_t *t)
{
    char *w = get_attr(t, "width"), *h = get_attr(t, "height");
    int tiny = (w && atoi(w) > 0 && atoi(w) < 100) || (h && atoi(h) > 0 && atoi(h) < 100);
    free(w);
    free(h);
    char *u = tiny ? NULL : img_tag_url(t);
    if (u)
        str_trim(u);
    if (!u || !image_url_ok(u) || strchr(u, '\n')) {
        free(u);
        return;
    }
    flush_para(c);
    for (int i = 0; i < c->n; i++) /* the same picture twice: keep the first */
        if (c->paras[i].is_image && strcmp(c->paras[i].text + 1, u) == 0) {
            free(u);
            return;
        }
    strbuf b;
    sb_init(&b);
    sb_putc(&b, HTML_IMG_MARK);
    sb_puts(&b, u);
    free(u);
    sb_append(&c->cur, b.s, b.len);
    sb_free(&b);
    flush_para(c);
    c->paras[c->n - 1].is_image = 1;
}

static void add_text(conv_t *c, const char *p, const char *end)
{
    while (p < end) {
        unsigned char ch = (unsigned char)*p;
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f') {
            c->pending_space = 1;
            p++;
            continue;
        }
        char u[4];
        size_t ulen;
        const char *src;
        if (ch == '&') {
            size_t used;
            unsigned cp = decode_entity(p, end, &used);
            if (cp) {
                p += used;
                if (cp == 0xA0 || cp == 0x2009 || cp == 0x2002 || cp == 0x2003) {
                    c->pending_space = 1;
                    continue;
                }
                if (cp == 0xAD) /* soft hyphen */
                    continue;
                ulen = (size_t)utf8_encode(cp, u);
                src = u;
            } else {
                src = p++;
                ulen = 1;
            }
        } else {
            src = p++;
            ulen = 1;
        }
        if (c->word_break && c->cur.len && !c->pending_space) {
            unsigned char ch = (unsigned char)src[0];
            int word = ch >= 0x80 || (ch >= '0' && ch <= '9') || ((ch | 0x20) >= 'a' && (ch | 0x20) <= 'z');
            if (word && c->cur.s[c->cur.len - 1] != ' ')
                sb_putc(&c->cur, ' ');
        }
        c->word_break = 0;
        if (c->pending_space && c->cur.len)
            sb_putc(&c->cur, ' ');
        c->pending_space = 0;
        if (!c->cur.len && c->list_item) {
            sb_puts(&c->cur, "\xE2\x80\xA2 "); /* bullet */
            c->list_item = 0;
        }
        sb_append(&c->cur, src, ulen);
    }
}

static const char *find_close(const char *p, const char *end, const char *name)
{
    size_t nl = strlen(name);
    for (; p + nl + 2 <= end; p++)
        if (p[0] == '<' && p[1] == '/' && strncasecmp(p + 2, name, nl) == 0)
            return p;
    return end;
}

static void track_container(conv_t *c, const tag_t *t)
{
    int kind = -1;
    if (!t->closing) {
        char *ip = get_attr(t, "itemprop");
        if (ip && strstr(ip, "articleBody"))
            kind = C_BODY;
        free(ip);
        if (kind < 0 && strcmp(t->name, "article") == 0)
            kind = C_ARTICLE;
        if (kind < 0 && strcmp(t->name, "main") == 0)
            kind = C_MAIN;
    }
    for (int k = 0; k < C_COUNT; k++) {
        if (c->cdepth[k] > 0 && strcmp(c->ctag[k], t->name) == 0) {
            c->cdepth[k] += t->closing ? -1 : 1;
            if (c->cdepth[k] == 0) {
                flush_para(c);
                c->cid[k] = 0;
            }
            if (!t->closing && k == kind)
                kind = -1; /* nested same tag: already counted */
        }
    }
    if (kind >= 0 && c->cdepth[kind] == 0) {
        flush_para(c);
        c->cid[kind] = ++c->next_id;
        c->cdepth[kind] = 1;
        snprintf(c->ctag[kind], sizeof(c->ctag[kind]), "%s", t->name);
    }
}

static void convert(conv_t *c, const char *html, size_t len)
{
    const char *p = html, *end = html + len;
    char skip_name[16] = "";
    int skip_depth = 0;

    while (p < end) {
        if (*p != '<') {
            const char *q = memchr(p, '<', (size_t)(end - p));
            if (!q)
                q = end;
            if (!skip_depth)
                add_text(c, p, q);
            p = q;
            continue;
        }
        if (end - p >= 4 && strncmp(p, "<!--", 4) == 0) {
            const char *q = p + 4;
            while (q + 3 <= end && strncmp(q, "-->", 3) != 0)
                q++;
            p = q + 3 <= end ? q + 3 : end;
            continue;
        }
        if (end - p >= 2 && (p[1] == '!' || p[1] == '?')) {
            const char *q = memchr(p, '>', (size_t)(end - p));
            p = q ? q + 1 : end;
            continue;
        }
        tag_t t;
        const char *after = parse_tag(p, end, &t);
        if (!after) {
            if (!skip_depth)
                add_text(c, p, p + 1);
            p++;
            continue;
        }
        p = after;
        if (!t.name[0])
            continue;
        int is_void = in_list(t.name, void_tags) || t.self_closing;

        if (skip_depth) {
            if (strcmp(t.name, skip_name) == 0 && !is_void)
                skip_depth += t.closing ? -1 : 1;
            continue;
        }
        if (!t.closing && in_list(t.name, raw_tags)) {
            p = find_close(p, end, t.name);
            continue;
        }
        if (!t.closing && !is_void && (in_list(t.name, skip_tags) || (!c->no_junk_filter && has_junk_class(&t)))) {
            snprintf(skip_name, sizeof(skip_name), "%s", t.name);
            skip_depth = 1;
            continue;
        }
        track_container(c, &t);
        if (in_list(t.name, block_tags)) {
            flush_para(c);
            if (!t.closing && strcmp(t.name, "li") == 0)
                c->list_item = 1;
        } else if (strcmp(t.name, "time") == 0 && t.closing) {
            /* A date is often followed by more text with only a drawn
             * divider between them ("2026</time><span>|</span><span>Updated"). */
            c->word_break = 1;
        } else if (strcmp(t.name, "img") == 0 && !t.closing) {
            if (c->keep_images)
                add_image(c, &t);
            else
                c->pending_space = 1;
        }
    }
    flush_para(c);
}

static char *join(conv_t *c, int kind, int id, int min_chars)
{
    strbuf b;
    sb_init(&b);
    for (int i = 0; i < c->n; i++) {
        if (kind >= 0 && c->paras[i].ids[kind] != id)
            continue;
        if (min_chars && !c->paras[i].is_image) {
            /* Count characters, not bytes, so Arabic is not penalized. */
            int chars = 0;
            for (const unsigned char *s = (unsigned char *)c->paras[i].text; *s; s++)
                chars += (*s & 0xC0) != 0x80;
            if (chars < min_chars)
                continue;
        }
        if (b.len)
            sb_putc(&b, '\n');
        sb_puts(&b, c->paras[i].text);
    }
    return sb_take(&b);
}

static void conv_free(conv_t *c)
{
    for (int i = 0; i < c->n; i++)
        free(c->paras[i].text);
    free(c->paras);
    sb_free(&c->cur);
}

static char *to_text(const char *html, size_t len, int keep_images)
{
    conv_t c;
    memset(&c, 0, sizeof(c));
    c.keep_images = keep_images;
    convert(&c, html ? html : "", html ? len : 0);
    char *r = join(&c, -1, 0, 0);
    conv_free(&c);
    return r;
}

char *html_to_text(const char *html, size_t len) { return to_text(html, len, 0); }
char *html_to_text_imgs(const char *html, size_t len) { return to_text(html, len, 1); }

static char *extract(const char *html, size_t len, int no_junk_filter, int keep_images)
{
    conv_t c;
    memset(&c, 0, sizeof(c));
    c.no_junk_filter = no_junk_filter;
    c.keep_images = keep_images;
    convert(&c, html ? html : "", html ? len : 0);

    /* For each container kind (by priority), find the instance with the most
     * text; use it if it holds a real article's worth of text. */
    char *r = NULL;
    for (int k = 0; k < C_COUNT && !r; k++) {
        int best_id = 0;
        size_t best_len = 0;
        for (int i = 0; i < c.n; i++) {
            int id = c.paras[i].ids[k];
            if (!id || (i > 0 && c.paras[i - 1].ids[k] == id))
                continue; /* count each instance once, from its first paragraph */
            size_t total = 0;
            for (int j = i; j < c.n; j++)
                if (c.paras[j].ids[k] == id && !c.paras[j].is_image)
                    total += strlen(c.paras[j].text);
            if (total > best_len) {
                best_len = total;
                best_id = id;
            }
        }
        if (best_id && best_len > 400)
            r = join(&c, k, best_id, 25);
    }
    if (!r)
        r = join(&c, -1, 0, 40);
    conv_free(&c);
    return r;
}

static char *extract_article(const char *html, size_t len, int keep_images)
{
    char *r = extract(html, len, 0, keep_images);
    if (r && html_text_chars(r) < 200) {
        /* Probably a page-wide wrapper was mistaken for boilerplate. */
        char *r2 = extract(html, len, 1, keep_images);
        if (r2 && html_text_chars(r2) > html_text_chars(r)) {
            free(r);
            return r2;
        }
        free(r2);
    }
    return r;
}

static int image_url_ok(const char *u)
{
    if (!u || !*u || strncmp(u, "data:", 5) == 0)
        return 0;
    /* Skip obvious tracking pixels and icons. */
    const char *bad[] = {"pixel", "spacer", "blank.gif", "feeds.feedburner", "/icon", "logo", "avatar",
                         "emoji", "gravatar", "1x1", NULL};
    for (int i = 0; bad[i]; i++)
        if (strstr(u, bad[i]))
            return 0;
    return 1;
}

char *html_extract_article(const char *html, size_t len) { return extract_article(html, len, 0); }
char *html_extract_article_imgs(const char *html, size_t len) { return extract_article(html, len, 1); }

int html_text_chars(const char *text)
{
    int n = 0;
    for (const char *p = text; p && *p;) {
        const char *e = strchr(p, '\n');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (*p != HTML_IMG_MARK)
            for (size_t k = 0; k < l; k++)
                n += ((unsigned char)p[k] & 0xC0) != 0x80;
        p += l + (e ? 1 : 0);
    }
    return n;
}

char *html_strip_images(const char *text)
{
    strbuf b;
    sb_init(&b);
    for (const char *p = text ? text : ""; *p;) {
        const char *e = strchr(p, '\n');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (*p != HTML_IMG_MARK && l) {
            if (b.len)
                sb_putc(&b, '\n');
            sb_append(&b, p, l);
        }
        p += l + (e ? 1 : 0);
    }
    return b.s ? sb_take(&b) : xstrdup("");
}

int html_take_images(char **text, const char *base, int max, char ***urls_out)
{
    char **urls = calloc((size_t)(max > 0 ? max : 1), sizeof(char *));
    int n = 0;
    strbuf b;
    sb_init(&b);
    for (const char *p = *text ? *text : ""; *p;) {
        const char *e = strchr(p, '\n');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (*p == HTML_IMG_MARK) {
            char *raw = xstrndup(p + 1, l - 1);
            char *abs = raw ? url_resolve(base, raw) : NULL;
            free(raw);
            int dup = 0;
            for (int k = 0; abs && k < n && !dup; k++)
                dup = strcmp(urls[k], abs) == 0;
            if (urls && abs && !dup && n < max && url_is_valid(abs)) {
                char mark[16];
                snprintf(mark, sizeof(mark), "%c%d", HTML_IMG_MARK, n);
                if (b.len)
                    sb_putc(&b, '\n');
                sb_puts(&b, mark);
                urls[n++] = abs;
            } else {
                free(abs);
            }
        } else if (l) {
            if (b.len)
                sb_putc(&b, '\n');
            sb_append(&b, p, l);
        }
        p += l + (e ? 1 : 0);
    }
    free(*text);
    *text = b.s ? sb_take(&b) : xstrdup("");
    *urls_out = urls;
    return n;
}

char *html_find_image(const char *html, size_t len, const char *base)
{
    if (!html)
        return NULL;
    const char *p = html, *end = html + len;
    char *found = NULL;
    while (p < end && !found) {
        const char *q = memchr(p, '<', (size_t)(end - p));
        if (!q)
            break;
        tag_t t;
        const char *after = parse_tag(q, end, &t);
        if (!after) {
            p = q + 1;
            continue;
        }
        p = after;
        if (t.closing)
            continue;
        if (strcmp(t.name, "meta") == 0) {
            char *prop = get_attr(&t, "property");
            if (!prop)
                prop = get_attr(&t, "name");
            if (prop && (strcmp(prop, "og:image") == 0 || strcmp(prop, "twitter:image") == 0)) {
                char *u = get_attr(&t, "content");
                if (image_url_ok(u))
                    found = u;
                else
                    free(u);
            }
            free(prop);
        } else if (strcmp(t.name, "img") == 0) {
            char *w = get_attr(&t, "width"), *h = get_attr(&t, "height");
            int tiny = (w && atoi(w) > 0 && atoi(w) < 80) || (h && atoi(h) > 0 && atoi(h) < 80);
            free(w);
            free(h);
            char *u = get_attr(&t, "data-src");
            if (!u || !*u) {
                free(u);
                u = get_attr(&t, "src");
            }
            if (!tiny && image_url_ok(u))
                found = u;
            else
                free(u);
        }
    }
    if (!found)
        return NULL;
    str_trim(found);
    char *abs = url_resolve(base, found);
    free(found);
    if (abs && !url_is_valid(abs)) {
        free(abs);
        return NULL;
    }
    return abs;
}

char *html_clean_inline(const char *s)
{
    if (!s)
        return xstrdup("");
    char *t = html_to_text(s, strlen(s));
    for (char *c = t; *c; c++)
        if (*c == '\n')
            *c = ' ';
    return t;
}
