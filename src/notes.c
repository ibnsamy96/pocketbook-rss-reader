#include "notes.h"

#include "cJSON.h"
#include "store.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static note_t *s_notes;
static int s_n;

static void free_note(note_t *n)
{
    free(n->article_title);
    free(n->source_name);
    free(n->source_url);
    free(n->link);
    free(n->quote);
    free(n->note);
}

void notes_clear(void)
{
    for (int i = 0; i < s_n; i++)
        free_note(&s_notes[i]);
    free(s_notes);
    s_notes = NULL;
    s_n = 0;
}

static const char *js(const cJSON *o, const char *k)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

static double jnum(const cJSON *o, const char *k)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsNumber(v) ? v->valuedouble : 0;
}

static note_t *push(void)
{
    note_t *nn = realloc(s_notes, sizeof(note_t) * (size_t)(s_n + 1));
    if (!nn)
        return NULL;
    s_notes = nn;
    note_t *n = &s_notes[s_n++];
    memset(n, 0, sizeof(*n));
    return n;
}

static char *dup_or_null(const char *s) { return s && *s ? xstrdup(s) : NULL; }

void notes_load(void)
{
    notes_clear();
    cJSON *root = store_json_load("notes.json");
    const cJSON *it;
    cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "notes"))
    {
        const char *id = js(it, "id"), *aid = js(it, "article_id"), *q = js(it, "quote");
        if (!id || strlen(id) != 16 || !aid || strlen(aid) != 16 || !q || !*q)
            continue;
        note_t *n = push();
        if (!n)
            break;
        memcpy(n->id, id, 17);
        memcpy(n->article_id, aid, 17);
        n->article_title = xstrdup(js(it, "article_title") ? js(it, "article_title") : "");
        n->source_name = xstrdup(js(it, "source_name") ? js(it, "source_name") : "");
        n->source_url = xstrdup(js(it, "source_url") ? js(it, "source_url") : "");
        n->link = xstrdup(js(it, "link") ? js(it, "link") : "");
        n->quote = xstrdup(q);
        n->note = dup_or_null(js(it, "note"));
        n->start = (int)jnum(it, "start");
        n->end = (int)jnum(it, "end");
        n->created = (int64_t)jnum(it, "created");
        n->edited = (int64_t)jnum(it, "edited");
    }
    cJSON_Delete(root);
}

int notes_save(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "notes");
    for (int i = 0; i < s_n; i++) {
        const note_t *n = &s_notes[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", n->id);
        cJSON_AddStringToObject(o, "article_id", n->article_id);
        cJSON_AddStringToObject(o, "article_title", n->article_title);
        cJSON_AddStringToObject(o, "source_name", n->source_name);
        cJSON_AddStringToObject(o, "source_url", n->source_url);
        cJSON_AddStringToObject(o, "link", n->link);
        cJSON_AddStringToObject(o, "quote", n->quote);
        if (n->note)
            cJSON_AddStringToObject(o, "note", n->note);
        cJSON_AddNumberToObject(o, "start", n->start);
        cJSON_AddNumberToObject(o, "end", n->end);
        cJSON_AddNumberToObject(o, "created", (double)n->created);
        if (n->edited)
            cJSON_AddNumberToObject(o, "edited", (double)n->edited);
        cJSON_AddItemToArray(arr, o);
    }
    int rc = store_json_save("notes.json", root);
    cJSON_Delete(root);
    return rc;
}

int notes_count(void) { return s_n; }
const note_t *notes_get(int i) { return i >= 0 && i < s_n ? &s_notes[i] : NULL; }

int notes_find(const char *id)
{
    for (int i = 0; id && i < s_n; i++)
        if (!strcmp(s_notes[i].id, id))
            return i;
    return -1;
}

int notes_add(const char *article_id, int start, int end, const char *quote, const char *note)
{
    int ai = store_find_article(article_id);
    if (ai < 0 || !quote || !*quote || end <= start || start < 0)
        return -1;
    const article_t *a = store_article(ai);
    note_t *n = push();
    if (!n)
        return -1;
    static unsigned counter;
    char seed[96];
    snprintf(seed, sizeof(seed), "%s:%d:%d:%ld:%u", article_id, start, end, (long)time(NULL), counter++);
    hash_hex(seed, n->id);
    memcpy(n->article_id, a->id, 17);
    n->article_title = xstrdup(a->title);
    n->source_name = xstrdup(a->source_name);
    n->source_url = xstrdup(a->source_url);
    n->link = xstrdup(a->link);
    n->quote = xstrdup(quote);
    n->note = dup_or_null(note);
    n->start = start;
    n->end = end;
    n->created = (int64_t)time(NULL);
    return s_n - 1;
}

void notes_set_note(int i, const char *note)
{
    if (i < 0 || i >= s_n)
        return;
    free(s_notes[i].note);
    s_notes[i].note = dup_or_null(note);
    s_notes[i].edited = (int64_t)time(NULL);
}

void notes_remove(int i)
{
    if (i < 0 || i >= s_n)
        return;
    free_note(&s_notes[i]);
    memmove(&s_notes[i], &s_notes[i + 1], sizeof(note_t) * (size_t)(s_n - i - 1));
    s_n--;
}

int notes_count_for(const char *article_id, int *with_note)
{
    int n = 0, w = 0;
    for (int i = 0; article_id && i < s_n; i++)
        if (!strcmp(s_notes[i].article_id, article_id)) {
            n++;
            w += s_notes[i].note != NULL;
        }
    if (with_note)
        *with_note = w;
    return n;
}

int notes_article_deleted(const note_t *n) { return !n || store_find_article(n->article_id) < 0; }

/* Byte position of code point cp in s (or its end). */
static const char *at_cp(const char *s, int cp)
{
    for (; *s; s++)
        if (((unsigned char)*s & 0xC0) != 0x80 && cp-- == 0)
            return s;
    return s;
}

static int cps(const char *s, size_t len)
{
    int n = 0;
    for (size_t i = 0; i < len; i++)
        n += ((unsigned char)s[i] & 0xC0) != 0x80;
    return n;
}

int notes_reanchor(const char *article_id, const char *body)
{
    if (!article_id || !body)
        return 0;
    int found = 0;
    for (int i = 0; i < s_n; i++) {
        note_t *n = &s_notes[i];
        if (strcmp(n->article_id, article_id) || !n->quote || !*n->quote)
            continue;
        size_t ql = strlen(n->quote);
        /* Still in place: the quote is the range without its outer spaces. */
        if (n->start >= 0 && n->end > n->start) {
            const char *a = at_cp(body, n->start), *e = at_cp(body, n->end);
            while (a < e && (*a == ' ' || *a == '\n' || *a == '\t'))
                a++;
            if ((size_t)(e - a) >= ql && !strncmp(a, n->quote, ql)) {
                found++;
                continue;
            }
        }
        const char *p = strstr(body, n->quote);
        if (!p)
            continue;
        n->start = cps(body, (size_t)(p - body));
        n->end = n->start + cps(n->quote, ql);
        found++;
    }
    return found;
}
