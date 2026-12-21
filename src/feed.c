#include "feed.h"

#include "charset.h"
#include "html.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <expat.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define NS_ATOM "http://www.w3.org/2005/Atom"
#define NS_RSS1 "http://purl.org/rss/1.0/"
#define NS_CONTENT "http://purl.org/rss/1.0/modules/content/"
#define NS_DC "http://purl.org/dc/elements/1.1/"
#define NS_MEDIA "http://search.yahoo.com/mrss/"
#define NS_RDF "http://www.w3.org/1999/02/22-rdf-syntax-ns#"

typedef enum { F_NONE, F_TITLE, F_LINK, F_GUID, F_CONTENT, F_SUMMARY, F_DATE, F_UPDATED, F_FEED_TITLE } field_t;

typedef struct {
    feed_t *feed;
    const char *base;
    int depth;
    int is_feed;
    int cap;

    int in_item, item_depth;
    feed_item_t cur;
    char *date_s, *updated_s;
    int image_prio; /* lower is better; 99 = none */

    field_t field;
    int field_depth;
    int field_markup; /* re-serialize child elements (Atom xhtml content) */
    strbuf text;
} pstate;

/* Splits an expat "ns local" name. */
static const char *split_name(const char *name, char *ns, size_t nssz)
{
    const char *sp = strchr(name, ' ');
    if (!sp) {
        ns[0] = 0;
        return name;
    }
    size_t n = (size_t)(sp - name);
    if (n >= nssz)
        n = nssz - 1;
    memcpy(ns, name, n);
    ns[n] = 0;
    return sp + 1;
}

static const char *attr(const char **atts, const char *name)
{
    for (int i = 0; atts[i]; i += 2) {
        const char *a = strchr(atts[i], ' ');
        a = a ? a + 1 : atts[i];
        if (strcmp(a, name) == 0)
            return atts[i + 1];
    }
    return NULL;
}

static int looks_like_image(const char *url, const char *type, const char *medium)
{
    if (medium && strcmp(medium, "image") == 0)
        return 1;
    if (type && strncmp(type, "image/", 6) == 0)
        return 1;
    if (type && *type)
        return 0;
    if (!url)
        return 0;
    const char *q = strchr(url, '?');
    size_t len = q ? (size_t)(q - url) : strlen(url);
    const char *exts[] = {".jpg", ".jpeg", ".png", ".webp", ".gif", NULL};
    for (int i = 0; exts[i]; i++) {
        size_t el = strlen(exts[i]);
        if (len >= el && strncasecmp(url + len - el, exts[i], el) == 0)
            return 1;
    }
    return 0;
}

static void offer_image(pstate *s, const char *url, int prio)
{
    if (!url || !*url || prio >= s->image_prio)
        return;
    char *abs = url_resolve(s->base, url);
    if (!abs || !url_is_valid(abs)) {
        free(abs);
        return;
    }
    free(s->cur.image_url);
    s->cur.image_url = abs;
    s->image_prio = prio;
}

static void begin_field(pstate *s, field_t f, int markup)
{
    s->field = f;
    s->field_depth = s->depth;
    s->field_markup = markup;
    sb_free(&s->text);
}

static void set_str(char **dst, char *val)
{
    if (*dst || !val || !*val) {
        free(val);
        return;
    }
    *dst = val;
}

static void end_field(pstate *s)
{
    char *t = sb_take(&s->text);
    switch (s->field) {
    case F_TITLE:
        set_str(&s->cur.title, t);
        break;
    case F_LINK:
        set_str(&s->cur.link, str_trim(t));
        break;
    case F_GUID:
        set_str(&s->cur.guid, str_trim(t));
        break;
    case F_CONTENT:
        set_str(&s->cur.content, t);
        break;
    case F_SUMMARY:
        set_str(&s->cur.summary, t);
        break;
    case F_DATE:
        set_str(&s->date_s, t);
        break;
    case F_UPDATED:
        set_str(&s->updated_s, t);
        break;
    case F_FEED_TITLE:
        set_str(&s->feed->title, t);
        break;
    default:
        free(t);
    }
    s->field = F_NONE;
}

static void free_item(feed_item_t *it)
{
    free(it->title);
    free(it->link);
    free(it->guid);
    free(it->content);
    free(it->summary);
    free(it->image_url);
    memset(it, 0, sizeof(*it));
}

static void end_item(pstate *s)
{
    feed_item_t *it = &s->cur;
    char *title = html_clean_inline(it->title);
    str_trim(title);
    free(it->title);
    it->title = title;

    if (it->link) {
        char *abs = url_resolve(s->base, it->link);
        free(it->link);
        it->link = abs;
    }
    if ((!it->link || !url_is_valid(it->link)) && it->guid && url_is_valid(it->guid)) {
        free(it->link);
        it->link = xstrdup(it->guid);
    }
    it->date = feed_parse_date(s->date_s);
    if (!it->date)
        it->date = feed_parse_date(s->updated_s);
    if (!it->image_url) {
        const char *html = it->content ? it->content : it->summary;
        if (html)
            it->image_url = html_find_image(html, strlen(html), it->link ? it->link : s->base);
    }

    int usable = (it->title && *it->title) || it->link || it->content || it->summary;
    if (usable) {
        if (s->feed->nitems == s->cap) {
            int cap = s->cap ? s->cap * 2 : 32;
            feed_item_t *ni = realloc(s->feed->items, sizeof(feed_item_t) * cap);
            if (ni) {
                s->feed->items = ni;
                s->cap = cap;
            }
        }
        if (s->feed->nitems < s->cap) {
            s->feed->items[s->feed->nitems++] = *it;
            memset(it, 0, sizeof(*it));
        }
    }
    free_item(it);
    free(s->date_s);
    free(s->updated_s);
    s->date_s = s->updated_s = NULL;
    s->in_item = 0;
}

/* Appends an element tag (for xhtml content) to the field text. */
static void serialize_tag(pstate *s, const char *local, const char **atts, int closing)
{
    sb_puts(&s->text, closing ? "</" : "<");
    sb_puts(&s->text, local);
    for (int i = 0; !closing && atts[i]; i += 2) {
        const char *a = strchr(atts[i], ' ');
        a = a ? a + 1 : atts[i];
        if (strcmp(a, "src") && strcmp(a, "href") && strcmp(a, "class") && strcmp(a, "id"))
            continue;
        sb_putc(&s->text, ' ');
        sb_puts(&s->text, a);
        sb_puts(&s->text, "=\"");
        for (const char *v = atts[i + 1]; *v; v++) {
            if (*v == '"')
                sb_puts(&s->text, "&quot;");
            else if (*v == '&')
                sb_puts(&s->text, "&amp;");
            else
                sb_putc(&s->text, *v);
        }
        sb_putc(&s->text, '"');
    }
    sb_putc(&s->text, '>');
}

static void XMLCALL on_start(void *ud, const char *name, const char **atts)
{
    pstate *s = ud;
    s->depth++;
    char ns[128];
    const char *local = split_name(name, ns, sizeof(ns));
    int atom = strcmp(ns, NS_ATOM) == 0;
    int plain = !ns[0] || strcmp(ns, NS_RSS1) == 0; /* RSS 2.0 or RSS 1.0 */

    if (s->depth == 1) {
        s->is_feed = (strcmp(local, "rss") == 0 && !ns[0]) || (strcmp(local, "RDF") == 0) ||
                     (strcmp(local, "feed") == 0 && atom);
        return;
    }
    if (s->field != F_NONE) {
        if (s->field_markup)
            serialize_tag(s, local, atts, 0);
        return;
    }
    if (!s->in_item) {
        if ((plain && strcmp(local, "item") == 0) || (atom && strcmp(local, "entry") == 0)) {
            s->in_item = 1;
            s->item_depth = s->depth;
            memset(&s->cur, 0, sizeof(s->cur));
            s->image_prio = 99;
        } else if (strcmp(local, "title") == 0 && (plain || atom) && s->depth <= 3 && !s->feed->title) {
            begin_field(s, F_FEED_TITLE, 0);
        }
        return;
    }

    if (strcmp(local, "title") == 0 && (plain || atom)) {
        begin_field(s, F_TITLE, 0);
    } else if (strcmp(local, "link") == 0 && atom) {
        const char *rel = attr(atts, "rel"), *href = attr(atts, "href"), *type = attr(atts, "type");
        if (!rel || strcmp(rel, "alternate") == 0) {
            if (href && !s->cur.link)
                s->cur.link = xstrdup(href);
        } else if (strcmp(rel, "enclosure") == 0 && looks_like_image(href, type, NULL)) {
            offer_image(s, href, 1);
        }
    } else if (strcmp(local, "link") == 0 && plain) {
        begin_field(s, F_LINK, 0);
    } else if ((strcmp(local, "guid") == 0 && plain) || (strcmp(local, "id") == 0 && atom)) {
        begin_field(s, F_GUID, 0);
    } else if (strcmp(local, "encoded") == 0 && strcmp(ns, NS_CONTENT) == 0) {
        begin_field(s, F_CONTENT, 0);
    } else if (strcmp(local, "content") == 0 && atom) {
        const char *type = attr(atts, "type");
        begin_field(s, F_CONTENT, type && strcmp(type, "xhtml") == 0);
    } else if ((strcmp(local, "description") == 0 && plain) || (strcmp(local, "summary") == 0 && atom)) {
        const char *type = attr(atts, "type");
        begin_field(s, F_SUMMARY, atom && type && strcmp(type, "xhtml") == 0);
    } else if ((strcmp(local, "pubDate") == 0 && plain) || (strcmp(local, "published") == 0 && atom) ||
               (strcmp(local, "issued") == 0 && atom) || (strcmp(local, "date") == 0 && strcmp(ns, NS_DC) == 0)) {
        begin_field(s, F_DATE, 0);
    } else if (strcmp(local, "updated") == 0 && atom) {
        begin_field(s, F_UPDATED, 0);
    } else if (strcmp(ns, NS_MEDIA) == 0 && strcmp(local, "content") == 0) {
        const char *url = attr(atts, "url");
        if (looks_like_image(url, attr(atts, "type"), attr(atts, "medium")))
            offer_image(s, url, 1);
    } else if (strcmp(ns, NS_MEDIA) == 0 && strcmp(local, "thumbnail") == 0) {
        offer_image(s, attr(atts, "url"), 2);
    } else if (strcmp(local, "enclosure") == 0 && plain) {
        const char *url = attr(atts, "url");
        if (looks_like_image(url, attr(atts, "type"), NULL))
            offer_image(s, url, 1);
    }
}

static void XMLCALL on_end(void *ud, const char *name)
{
    pstate *s = ud;
    if (s->field != F_NONE) {
        if (s->depth == s->field_depth) {
            end_field(s);
        } else if (s->field_markup) {
            char ns[128];
            serialize_tag(s, split_name(name, ns, sizeof(ns)), NULL, 1);
        }
    } else if (s->in_item && s->depth == s->item_depth) {
        end_item(s);
    }
    s->depth--;
}

static void XMLCALL on_text(void *ud, const char *t, int len)
{
    pstate *s = ud;
    if (s->field == F_NONE)
        return;
    if (s->field_markup) {
        /* Re-escape so the HTML converter sees the same text. */
        for (int i = 0; i < len; i++) {
            if (t[i] == '<')
                sb_puts(&s->text, "&lt;");
            else if (t[i] == '&')
                sb_puts(&s->text, "&amp;");
            else
                sb_putc(&s->text, t[i]);
        }
    } else {
        sb_append(&s->text, t, (size_t)len);
    }
}

static int XMLCALL on_unknown_encoding(void *data, const char *name, XML_Encoding *info)
{
    (void)data;
    const unsigned short *t = charset_table(name);
    if (!t)
        return XML_STATUS_ERROR;
    for (int i = 0; i < 128; i++)
        info->map[i] = i;
    for (int i = 0; i < 128; i++)
        info->map[128 + i] = t[i];
    info->data = NULL;
    info->convert = NULL;
    info->release = NULL;
    return XML_STATUS_OK;
}

/* Many feeds use HTML entities (&nbsp; &hellip;) or bare '&', which are XML
 * errors. Rewrites them outside CDATA sections into valid references. */
static char *fix_entities(const char *data, size_t len, size_t *out_len)
{
    strbuf b;
    sb_init(&b);
    const char *p = data, *end = data + len;
    while (p < end) {
        if (end - p >= 9 && strncmp(p, "<![CDATA[", 9) == 0) {
            const char *q = p + 9;
            while (q + 3 <= end && strncmp(q, "]]>", 3) != 0)
                q++;
            q = q + 3 <= end ? q + 3 : end;
            sb_append(&b, p, (size_t)(q - p));
            p = q;
            continue;
        }
        if (*p != '&') {
            const char *q = p;
            while (q < end && *q != '&' && *q != '<')
                q++;
            if (q == p)
                q++; /* a '<' that does not start CDATA */
            sb_append(&b, p, (size_t)(q - p));
            p = q;
            continue;
        }
        /* p at '&' */
        const char *q = p + 1;
        if (q < end && *q == '#') {
            sb_putc(&b, '&');
            p++;
            continue;
        }
        const char *ns = q;
        while (q < end && isalnum((unsigned char)*q) && q - ns < 12)
            q++;
        size_t nl = (size_t)(q - ns);
        if (nl && q < end && *q == ';') {
            static const char *const xml_ents[] = {"amp", "lt", "gt", "quot", "apos"};
            int is_xml = 0;
            for (int i = 0; i < 5; i++)
                if (strlen(xml_ents[i]) == nl && strncmp(ns, xml_ents[i], nl) == 0)
                    is_xml = 1;
            if (is_xml) {
                sb_append(&b, p, nl + 2);
            } else {
                unsigned cp = html_entity_lookup(ns, nl);
                char num[16];
                snprintf(num, sizeof(num), "&#%u;", cp ? cp : 0xFFFDu);
                sb_puts(&b, num);
            }
            p = q + 1;
            continue;
        }
        sb_puts(&b, "&amp;");
        p++;
    }
    *out_len = b.len;
    return sb_take(&b);
}

int feed_parse(const char *data, size_t len, const char *base_url, feed_t *out)
{
    memset(out, 0, sizeof(*out));
    if (!data)
        return -1;
    /* expat rejects whitespace or a BOM before the XML declaration. */
    if (len >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        data += 3;
        len -= 3;
    }
    while (len && isspace((unsigned char)*data)) {
        data++;
        len--;
    }
    size_t flen;
    char *fixed = fix_entities(data, len, &flen);
    if (!fixed)
        return -1;

    pstate s;
    memset(&s, 0, sizeof(s));
    s.feed = out;
    s.base = base_url;
    sb_init(&s.text);

    XML_Parser p = XML_ParserCreateNS(NULL, ' ');
    if (!p) {
        free(fixed);
        return -1;
    }
    XML_SetUserData(p, &s);
    XML_SetElementHandler(p, on_start, on_end);
    XML_SetCharacterDataHandler(p, on_text);
    XML_SetUnknownEncodingHandler(p, on_unknown_encoding, NULL);
    XML_Parse(p, fixed, (int)flen, 1); /* items parsed before an error are kept */
    XML_ParserFree(p);
    free(fixed);

    /* Keep an item cut off by an XML error if it has content. */
    if (s.in_item) {
        if (s.field != F_NONE)
            end_field(&s);
        end_item(&s);
    }
    sb_free(&s.text);
    free(s.date_s);
    free(s.updated_s);
    if (s.feed->title) {
        char *t = html_clean_inline(s.feed->title);
        free(s.feed->title);
        s.feed->title = str_trim(t);
    }
    return s.is_feed ? 0 : -1;
}

void feed_free(feed_t *f)
{
    for (int i = 0; i < f->nitems; i++)
        free_item(&f->items[i]);
    free(f->items);
    free(f->title);
    memset(f, 0, sizeof(*f));
}

/* ------------------------------------------------------------ dates */

static int64_t days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t)era * 146097 + doe - 719468;
}

static int read_int(const char **p, int maxdigits)
{
    int v = 0, n = 0;
    while (n < maxdigits && isdigit((unsigned char)**p)) {
        v = v * 10 + (**p - '0');
        (*p)++;
        n++;
    }
    return n ? v : -1;
}

static void skip_ws(const char **p)
{
    while (**p == ' ' || **p == '\t' || **p == '\n' || **p == '\r' || **p == ',')
        (*p)++;
}

/* Parses a zone offset (Z, +hh:mm, +hhmm, GMT, EST...) into seconds east of UTC. */
static int parse_zone(const char *p)
{
    skip_ws(&p);
    if (*p == '+' || *p == '-') {
        int sign = *p == '-' ? -1 : 1;
        p++;
        int hh = read_int(&p, 2);
        if (*p == ':')
            p++;
        int mm = read_int(&p, 2);
        if (hh < 0)
            return 0;
        return sign * (hh * 3600 + (mm > 0 ? mm * 60 : 0));
    }
    static const struct {
        const char *n;
        int h;
    } zones[] = {{"EST", -5}, {"EDT", -4}, {"CST", -6}, {"CDT", -5}, {"MST", -7},
                 {"MDT", -6}, {"PST", -8}, {"PDT", -7}, {NULL, 0}};
    for (int i = 0; zones[i].n; i++)
        if (strncmp(p, zones[i].n, 3) == 0)
            return zones[i].h * 3600;
    return 0; /* Z, GMT, UT, UTC or unknown */
}

static int64_t make_time(int y, int mo, int d, int h, int mi, int se, int zone)
{
    if (y < 1970 || y > 2200 || mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 24 || mi < 0 ||
        mi > 59 || se < 0 || se > 60)
        return 0;
    return days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + se - zone;
}

int64_t feed_parse_date(const char *s)
{
    if (!s)
        return 0;
    const char *p = s;
    skip_ws(&p);

    /* ISO 8601: YYYY-MM-DD[Thh:mm[:ss[.fff]]][zone] */
    if (isdigit((unsigned char)p[0]) && isdigit((unsigned char)p[1]) && isdigit((unsigned char)p[2]) &&
        isdigit((unsigned char)p[3]) && p[4] == '-') {
        int y = read_int(&p, 4);
        p++;
        int mo = read_int(&p, 2);
        if (*p == '-')
            p++;
        int d = read_int(&p, 2);
        int h = 0, mi = 0, se = 0;
        if (*p == 'T' || *p == 't' || *p == ' ') {
            p++;
            h = read_int(&p, 2);
            if (*p == ':')
                p++;
            mi = read_int(&p, 2);
            if (*p == ':') {
                p++;
                se = read_int(&p, 2);
            }
            if (*p == '.' || *p == ',') {
                p++;
                while (isdigit((unsigned char)*p))
                    p++;
            }
        }
        return make_time(y, mo, d, h, mi, se < 0 ? 0 : se, parse_zone(p));
    }

    /* RFC 822: [Day,] DD Mon YYYY hh:mm[:ss] zone */
    if (isalpha((unsigned char)*p)) {
        while (isalpha((unsigned char)*p))
            p++;
        skip_ws(&p);
    }
    int d = read_int(&p, 2);
    skip_ws(&p);
    static const char *const months[] = {"jan", "feb", "mar", "apr", "may", "jun",
                                         "jul", "aug", "sep", "oct", "nov", "dec"};
    int mo = 0;
    for (int i = 0; i < 12; i++)
        if (strncasecmp(p, months[i], 3) == 0)
            mo = i + 1;
    if (!mo)
        return 0;
    while (isalpha((unsigned char)*p) || *p == '.')
        p++;
    skip_ws(&p);
    int y = read_int(&p, 4);
    if (y >= 0 && y < 100)
        y += y < 70 ? 2000 : 1900;
    skip_ws(&p);
    int h = 0, mi = 0, se = 0;
    if (isdigit((unsigned char)*p)) {
        h = read_int(&p, 2);
        if (*p == ':')
            p++;
        mi = read_int(&p, 2);
        if (*p == ':') {
            p++;
            se = read_int(&p, 2);
        }
    }
    return make_time(y, mo, d, h, mi, se < 0 ? 0 : se, parse_zone(p));
}
