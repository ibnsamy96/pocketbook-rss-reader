#include "srcfile.h"

#include "search.h"
#include "util.h"
#include "xml.h"

#include "cJSON.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

void srcfile_free(srcfile_t *f)
{
    if (!f)
        return;
    for (int i = 0; i < f->n; i++) {
        free(f->items[i].name);
        free(f->items[i].url);
        free(f->items[i].folder);
        free(f->items[i].key);
    }
    free(f->items);
    memset(f, 0, sizeof(*f));
}

/* A trimmed copy with line breaks and tabs as spaces; NULL when nothing is left. */
static char *clean_text(const char *s)
{
    if (!s)
        return NULL;
    char *c = xstrdup(s);
    if (!c)
        return NULL;
    for (char *p = c; *p; p++)
        if (*p == '\n' || *p == '\r' || *p == '\t')
            *p = ' ';
    str_trim(c);
    if (!*c) {
        free(c);
        return NULL;
    }
    return c;
}

int srcfile_add(srcfile_t *f, const char *name, const char *url, const char *folder, int disabled, int max)
{
    char *u = clean_text(url);
    if (!u || !url_is_valid(u)) {
        free(u);
        return -1;
    }
    char *key = url_normalize(u);
    for (int i = 0; key && i < f->n; i++)
        if (f->items[i].key && strcmp(f->items[i].key, key) == 0) {
            free(u);
            free(key);
            return 1;
        }
    if (f->n >= SRCFILE_MAX || f->n % 64 == 0) {
        srcfile_entry_t *ni = f->n >= SRCFILE_MAX ? NULL : realloc(f->items, sizeof(*ni) * (size_t)(f->n + 64));
        if (!ni) {
            free(u);
            free(key);
            return -1;
        }
        f->items = ni;
    }
    char *nm = clean_text(name);
    if (!nm)
        nm = url_host(u);
    f->items[f->n++] = (srcfile_entry_t){nm, u, clean_text(folder), disabled ? 1 : 0, max > 0 ? max : 0, key};
    return 0;
}

static void count_folders(srcfile_t *f)
{
    char **seen = NULL;
    int ns = 0;
    for (int i = 0; i < f->n; i++) {
        char *k = f->items[i].folder ? search_normalize(f->items[i].folder) : NULL;
        if (!k)
            continue;
        int found = 0;
        for (int j = 0; j < ns && !found; j++)
            found = strcmp(seen[j], k) == 0;
        char **ns2 = found ? NULL : realloc(seen, sizeof(char *) * (size_t)(ns + 1));
        if (ns2) {
            seen = ns2;
            seen[ns++] = k;
        } else {
            free(k);
        }
    }
    for (int j = 0; j < ns; j++)
        free(seen[j]);
    free(seen);
    f->nfolders = ns;
}

/* ------------------------------------------------------------ JSON */

int srcfile_read_json(const char *data, size_t len, srcfile_t *out)
{
    memset(out, 0, sizeof(*out));
    if (!data)
        return -1;
    if (len >= 3 && (unsigned char)data[0] == 0xEF && (unsigned char)data[1] == 0xBB &&
        (unsigned char)data[2] == 0xBF) {
        data += 3;
        len -= 3;
    }
    cJSON *root = cJSON_ParseWithLength(data, len);
    const cJSON *arr = root ? cJSON_GetObjectItemCaseSensitive(root, "sources") : NULL;
    if (!cJSON_IsArray(arr)) {
        cJSON_Delete(root);
        return -1;
    }
    const cJSON *it;
    cJSON_ArrayForEach(it, arr)
    {
        out->total++;
        if (!cJSON_IsObject(it))
            continue;
        const cJSON *u = cJSON_GetObjectItemCaseSensitive(it, "url");
        const cJSON *nm = cJSON_GetObjectItemCaseSensitive(it, "name");
        const cJSON *tg = cJSON_GetObjectItemCaseSensitive(it, "tag");
        const cJSON *mx = cJSON_GetObjectItemCaseSensitive(it, "max");
        if (!cJSON_IsString(u))
            continue;
        double m = cJSON_IsNumber(mx) ? mx->valuedouble : 0;
        int max = m >= 1 ? (m > 1000000 ? 1000000 : (int)m) : 0;
        srcfile_add(out, cJSON_IsString(nm) ? nm->valuestring : NULL, u->valuestring,
                    cJSON_IsString(tg) ? tg->valuestring : NULL,
                    cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "disabled")), max);
    }
    cJSON_Delete(root);
    count_folders(out);
    return out->n;
}

char *srcfile_write_json(const srcfile_t *f)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "sources");
    for (int i = 0; arr && i < f->n; i++) {
        const srcfile_entry_t *e = &f->items[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", e->name);
        cJSON_AddStringToObject(o, "url", e->url);
        if (e->folder)
            cJSON_AddStringToObject(o, "tag", e->folder);
        if (e->max)
            cJSON_AddNumberToObject(o, "max", e->max);
        if (e->disabled)
            cJSON_AddTrueToObject(o, "disabled");
        cJSON_AddItemToArray(arr, o);
    }
    char *txt = cJSON_Print(root);
    cJSON_Delete(root);
    return txt;
}

/* ------------------------------------------------------------ OPML */

#define OPML_DEPTH 32 /* outlines whose names are kept for the folders inside them */

typedef struct {
    srcfile_t *f;
    int seen_root, is_opml;
    struct {
        char *name;
        int feed;
    } open[OPML_DEPTH];
    int nopen; /* outlines open, innermost last (may be more than OPML_DEPTH) */
} opml_state;

static const char *attr(const char **atts, const char *name)
{
    for (int i = 0; atts[i]; i += 2)
        if (strcasecmp(atts[i], name) == 0)
            return atts[i + 1];
    return NULL;
}

static void XMLCALL opml_start(void *ud, const char *name, const char **atts)
{
    opml_state *s = ud;
    if (!s->seen_root) {
        s->seen_root = 1;
        s->is_opml = strcasecmp(name, "opml") == 0;
    }
    if (!s->is_opml || strcasecmp(name, "outline") != 0)
        return;
    const char *url = attr(atts, "xmlUrl"), *title = attr(atts, "title"), *text = attr(atts, "text");
    char *label = clean_text(title);
    if (!label)
        label = clean_text(text);
    if (url) {
        s->f->total++;
        const char *folder = NULL;
        for (int k = (s->nopen < OPML_DEPTH ? s->nopen : OPML_DEPTH) - 1; k >= 0 && !folder; k--)
            if (!s->open[k].feed && s->open[k].name)
                folder = s->open[k].name;
        srcfile_add(s->f, label, url, folder, 0, 0);
    }
    if (s->nopen < OPML_DEPTH) {
        s->open[s->nopen].name = label;
        s->open[s->nopen].feed = url != NULL;
    } else {
        free(label);
    }
    s->nopen++;
}

static void XMLCALL opml_end(void *ud, const char *name)
{
    opml_state *s = ud;
    if (!s->is_opml || strcasecmp(name, "outline") != 0 || s->nopen == 0)
        return;
    s->nopen--;
    if (s->nopen < OPML_DEPTH) {
        free(s->open[s->nopen].name);
        s->open[s->nopen].name = NULL;
    }
}

int srcfile_read_opml(const char *data, size_t len, srcfile_t *out)
{
    memset(out, 0, sizeof(*out));
    size_t flen;
    char *fixed = data ? xml_prepare(data, len, &flen) : NULL;
    if (!fixed)
        return -1;
    opml_state s;
    memset(&s, 0, sizeof(s));
    s.f = out;
    XML_Parser p = XML_ParserCreate(NULL);
    if (!p) {
        free(fixed);
        return -1;
    }
    XML_SetUserData(p, &s);
    XML_SetElementHandler(p, opml_start, opml_end);
    xml_use_charsets(p);
    XML_Parse(p, fixed, (int)flen, 1); /* feeds read before an error are kept */
    XML_ParserFree(p);
    free(fixed);
    for (int k = 0; k < s.nopen && k < OPML_DEPTH; k++)
        free(s.open[k].name);
    if (!s.is_opml) {
        srcfile_free(out);
        return -1;
    }
    count_folders(out);
    return out->n;
}

static void put_escaped(strbuf *b, const char *v, int in_attr)
{
    for (const unsigned char *p = (const unsigned char *)v; *p; p++) {
        switch (*p) {
        case '&': sb_puts(b, "&amp;"); break;
        case '<': sb_puts(b, "&lt;"); break;
        case '>': sb_puts(b, "&gt;"); break;
        case '"': sb_puts(b, in_attr ? "&quot;" : "\""); break;
        case '\n': sb_puts(b, in_attr ? "&#10;" : "\n"); break;
        case '\t': sb_puts(b, in_attr ? "&#9;" : "\t"); break;
        case '\r': break;
        default:
            if (*p >= 0x20) /* other control characters are not allowed in XML */
                sb_putc(b, (char)*p);
        }
    }
}

static void put_attr(strbuf *b, const char *name, const char *v)
{
    sb_putc(b, ' ');
    sb_puts(b, name);
    sb_puts(b, "=\"");
    put_escaped(b, v, 1);
    sb_putc(b, '"');
}

static void put_feed(strbuf *b, const srcfile_entry_t *e, const char *indent)
{
    sb_puts(b, indent);
    sb_puts(b, "<outline type=\"rss\"");
    put_attr(b, "text", e->name);
    put_attr(b, "title", e->name);
    put_attr(b, "xmlUrl", e->url);
    sb_puts(b, "/>\n");
}

char *srcfile_write_opml(const srcfile_t *f, const char *title, int64_t now)
{
    strbuf b;
    sb_init(&b);
    sb_puts(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<opml version=\"2.0\">\n  <head>\n    <title>");
    put_escaped(&b, title ? title : "", 0);
    sb_puts(&b, "</title>\n");
    if (now) { /* RFC 822, in English whatever the locale */
        static const char days[7][4] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
        static const char months[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                           "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        time_t t = (time_t)now;
        struct tm tmv;
        gmtime_r(&t, &tmv);
        char d[64];
        snprintf(d, sizeof(d), "%s, %02d %s %04d %02d:%02d:%02d GMT", days[tmv.tm_wday % 7], tmv.tm_mday,
                 months[tmv.tm_mon % 12], tmv.tm_year + 1900, tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
        sb_puts(&b, "    <dateCreated>");
        sb_puts(&b, d);
        sb_puts(&b, "</dateCreated>\n");
    }
    sb_puts(&b, "  </head>\n  <body>\n");
    unsigned char *done = calloc((size_t)(f->n ? f->n : 1), 1);
    for (int i = 0; done && i < f->n; i++) {
        if (done[i])
            continue;
        const srcfile_entry_t *e = &f->items[i];
        if (!e->folder) {
            put_feed(&b, e, "    ");
            done[i] = 1;
            continue;
        }
        sb_puts(&b, "    <outline");
        put_attr(&b, "text", e->folder);
        put_attr(&b, "title", e->folder);
        sb_puts(&b, ">\n");
        for (int k = i; k < f->n; k++)
            if (!done[k] && f->items[k].folder && strcmp(f->items[k].folder, e->folder) == 0) {
                put_feed(&b, &f->items[k], "      ");
                done[k] = 1;
            }
        sb_puts(&b, "    </outline>\n");
    }
    free(done);
    sb_puts(&b, "  </body>\n</opml>\n");
    return sb_take(&b);
}
