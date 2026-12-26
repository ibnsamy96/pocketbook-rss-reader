#include "tags.h"

#include "cJSON.h"
#include "search.h"
#include "store.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* Mid-saturation colors that color e-ink (Kaleido) screens show well, and
 * for grayscale screens a tone and pattern each, chosen so no two look alike
 * (three tones x five patterns). */
static const struct {
    const char *key;
    uint32_t rgb;
    uint8_t tone, ink;
    tag_pattern_t pat;
} PALETTE[TAG_COLORS] = {
    {"red", 0xC8382E, 0x44, 0x44, TAGPAT_SOLID},
    {"orange", 0xD9762B, 0xAA, 0x33, TAGPAT_DIAGONAL},
    {"yellow", 0xD8B43A, 0xDD, 0xDD, TAGPAT_SOLID},
    {"green", 0x4E9A45, 0xAA, 0x22, TAGPAT_DOTS},
    {"teal", 0x2A8C8C, 0xAA, 0x33, TAGPAT_HSTRIPES},
    {"blue", 0x3A64B0, 0x55, 0x00, TAGPAT_DIAGONAL},
    {"purple", 0x7A4C9E, 0x55, 0xEE, TAGPAT_DOTS},
    {"pink", 0xC9507E, 0xEE, 0x66, TAGPAT_DIAGONAL},
    {"brown", 0x8A5A33, 0x55, 0x00, TAGPAT_HSTRIPES},
    {"gray", 0x7A7A7A, 0xBB, 0x55, TAGPAT_CROSS},
};

uint32_t tag_color_rgb(tag_color_t c) { return PALETTE[c < TAG_COLORS ? c : TAG_GRAY].rgb; }
const char *tag_color_key(tag_color_t c) { return PALETTE[c < TAG_COLORS ? c : TAG_GRAY].key; }

tag_color_t tag_color_from_key(const char *key)
{
    for (int i = 0; key && i < TAG_COLORS; i++)
        if (!strcmp(PALETTE[i].key, key))
            return (tag_color_t)i;
    return TAG_GRAY;
}

void tag_gray(tag_color_t c, uint8_t *tone, tag_pattern_t *pattern, uint8_t *ink)
{
    if (c >= TAG_COLORS)
        c = TAG_GRAY;
    *tone = PALETTE[c].tone;
    *pattern = PALETTE[c].pat;
    *ink = PALETTE[c].ink;
}

/* ---------------------------------------------------------------- registry */

static tag_t *s_tags;
static int s_ntags, s_next_id = 1;

int tags_count(void) { return s_ntags; }
const tag_t *tags_get(int i) { return i >= 0 && i < s_ntags ? &s_tags[i] : NULL; }

int tags_index(int id)
{
    for (int i = 0; i < s_ntags; i++)
        if (s_tags[i].id == id)
            return i;
    return -1;
}

const tag_t *tags_by_id(int id) { return tags_get(tags_index(id)); }

static int cmp_tags(const void *a, const void *b)
{
    char *x = search_normalize(((const tag_t *)a)->name), *y = search_normalize(((const tag_t *)b)->name);
    int r = x && y ? strcmp(x, y) : 0;
    free(x);
    free(y);
    return r;
}

static void sort_tags(void) { qsort(s_tags, (size_t)s_ntags, sizeof(tag_t), cmp_tags); }

/* The name trimmed and cut to TAG_NAME_MAX characters (malloc'd), or NULL if empty. */
static char *clean_name(const char *name)
{
    char *s = xstrdup(name ? name : "");
    if (!s)
        return NULL;
    char *t = str_trim(s);
    int chars = 0;
    char *p = t;
    for (; *p; p++) {
        if (((unsigned char)*p & 0xC0) != 0x80 && chars++ == TAG_NAME_MAX)
            break;
        if (*p == '\n' || *p == '\r' || *p == '\t')
            *p = ' ';
    }
    *p = 0;
    if (!*t) {
        free(s);
        return NULL;
    }
    char *r = xstrdup(t);
    free(s);
    return r;
}

/* Index of a tag with the same name (case and Arabic letter forms ignored), other than skip_id. */
static int find_name(const char *name, int skip_id)
{
    char *n = search_normalize(name);
    int found = -1;
    for (int i = 0; n && i < s_ntags && found < 0; i++) {
        if (s_tags[i].id == skip_id)
            continue;
        char *m = search_normalize(s_tags[i].name);
        if (m && !strcmp(m, n))
            found = i;
        free(m);
    }
    free(n);
    return found;
}

static int push(int id, char *name, tag_color_t color)
{
    tag_t *n = realloc(s_tags, sizeof(tag_t) * (size_t)(s_ntags + 1));
    if (!n)
        return -1;
    s_tags = n;
    s_tags[s_ntags++] = (tag_t){id, name, color};
    if (id >= s_next_id)
        s_next_id = id + 1;
    return 0;
}

int tags_find(const char *name)
{
    char *n = clean_name(name);
    int i = n ? find_name(n, 0) : -1;
    free(n);
    return i >= 0 ? s_tags[i].id : 0;
}

tag_result_t tags_add(const char *name, tag_color_t color, int *id)
{
    char *n = clean_name(name);
    if (!n)
        return TAG_EMPTY;
    if (find_name(n, 0) >= 0) {
        free(n);
        return TAG_DUPLICATE;
    }
    if (s_ntags >= TAGS_MAX) {
        free(n);
        return TAG_TOO_MANY;
    }
    int new_id = s_next_id;
    if (push(new_id, n, color < TAG_COLORS ? color : TAG_GRAY)) {
        free(n);
        return TAG_TOO_MANY;
    }
    sort_tags();
    if (id)
        *id = new_id;
    return TAG_OK;
}

tag_result_t tags_rename(int id, const char *name)
{
    int i = tags_index(id);
    if (i < 0)
        return TAG_NOT_FOUND;
    char *n = clean_name(name);
    if (!n)
        return TAG_EMPTY;
    if (find_name(n, id) >= 0) {
        free(n);
        return TAG_DUPLICATE;
    }
    free(s_tags[i].name);
    s_tags[i].name = n;
    sort_tags();
    return TAG_OK;
}

tag_result_t tags_set_color(int id, tag_color_t color)
{
    int i = tags_index(id);
    if (i < 0)
        return TAG_NOT_FOUND;
    s_tags[i].color = color < TAG_COLORS ? color : TAG_GRAY;
    return TAG_OK;
}

tag_result_t tags_delete(int id)
{
    int i = tags_index(id);
    if (i < 0)
        return TAG_NOT_FOUND;
    free(s_tags[i].name);
    memmove(&s_tags[i], &s_tags[i + 1], sizeof(tag_t) * (size_t)(s_ntags - i - 1));
    s_ntags--;
    store_untag_all(id);
    return TAG_OK;
}

void tags_clear(void)
{
    for (int i = 0; i < s_ntags; i++)
        free(s_tags[i].name);
    free(s_tags);
    s_tags = NULL;
    s_ntags = 0;
    s_next_id = 1;
}

void tags_load(void)
{
    tags_clear();
    cJSON *root = store_json_load("tags.json");
    if (!root)
        return;
    const cJSON *next = cJSON_GetObjectItemCaseSensitive(root, "next");
    const cJSON *it;
    cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "tags"))
    {
        const cJSON *jid = cJSON_GetObjectItemCaseSensitive(it, "id");
        const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(it, "name"));
        const char *color = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(it, "color"));
        if (!cJSON_IsNumber(jid) || jid->valuedouble < 1 || jid->valuedouble > 1e6 || s_ntags >= TAGS_MAX)
            continue;
        int id = (int)jid->valuedouble;
        char *n = clean_name(name);
        if (!n || tags_index(id) >= 0 || find_name(n, 0) >= 0) {
            free(n);
            continue;
        }
        if (push(id, n, tag_color_from_key(color)))
            free(n);
    }
    if (cJSON_IsNumber(next) && next->valuedouble > s_next_id && next->valuedouble < 1e6)
        s_next_id = (int)next->valuedouble;
    cJSON_Delete(root);
    sort_tags();
}

int tags_save(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "next", s_next_id);
    cJSON *arr = cJSON_AddArrayToObject(root, "tags");
    for (int i = 0; i < s_ntags; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "id", s_tags[i].id);
        cJSON_AddStringToObject(o, "name", s_tags[i].name);
        cJSON_AddStringToObject(o, "color", tag_color_key(s_tags[i].color));
        cJSON_AddItemToArray(arr, o);
    }
    int rc = store_json_save("tags.json", root);
    cJSON_Delete(root);
    return rc;
}
