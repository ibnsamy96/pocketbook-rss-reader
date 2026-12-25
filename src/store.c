#include "store.h"

#include "notes.h"
#include "prefs.h"
#include "stats.h"
#include "tags.h"
#include "search.h"

#include "cJSON.h"
#include "util.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static char data_dir[768];

static lang_t s_lang = LANG_EN;
static sync_file_t *s_files;
static int s_nfiles;
static char *s_legacy_import; /* import_url of older versions, for migration */
static char *s_font_family, *s_font_regular, *s_font_bold;
static int s_pdf_template, s_pdf_theme, s_pdf_font_set;
static char *s_pdf_family, *s_pdf_regular, *s_pdf_bold;
static char **s_ignored;
static int s_nignored;

static source_t *s_sources;
static int s_nsources;

static article_t *s_articles;
static int s_narticles, s_capart;

/* Deleted articles ("tombstones"): kept 90 days, or until the source goes. */
#define TOMBSTONE_DAYS 90
typedef struct {
    char id[17];
    char *source_url;
    int64_t when;
} tomb_t;
static tomb_t *s_tombs;
static int s_ntombs;

/* ------------------------------------------------------------ helpers */

void store_path(char *buf, size_t n, const char *rel)
{
    snprintf(buf, n, "%s/%s", data_dir, rel);
}

void store_image_path(char *buf, size_t n, const char *id, const char *suffix)
{
    snprintf(buf, n, "%s/images/%s%s", data_dir, id, suffix ? suffix : "");
}

/* Extensions for bodies and pictures: hidden from the Library, or shown. */
static int s_library_visible;
#define BODY_EXT_HIDDEN ".rsa"
#define BODY_EXT_SHOWN ".txt"
#define PIC_EXT_HIDDEN ".rsp"
#define PIC_EXT_SHOWN ".jpg"

static const char *body_ext(void) { return s_library_visible ? BODY_EXT_SHOWN : BODY_EXT_HIDDEN; }
static const char *pic_ext(void) { return s_library_visible ? PIC_EXT_SHOWN : PIC_EXT_HIDDEN; }

void store_picture_path(char *buf, size_t n, const char *id, int k)
{
    if (k < 0)
        snprintf(buf, n, "%s/images/%s%s", data_dir, id, pic_ext());
    else
        snprintf(buf, n, "%s/images/%s_%d%s", data_dir, id, k, pic_ext());
}

static void body_path(char *buf, size_t n, const char *id)
{
    snprintf(buf, n, "%s/articles/%s%s", data_dir, id, body_ext());
}

static int ends_with(const char *s, const char *suffix)
{
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && strcmp(s + a - b, suffix) == 0;
}

/* Renames files in sub ending in from to end in to. */
static int rename_ext(const char *sub, const char *from, const char *to)
{
    char dir[1024];
    store_path(dir, sizeof(dir), sub);
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    int n = 0;
    struct dirent *e;
    char a[1400], b[1400];
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || !ends_with(e->d_name, from))
            continue;
        size_t base = strlen(e->d_name) - strlen(from);
        snprintf(a, sizeof(a), "%s/%s", dir, e->d_name);
        snprintf(b, sizeof(b), "%s/%.*s%s", dir, (int)base, e->d_name, to);
        if (rename(a, b) == 0)
            n++;
    }
    closedir(d);
    return n;
}

int store_apply_library_visibility(void)
{
    int n;
    if (s_library_visible)
        n = rename_ext("articles", BODY_EXT_HIDDEN, BODY_EXT_SHOWN) +
            rename_ext("images", PIC_EXT_HIDDEN, PIC_EXT_SHOWN);
    else
        n = rename_ext("articles", BODY_EXT_SHOWN, BODY_EXT_HIDDEN) +
            rename_ext("images", PIC_EXT_SHOWN, PIC_EXT_HIDDEN);
    if (n)
        sync();
    return n;
}

int store_library_visible(void) { return s_library_visible; }

void store_set_library_visible(int visible)
{
    s_library_visible = visible ? 1 : 0;
    store_apply_library_visibility();
}

static char s_last_version[32];
static int s_settings_existed;

int store_settings_existed(void) { return s_settings_existed; }

const char *store_last_version(void) { return s_last_version; }
void store_set_last_version(const char *v) { snprintf(s_last_version, sizeof(s_last_version), "%s", v ? v : ""); }

static const char *jstr(const cJSON *obj, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsString(v) && v->valuestring ? v->valuestring : NULL;
}

static int64_t jint(const cJSON *obj, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsNumber(v) ? (int64_t)v->valuedouble : 0;
}

static int save_json(const char *rel, cJSON *root)
{
    char *txt = cJSON_PrintUnformatted(root);
    if (!txt)
        return -1;
    char path[1024];
    store_path(path, sizeof(path), rel);
    int rc = file_write_safe(path, txt, strlen(txt));
    free(txt);
    return rc;
}

/* Set when a data file exists but neither it nor its backup can be read:
 * the app then doesn't delete anything automatically this session, because
 * what it knows about the articles and sources may be incomplete. */
static int s_data_damaged;

int store_data_damaged(void) { return s_data_damaged; }

static cJSON *parse_file(const char *path, int *existed)
{
    size_t len;
    char *txt = file_read(path, &len);
    *existed = txt != NULL;
    if (!txt)
        return NULL;
    cJSON *root = len ? cJSON_ParseWithLength(txt, len) : NULL;
    free(txt);
    return root;
}

/* Loads a JSON data file, or its .bak when it is missing or damaged (power
 * lost while saving). A damaged file without a usable backup is kept as
 * <file>.broken, so the next save doesn't overwrite what is left of it. */
static cJSON *load_json(const char *rel)
{
    char path[1024], bak[1100];
    store_path(path, sizeof(path), rel);
    snprintf(bak, sizeof(bak), "%s.bak", path);
    int existed, bak_existed;
    cJSON *root = parse_file(path, &existed);
    if (root)
        return root;
    root = parse_file(bak, &bak_existed);
    if (root) {
        if (existed)
            fprintf(stderr, "store: %s was damaged, using its backup\n", rel);
        return root;
    }
    if (existed || bak_existed) {
        char broken[1100];
        snprintf(broken, sizeof(broken), "%s.broken", path);
        if (existed)
            rename(path, broken);
        fprintf(stderr, "store: %s can't be read (kept as %s.broken); nothing is deleted automatically\n", rel,
                rel);
        s_data_damaged = 1;
    }
    return NULL;
}

struct cJSON *store_json_load(const char *rel) { return load_json(rel); }
int store_json_save(const char *rel, struct cJSON *root) { return save_json(rel, root); }

/* Host part of a URL, used as a fallback source name. */
static char *url_host(const char *url)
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

/* ------------------------------------------------------------ settings */

static int is_ignored(const char *url)
{
    char *n = url_normalize(url);
    int found = 0;
    for (int i = 0; n && i < s_nignored && !found; i++)
        found = strcmp(s_ignored[i], n) == 0;
    free(n);
    return found;
}

static void add_ignored(const char *url)
{
    if (is_ignored(url))
        return;
    char **ni = realloc(s_ignored, sizeof(char *) * (s_nignored + 1));
    if (!ni)
        return;
    s_ignored = ni;
    s_ignored[s_nignored++] = url_normalize(url);
}

static void clear_ignored(void)
{
    for (int i = 0; i < s_nignored; i++)
        free(s_ignored[i]);
    free(s_ignored);
    s_ignored = NULL;
    s_nignored = 0;
}

/* ------------------------------------------------------------ filters */

static int s_filter_read;
static int s_filter_star; /* FILTER_STAR_* */
typedef struct {
    char id[17];
    char *src;
} seen_t;
static seen_t *s_seen;
static int s_nseen;

/* Word lists: suggested (KW_SUGGEST) and excluded (KW_EXCLUDE). */
static char **s_words[KW_KINDS];
static int s_nwords[KW_KINDS];
static suggest_mode_t s_suggest = SUGGEST_HIGHLIGHT;

static char **s_filter_src;
static int s_nfilter_src;
static int s_filter_tags[TAGS_MAX], s_nfilter_tags, s_filter_untagged;

static void filter_clear_sources(void)
{
    for (int i = 0; i < s_nfilter_src; i++)
        free(s_filter_src[i]);
    free(s_filter_src);
    s_filter_src = NULL;
    s_nfilter_src = 0;
}

int store_filter_read(void) { return s_filter_read; }
int store_filter_source_count(void) { return s_nfilter_src; }
const char *store_filter_source(int i) { return i >= 0 && i < s_nfilter_src ? s_filter_src[i] : NULL; }
int store_filter_active(void)
{
    return s_filter_read != FILTER_READ_ALL || s_filter_star != FILTER_STAR_ALL || s_nfilter_src > 0 ||
           s_nfilter_tags > 0 || s_filter_untagged;
}
int store_filter_tag_count(void) { return s_nfilter_tags; }
int store_filter_tag(int i) { return i >= 0 && i < s_nfilter_tags ? s_filter_tags[i] : 0; }
int store_filter_untagged(void) { return s_filter_untagged; }
int store_filter_has_tag(int id)
{
    for (int i = 0; i < s_nfilter_tags; i++)
        if (s_filter_tags[i] == id)
            return 1;
    return 0;
}
void store_set_filter_tags(const int *ids, int n, int untagged)
{
    s_nfilter_tags = 0;
    for (int i = 0; ids && i < n && s_nfilter_tags < TAGS_MAX; i++)
        if (ids[i] > 0 && tags_index(ids[i]) >= 0 && !store_filter_has_tag(ids[i]))
            s_filter_tags[s_nfilter_tags++] = ids[i];
    s_filter_untagged = untagged ? 1 : 0;
}
int store_filter_star(void) { return s_filter_star; }
void store_set_filter_star(int star)
{
    s_filter_star = star >= FILTER_STAR_ALL && star <= FILTER_STAR_NOT ? star : FILTER_STAR_ALL;
}

int store_filter_has_source(const char *url)
{
    for (int i = 0; url && i < s_nfilter_src; i++)
        if (strcmp(s_filter_src[i], url) == 0)
            return 1;
    return 0;
}

void store_set_filter(int read, const char *const *urls, int n)
{
    s_filter_read = read >= FILTER_READ_ALL && read <= FILTER_READ_READ ? read : FILTER_READ_ALL;
    char **copy = n > 0 ? calloc((size_t)n, sizeof(char *)) : NULL;
    int k = 0;
    for (int i = 0; copy && i < n; i++) {
        if (!urls[i] || !*urls[i])
            continue;
        int dup = 0;
        for (int j = 0; j < k && !dup; j++)
            dup = strcmp(copy[j], urls[i]) == 0;
        if (!dup)
            copy[k++] = xstrdup(urls[i]);
    }
    filter_clear_sources();
    s_filter_src = copy;
    s_nfilter_src = k;
    if (!k) {
        free(copy);
        s_filter_src = NULL;
    }
}

static int find_source(const char *url);
static int set_tag(int i, int tag, int on, int automatic);
static int save_tombs(void);

int store_filter_prune(void)
{
    int changed = 0, j = 0;
    for (int i = 0; i < s_nfilter_src; i++) {
        const char *u = s_filter_src[i];
        int used = find_source(u) >= 0;
        for (int k = 0; !used && k < s_narticles; k++)
            used = strcmp(s_articles[k].source_url, u) == 0;
        if (used) {
            s_filter_src[j++] = s_filter_src[i];
        } else {
            free(s_filter_src[i]);
            changed = 1;
        }
    }
    s_nfilter_src = j;
    j = 0;
    for (int i = 0; i < s_nfilter_tags; i++) {
        if (tags_index(s_filter_tags[i]) >= 0)
            s_filter_tags[j++] = s_filter_tags[i];
        else
            changed = 1;
    }
    s_nfilter_tags = j;
    return changed;
}

int store_article_matches(int i)
{
    if (i < 0 || i >= s_narticles)
        return 0;
    const article_t *a = &s_articles[i];
    if (s_filter_read == FILTER_READ_UNREAD && a->read)
        return 0;
    if (s_filter_read == FILTER_READ_READ && !a->read)
        return 0;
    if (s_filter_star == FILTER_STAR_ONLY && !a->starred)
        return 0;
    if (s_filter_star == FILTER_STAR_NOT && a->starred)
        return 0;
    if (s_nfilter_tags > 0 || s_filter_untagged) {
        int ok = s_filter_untagged && a->ntags == 0;
        for (int k = 0; !ok && k < a->ntags; k++)
            ok = store_filter_has_tag(a->tags[k]);
        if (!ok)
            return 0;
    }
    return s_nfilter_src == 0 || store_filter_has_source(a->source_url);
}

int store_seen(const char *id)
{
    for (int i = 0; id && i < s_nseen; i++)
        if (!strcmp(s_seen[i].id, id))
            return 1;
    return 0;
}

void store_seen_mark(const char *id, const char *source_url)
{
    if (!id || !*id || store_seen(id))
        return;
    seen_t *n = realloc(s_seen, sizeof(seen_t) * (size_t)(s_nseen + 1));
    if (!n)
        return;
    s_seen = n;
    snprintf(s_seen[s_nseen].id, sizeof(s_seen[s_nseen].id), "%s", id);
    s_seen[s_nseen].src = xstrdup(source_url ? source_url : "");
    s_nseen++;
}

void store_seen_prune_source(const char *source_url, const char (*ids)[17], int n)
{
    if (!source_url)
        return;
    int j = 0;
    for (int i = 0; i < s_nseen; i++) {
        int keep = strcmp(s_seen[i].src, source_url) != 0;
        for (int k = 0; k < n && !keep; k++)
            keep = !strcmp(ids[k], s_seen[i].id);
        if (keep)
            s_seen[j++] = s_seen[i];
        else
            free(s_seen[i].src);
    }
    s_nseen = j;
}

int store_seen_count(void) { return s_nseen; }

int store_save_seen(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "seen");
    for (int i = 0; i < s_nseen; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", s_seen[i].id);
        cJSON_AddStringToObject(o, "src", s_seen[i].src);
        cJSON_AddItemToArray(arr, o);
    }
    int rc = save_json("seen.json", root);
    cJSON_Delete(root);
    return rc;
}

static void load_seen(void)
{
    cJSON *root = load_json("seen.json");
    if (!root)
        return;
    const cJSON *it;
    cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "seen"))
    {
        const char *id = jstr(it, "id");
        if (id && strlen(id) == 16)
            store_seen_mark(id, jstr(it, "src"));
    }
    cJSON_Delete(root);
}

static void clear_seen(void)
{
    for (int i = 0; i < s_nseen; i++)
        free(s_seen[i].src);
    free(s_seen);
    s_seen = NULL;
    s_nseen = 0;
}

int store_words_count(kw_kind_t k) { return k < KW_KINDS ? s_nwords[k] : 0; }
const char *store_word(kw_kind_t k, int i) { return k < KW_KINDS && i >= 0 && i < s_nwords[k] ? s_words[k][i] : NULL; }

int store_add_word(kw_kind_t k, const char *word)
{
    if (k >= KW_KINDS || !word || s_nwords[k] >= STORE_MAX_KEYWORDS)
        return 0;
    char *w = str_trim(xstrdup(word));
    if (!w || !*w) {
        free(w);
        return 0;
    }
    utf8_truncate(w, 60);
    char *n = search_normalize(w);
    for (int i = 0; i < s_nwords[k] && n; i++) {
        char *m = search_normalize(s_words[k][i]);
        int same = m && strcmp(m, n) == 0;
        free(m);
        if (same) {
            free(n);
            free(w);
            return 0;
        }
    }
    free(n);
    char **nk = realloc(s_words[k], sizeof(char *) * (size_t)(s_nwords[k] + 1));
    if (!nk) {
        free(w);
        return 0;
    }
    s_words[k] = nk;
    s_words[k][s_nwords[k]++] = w;
    return 1;
}

void store_remove_word(kw_kind_t k, int i)
{
    if (k >= KW_KINDS || i < 0 || i >= s_nwords[k])
        return;
    free(s_words[k][i]);
    memmove(&s_words[k][i], &s_words[k][i + 1], sizeof(char *) * (size_t)(s_nwords[k] - i - 1));
    s_nwords[k]--;
}

int store_keyword_count(void) { return store_words_count(KW_SUGGEST); }
const char *store_keyword(int i) { return store_word(KW_SUGGEST, i); }
int store_add_keyword(const char *word) { return store_add_word(KW_SUGGEST, word); }
void store_remove_keyword(int i) { store_remove_word(KW_SUGGEST, i); }

static void clear_keywords(void)
{
    for (int k = 0; k < KW_KINDS; k++) {
        while (s_nwords[k])
            store_remove_word((kw_kind_t)k, s_nwords[k] - 1);
        free(s_words[k]);
        s_words[k] = NULL;
    }
    s_suggest = SUGGEST_HIGHLIGHT;
}

suggest_mode_t store_suggest_mode(void) { return s_suggest; }
void store_set_suggest_mode(suggest_mode_t m) { s_suggest = m == SUGGEST_TICK ? SUGGEST_TICK : SUGGEST_HIGHLIGHT; }

static int title_matches(kw_kind_t k, const char *title)
{
    if (!title || !*title || !s_nwords[k])
        return 0;
    char *t = search_normalize(title);
    int hit = 0;
    for (int i = 0; t && i < s_nwords[k] && !hit; i++) {
        char *w = search_normalize(s_words[k][i]);
        hit = w && *w && strstr(t, w) != NULL;
        free(w);
    }
    free(t);
    return hit;
}

int store_title_suggested(const char *title) { return title_matches(KW_SUGGEST, title); }
int store_title_excluded(const char *title) { return title_matches(KW_EXCLUDE, title); }

static void load_settings(void)
{
    cJSON *root = load_json("settings.json");
    s_settings_existed = root != NULL;
    prefs_defaults();
    if (!root)
        return;
    s_lang = i18n_from_code(jstr(root, "lang"));
    s_library_visible = jint(root, "library_visible") ? 1 : 0;
    store_set_last_version(jstr(root, "last_version"));
    const cJSON *f;
    cJSON_ArrayForEach(f, cJSON_GetObjectItemCaseSensitive(root, "sync_files"))
    {
        const char *u = jstr(f, "url");
        if (u && store_add_sync_file(u) == 0) {
            s_files[s_nfiles - 1].last_sync = jint(f, "last_sync");
            s_files[s_nfiles - 1].count = (int)jint(f, "count");
        }
    }
    /* Older versions had one sources file, synced on every refresh. */
    const char *u = jstr(root, "import_url");
    if (u && *u) {
        store_add_sync_file(u);
        s_legacy_import = xstrdup(u);
    }
    const cJSON *font = cJSON_GetObjectItemCaseSensitive(root, "font");
    if (cJSON_IsObject(font))
        store_set_font(jstr(font, "family"), jstr(font, "regular"), jstr(font, "bold"));
    const cJSON *pdf = cJSON_GetObjectItemCaseSensitive(root, "pdf");
    if (cJSON_IsObject(pdf)) {
        store_set_pdf_style((int)jint(pdf, "template"), (int)jint(pdf, "theme"));
        const cJSON *pf = cJSON_GetObjectItemCaseSensitive(pdf, "font");
        if (cJSON_IsObject(pf))
            store_set_pdf_font(jstr(pf, "family"), jstr(pf, "regular"), jstr(pf, "bold"));
    }
    const cJSON *flt = cJSON_GetObjectItemCaseSensitive(root, "filter");
    if (cJSON_IsObject(flt)) {
        const char *urls[256];
        int n = 0;
        const cJSON *fu;
        cJSON_ArrayForEach(fu, cJSON_GetObjectItemCaseSensitive(flt, "sources"))
        {
            if (cJSON_IsString(fu) && n < 256)
                urls[n++] = fu->valuestring;
        }
        store_set_filter((int)jint(flt, "read"), urls, n);
        store_set_filter_star((int)jint(flt, "star"));
        int tg[TAGS_MAX], nt = 0;
        cJSON_ArrayForEach(fu, cJSON_GetObjectItemCaseSensitive(flt, "tags"))
        {
            if (cJSON_IsNumber(fu) && nt < TAGS_MAX)
                tg[nt++] = (int)fu->valuedouble;
        }
        store_set_filter_tags(tg, nt, cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(flt, "untagged")));
    }
    const cJSON *kw;
    cJSON_ArrayForEach(kw, cJSON_GetObjectItemCaseSensitive(root, "keywords"))
    {
        if (cJSON_IsString(kw))
            store_add_word(KW_SUGGEST, kw->valuestring);
    }
    cJSON_ArrayForEach(kw, cJSON_GetObjectItemCaseSensitive(root, "excluded"))
    {
        if (cJSON_IsString(kw))
            store_add_word(KW_EXCLUDE, kw->valuestring);
    }
    prefs_load(root);
    const char *sm = jstr(root, "suggest");
    store_set_suggest_mode(sm && !strcmp(sm, "tick") ? SUGGEST_TICK : SUGGEST_HIGHLIGHT);
    const cJSON *ign = cJSON_GetObjectItemCaseSensitive(root, "ignored");
    const cJSON *it;
    cJSON_ArrayForEach(it, ign)
    {
        if (cJSON_IsString(it))
            add_ignored(it->valuestring);
    }
    cJSON_Delete(root);
}

int store_save_settings(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "lang", i18n_code(s_lang));
    cJSON_AddNumberToObject(root, "library_visible", s_library_visible);
    if (s_last_version[0])
        cJSON_AddStringToObject(root, "last_version", s_last_version);
    cJSON *files = cJSON_AddArrayToObject(root, "sync_files");
    for (int i = 0; i < s_nfiles; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "url", s_files[i].url);
        cJSON_AddNumberToObject(o, "last_sync", (double)s_files[i].last_sync);
        cJSON_AddNumberToObject(o, "count", s_files[i].count);
        cJSON_AddItemToArray(files, o);
    }
    if (s_font_regular) {
        cJSON *font = cJSON_AddObjectToObject(root, "font");
        cJSON_AddStringToObject(font, "family", s_font_family ? s_font_family : "");
        cJSON_AddStringToObject(font, "regular", s_font_regular);
        if (s_font_bold)
            cJSON_AddStringToObject(font, "bold", s_font_bold);
    }
    cJSON *pdf = cJSON_AddObjectToObject(root, "pdf");
    cJSON_AddNumberToObject(pdf, "template", s_pdf_template);
    cJSON_AddNumberToObject(pdf, "theme", s_pdf_theme);
    if (s_pdf_font_set) {
        cJSON *pf = cJSON_AddObjectToObject(pdf, "font");
        cJSON_AddStringToObject(pf, "family", s_pdf_family ? s_pdf_family : "");
        cJSON_AddStringToObject(pf, "regular", s_pdf_regular ? s_pdf_regular : "");
        if (s_pdf_bold)
            cJSON_AddStringToObject(pf, "bold", s_pdf_bold);
    }
    if (store_filter_active()) {
        cJSON *flt = cJSON_AddObjectToObject(root, "filter");
        cJSON_AddNumberToObject(flt, "read", s_filter_read);
        if (s_filter_star)
            cJSON_AddNumberToObject(flt, "star", s_filter_star);
        cJSON *fs = cJSON_AddArrayToObject(flt, "sources");
        for (int i = 0; i < s_nfilter_src; i++)
            cJSON_AddItemToArray(fs, cJSON_CreateString(s_filter_src[i]));
        if (s_nfilter_tags) {
            cJSON *ft = cJSON_AddArrayToObject(flt, "tags");
            for (int i = 0; i < s_nfilter_tags; i++)
                cJSON_AddItemToArray(ft, cJSON_CreateNumber(s_filter_tags[i]));
        }
        if (s_filter_untagged)
            cJSON_AddTrueToObject(flt, "untagged");
    }
    cJSON *kws = cJSON_AddArrayToObject(root, "keywords");
    for (int i = 0; i < s_nwords[KW_SUGGEST]; i++)
        cJSON_AddItemToArray(kws, cJSON_CreateString(s_words[KW_SUGGEST][i]));
    cJSON *exc = cJSON_AddArrayToObject(root, "excluded");
    for (int i = 0; i < s_nwords[KW_EXCLUDE]; i++)
        cJSON_AddItemToArray(exc, cJSON_CreateString(s_words[KW_EXCLUDE][i]));
    prefs_save(root);
    cJSON_AddStringToObject(root, "suggest", s_suggest == SUGGEST_TICK ? "tick" : "highlight");
    cJSON *ign = cJSON_AddArrayToObject(root, "ignored");
    for (int i = 0; i < s_nignored; i++)
        cJSON_AddItemToArray(ign, cJSON_CreateString(s_ignored[i]));
    int rc = save_json("settings.json", root);
    cJSON_Delete(root);
    return rc;
}

lang_t store_lang(void) { return s_lang; }
void store_set_lang(lang_t lang) { s_lang = lang; }
/* ------------------------------------------------------------ sources files */

int store_sync_file_count(void) { return s_nfiles; }
const sync_file_t *store_sync_file(int i) { return (i >= 0 && i < s_nfiles) ? &s_files[i] : NULL; }

int store_find_sync_file(const char *url)
{
    if (!url)
        return -1;
    char *n = url_normalize(url);
    int found = -1;
    for (int i = 0; i < s_nfiles && found < 0; i++) {
        char *m = url_normalize(s_files[i].url);
        if ((m && n) ? strcmp(m, n) == 0 : strcmp(s_files[i].url, url) == 0)
            found = i;
        free(m);
    }
    free(n);
    return found;
}

int store_add_sync_file(const char *url)
{
    char *u = xstrdup(url ? url : "");
    str_trim(u);
    if (!import_url_is_valid(u)) {
        free(u);
        return -1;
    }
    if (store_find_sync_file(u) >= 0) {
        free(u);
        return 1;
    }
    sync_file_t *nf = realloc(s_files, sizeof(sync_file_t) * (size_t)(s_nfiles + 1));
    if (!nf) {
        free(u);
        return -1;
    }
    s_files = nf;
    s_files[s_nfiles++] = (sync_file_t){u, 0, 0};
    return 0;
}

static int same_file(const char *a, const char *b)
{
    if (!a || !b)
        return 0;
    char *x = url_normalize(a), *y = url_normalize(b);
    int same = (x && y) ? strcmp(x, y) == 0 : strcmp(a, b) == 0;
    free(x);
    free(y);
    return same;
}

void store_remove_sync_file(int i)
{
    if (i < 0 || i >= s_nfiles)
        return;
    for (int k = 0; k < s_nsources; k++)
        if (same_file(s_sources[k].sync_url, s_files[i].url)) {
            free(s_sources[k].sync_url);
            s_sources[k].sync_url = NULL;
        }
    free(s_files[i].url);
    memmove(&s_files[i], &s_files[i + 1], sizeof(sync_file_t) * (size_t)(s_nfiles - i - 1));
    s_nfiles--;
}

/* ------------------------------------------------------------ sources */

int store_source_count(void) { return s_nsources; }
const source_t *store_source(int i) { return (i >= 0 && i < s_nsources) ? &s_sources[i] : NULL; }

void store_set_source_disabled(int i, int disabled)
{
    if (i >= 0 && i < s_nsources)
        s_sources[i].disabled = disabled ? 1 : 0;
}

int store_enabled_source_count(void)
{
    int n = 0;
    for (int i = 0; i < s_nsources; i++)
        n += !s_sources[i].disabled;
    return n;
}

static int find_source(const char *url);

int store_source_url_disabled(const char *url)
{
    int i = url ? find_source(url) : -1;
    return i >= 0 && s_sources[i].disabled;
}

static int find_source(const char *url)
{
    char *n = url_normalize(url);
    int found = -1;
    for (int i = 0; n && i < s_nsources && found < 0; i++) {
        char *m = url_normalize(s_sources[i].url);
        if (m && strcmp(m, n) == 0)
            found = i;
        free(m);
    }
    free(n);
    return found;
}

src_result store_add_source(const char *name, const char *url, const char *sync_url)
{
    char *u = xstrdup(url ? url : "");
    char *nm = xstrdup(name ? name : "");
    if (!u || !nm) {
        free(u);
        free(nm);
        return SRC_INVALID;
    }
    str_trim(u);
    str_trim(nm);
    if (!url_is_valid(u)) {
        free(u);
        free(nm);
        return SRC_INVALID;
    }
    if (find_source(u) >= 0) {
        free(u);
        free(nm);
        return SRC_DUPLICATE;
    }
    if (!*nm) {
        free(nm);
        nm = url_host(u);
    }
    utf8_truncate(nm, 120);
    source_t *ns = realloc(s_sources, sizeof(source_t) * (s_nsources + 1));
    if (!ns) {
        free(u);
        free(nm);
        return SRC_INVALID;
    }
    s_sources = ns;
    s_sources[s_nsources].name = nm;
    s_sources[s_nsources].url = u;
    s_sources[s_nsources].sync_url = sync_url ? xstrdup(sync_url) : NULL;
    s_sources[s_nsources].disabled = 0;
    s_sources[s_nsources].tag = 0;
    s_sources[s_nsources].max_articles = 0;
    s_nsources++;
    return SRC_ADDED;
}

static void free_article(article_t *a);

static void remove_articles_of(const char *source_url)
{
    int j = 0;
    char path[1024];
    for (int i = 0; i < s_narticles; i++) {
        if (strcmp(s_articles[i].source_url, source_url) == 0) {
            body_path(path, sizeof(path), s_articles[i].id);
            unlink(path);
            free_article(&s_articles[i]);
        } else {
            s_articles[j++] = s_articles[i];
        }
    }
    s_narticles = j;
}

static void remove_source_at(int i)
{
    remove_articles_of(s_sources[i].url);
    free(s_sources[i].name);
    free(s_sources[i].url);
    free(s_sources[i].sync_url);
    memmove(&s_sources[i], &s_sources[i + 1], sizeof(source_t) * (s_nsources - i - 1));
    s_nsources--;
}

src_result store_update_source(int i, const char *name, const char *url)
{
    if (i < 0 || i >= s_nsources)
        return SRC_INVALID;
    char *u = xstrdup(url ? url : "");
    char *nm = xstrdup(name ? name : "");
    if (!u || !nm) {
        free(u);
        free(nm);
        return SRC_INVALID;
    }
    str_trim(u);
    str_trim(nm);
    if (!url_is_valid(u)) {
        free(u);
        free(nm);
        return SRC_INVALID;
    }
    int other = find_source(u);
    if (other >= 0 && other != i) {
        free(u);
        free(nm);
        return SRC_DUPLICATE;
    }
    if (!*nm) {
        free(nm);
        nm = url_host(u);
    }
    utf8_truncate(nm, 120);
    source_t *s = &s_sources[i];
    if (strcmp(s->url, u) != 0) {
        char *a = url_normalize(s->url), *b = url_normalize(u);
        int same = a && b && strcmp(a, b) == 0;
        free(a);
        free(b);
        if (!same) {
            if (s->sync_url)
                add_ignored(s->url);
            remove_articles_of(s->url);
        } else {
            /* Same feed written differently: keep the articles with it. */
            for (int k = 0; k < s_narticles; k++)
                if (strcmp(s_articles[k].source_url, s->url) == 0) {
                    free(s_articles[k].source_url);
                    s_articles[k].source_url = xstrdup(u);
                }
        }
    }
    for (int k = 0; k < s_narticles; k++)
        if (strcmp(s_articles[k].source_url, u) == 0 && strcmp(s_articles[k].source_name, nm) != 0) {
            free(s_articles[k].source_name);
            s_articles[k].source_name = xstrdup(nm);
        }
    free(s->name);
    free(s->url);
    s->name = nm;
    s->url = u;
    free(s->sync_url);
    s->sync_url = NULL;
    return SRC_ADDED;
}

int store_source_articles(const char *url, int64_t *newest)
{
    int n = 0;
    int64_t best = 0;
    for (int k = 0; k < s_narticles; k++) {
        if (strcmp(s_articles[k].source_url, url) != 0)
            continue;
        n++;
        int64_t t = s_articles[k].date ? s_articles[k].date : s_articles[k].fetched;
        if (t > best)
            best = t;
    }
    if (newest)
        *newest = best;
    return n;
}

int store_merge_sources_json(const char *json, size_t len, int *skipped)
{
    char **names = NULL, **urls = NULL;
    int n = sources_parse_json(json, len, &names, &urls);
    if (n < 0) {
        if (skipped)
            *skipped = 0;
        return -1;
    }
    int added = 0, first_new = s_nsources;
    for (int k = 0; k < n; k++)
        added += store_add_source(names[k], urls[k], NULL) == SRC_ADDED;
    sources_free(names, urls, n);
    /* Count entries in the document to report the skipped ones, and keep
     * "disabled" for the sources this import added (an exported list). */
    int total = 0;
    if (len >= 3 && (unsigned char)json[0] == 0xEF && (unsigned char)json[1] == 0xBB && (unsigned char)json[2] == 0xBF) {
        json += 3;
        len -= 3;
    }
    cJSON *root = cJSON_ParseWithLength(json, len);
    if (root) {
        const cJSON *arr = cJSON_GetObjectItemCaseSensitive(root, "sources");
        total = cJSON_GetArraySize(arr);
        const cJSON *it;
        cJSON_ArrayForEach(it, arr)
        {
            const char *u = jstr(it, "url");
            if (!u || !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "disabled")))
                continue;
            int idx = find_source(u);
            if (idx >= first_new)
                s_sources[idx].disabled = 1;
        }
    }
    cJSON_Delete(root);
    if (skipped)
        *skipped = total > added ? total - added : 0;
    return added;
}

int store_export_sources(const char *path)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "sources");
    for (int i = 0; i < s_nsources; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", s_sources[i].name);
        cJSON_AddStringToObject(o, "url", s_sources[i].url);
        if (s_sources[i].disabled)
            cJSON_AddTrueToObject(o, "disabled");
        cJSON_AddItemToArray(arr, o);
    }
    char *txt = cJSON_Print(root); /* indented: easy to edit by hand */
    cJSON_Delete(root);
    if (!txt)
        return -1;
    int rc = file_write(path, txt, strlen(txt));
    free(txt);
    return rc;
}

void store_remove_source(int i, int keep_articles)
{
    if (i < 0 || i >= s_nsources)
        return;
    if (s_sources[i].sync_url)
        add_ignored(s_sources[i].url);
    if (keep_articles) {
        for (int k = 0; k < s_narticles; k++)
            if (strcmp(s_articles[k].source_url, s_sources[i].url) == 0)
                s_articles[k].kept = 1;
        free(s_sources[i].name);
        free(s_sources[i].url);
        free(s_sources[i].sync_url);
        memmove(&s_sources[i], &s_sources[i + 1], sizeof(source_t) * (s_nsources - i - 1));
        s_nsources--;
        return;
    }
    remove_source_at(i);
}

int store_article_words(int i)
{
    if (i < 0 || i >= s_narticles)
        return 0;
    article_t *a = &s_articles[i];
    if (a->words < 0) {
        char *body = store_load_body(a->id);
        a->words = count_words(body);
        free(body);
    }
    return a->words;
}

static void load_sources(void)
{
    cJSON *root = load_json("sources.json");
    if (!root)
        return;
    const cJSON *arr = cJSON_GetObjectItemCaseSensitive(root, "sources");
    const cJSON *it;
    cJSON_ArrayForEach(it, arr)
    {
        const char *sync = jstr(it, "sync");
        if (!sync && cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "imported")))
            sync = s_legacy_import; /* older versions: the one sources file */
        if (store_add_source(jstr(it, "name"), jstr(it, "url"), sync) == SRC_ADDED) {
            if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "disabled")))
                s_sources[s_nsources - 1].disabled = 1;
            int tag = (int)jint(it, "tag");
            if (tag > 0 && tags_index(tag) >= 0)
                s_sources[s_nsources - 1].tag = tag;
            store_set_source_max(s_nsources - 1, (int)jint(it, "max"));
        }
    }
    cJSON_Delete(root);
}

static const struct {
    const char *name, *url;
} default_sources[] = {
    {"\xD8\xA7\xD9\x84\xD8\xAC\xD8\xB2\xD9\x8A\xD8\xB1\xD8\xA9 \xD9\x86\xD8\xAA", /* الجزيرة نت */
     "https://www.aljazeera.net/aljazeerarss/a7c186be-1baa-4bd4-9d80-a84db769f779/"
     "73d0e1b4-532f-45ef-b135-bfdff8b8cab9"},
    {"BBC News", "https://feeds.bbci.co.uk/news/rss.xml"},
};

int store_add_defaults_if_new(void)
{
    char path[1024];
    store_path(path, sizeof(path), "sources.json");
    char bak[1100];
    snprintf(bak, sizeof(bak), "%s.bak", path);
    if (file_exists(path) || file_exists(bak) || s_data_damaged)
        return 0; /* not a first start */
    int added = 0;
    for (size_t i = 0; i < sizeof(default_sources) / sizeof(default_sources[0]); i++)
        added += store_add_source(default_sources[i].name, default_sources[i].url, NULL) == SRC_ADDED;
    store_save_sources();
    return added;
}

int store_save_sources(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "sources");
    for (int i = 0; i < s_nsources; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "name", s_sources[i].name);
        cJSON_AddStringToObject(o, "url", s_sources[i].url);
        if (s_sources[i].sync_url)
            cJSON_AddStringToObject(o, "sync", s_sources[i].sync_url);
        if (s_sources[i].disabled)
            cJSON_AddTrueToObject(o, "disabled");
        if (s_sources[i].tag)
            cJSON_AddNumberToObject(o, "tag", s_sources[i].tag);
        if (s_sources[i].max_articles)
            cJSON_AddNumberToObject(o, "max", s_sources[i].max_articles);
        cJSON_AddItemToArray(arr, o);
    }
    int rc = save_json("sources.json", root);
    cJSON_Delete(root);
    return rc;
}

void sources_free(char **names, char **urls, int n)
{
    for (int i = 0; i < n; i++) {
        if (names)
            free(names[i]);
        if (urls)
            free(urls[i]);
    }
    free(names);
    free(urls);
}

int sources_parse_json(const char *json, size_t len, char ***out_names, char ***out_urls)
{
    *out_names = NULL;
    *out_urls = NULL;
    if (!json)
        return -1;
    /* Skip a UTF-8 BOM if the file has one. */
    if (len >= 3 && (unsigned char)json[0] == 0xEF && (unsigned char)json[1] == 0xBB &&
        (unsigned char)json[2] == 0xBF) {
        json += 3;
        len -= 3;
    }
    cJSON *root = cJSON_ParseWithLength(json, len);
    if (!root)
        return -1;
    const cJSON *arr = cJSON_GetObjectItemCaseSensitive(root, "sources");
    if (!cJSON_IsArray(arr)) {
        cJSON_Delete(root);
        return -1;
    }
    int cap = cJSON_GetArraySize(arr), n = 0;
    char **names = calloc((size_t)(cap ? cap : 1), sizeof(char *));
    char **urls = calloc((size_t)(cap ? cap : 1), sizeof(char *));
    if (!names || !urls) {
        free(names);
        free(urls);
        cJSON_Delete(root);
        return -1;
    }
    const cJSON *it;
    cJSON_ArrayForEach(it, arr)
    {
        if (!cJSON_IsObject(it))
            continue;
        const char *u = jstr(it, "url");
        if (!u)
            continue;
        char *url = xstrdup(u);
        str_trim(url);
        if (!url_is_valid(url)) {
            free(url);
            continue;
        }
        char *norm = url_normalize(url);
        int dup = 0;
        for (int k = 0; k < n && !dup; k++) {
            char *m = url_normalize(urls[k]);
            dup = m && norm && strcmp(m, norm) == 0;
            free(m);
        }
        free(norm);
        if (dup) {
            free(url);
            continue;
        }
        const char *nm = jstr(it, "name");
        char *name = nm ? str_trim(xstrdup(nm)) : NULL;
        if (!name || !*name) {
            free(name);
            name = url_host(url);
        }
        names[n] = name;
        urls[n] = url;
        n++;
    }
    cJSON_Delete(root);
    *out_names = names;
    *out_urls = urls;
    return n;
}

int store_sync_imported(const char *file_url, const char *json, size_t len, int *added, int *removed)
{
    char **names, **urls;
    int n = sources_parse_json(json, len, &names, &urls);
    if (added)
        *added = 0;
    if (removed)
        *removed = 0;
    if (n < 0)
        return -1;

    /* Drop this file's sources that are no longer in it. */
    for (int i = s_nsources - 1; i >= 0; i--) {
        if (!same_file(s_sources[i].sync_url, file_url))
            continue;
        char *a = url_normalize(s_sources[i].url);
        int keep = 0;
        for (int k = 0; k < n && !keep; k++) {
            char *b = url_normalize(urls[k]);
            keep = a && b && strcmp(a, b) == 0;
            free(b);
        }
        free(a);
        if (!keep) {
            remove_source_at(i);
            if (removed)
                (*removed)++;
        }
    }
    /* Add new ones and update the names of existing ones. */
    for (int k = 0; k < n; k++) {
        if (is_ignored(urls[k]))
            continue;
        int idx = find_source(urls[k]);
        if (idx >= 0) {
            if (same_file(s_sources[idx].sync_url, file_url) && strcmp(s_sources[idx].name, names[k]) != 0) {
                free(s_sources[idx].name);
                s_sources[idx].name = xstrdup(names[k]);
            }
            continue; /* the user's own source, or another file's, stays as it is */
        }
        if (store_add_source(names[k], urls[k], file_url) == SRC_ADDED && added)
            (*added)++;
    }
    sources_free(names, urls, n);
    int fi = store_find_sync_file(file_url);
    if (fi >= 0) {
        s_files[fi].last_sync = (int64_t)time(NULL);
        s_files[fi].count = n;
    }
    return n;
}

/* ------------------------------------------------------------ articles */

static void free_article(article_t *a)
{
    free(a->source_url);
    free(a->source_name);
    free(a->title);
    free(a->link);
    free(a->summary);
    free(a->image_url);
    memset(a, 0, sizeof(*a));
}

static int64_t sort_time(const article_t *a) { return a->date ? a->date : a->fetched; }

static int cmp_articles(const void *pa, const void *pb)
{
    int64_t ta = sort_time(pa), tb = sort_time(pb);
    if (ta != tb)
        return ta < tb ? 1 : -1;
    return strcmp(((const article_t *)pa)->id, ((const article_t *)pb)->id);
}

static void sort_articles(void)
{
    if (s_narticles > 1)
        qsort(s_articles, (size_t)s_narticles, sizeof(article_t), cmp_articles);
}

int store_article_count(void) { return s_narticles; }
const article_t *store_article(int i) { return (i >= 0 && i < s_narticles) ? &s_articles[i] : NULL; }

int store_find_article(const char *id)
{
    for (int i = 0; i < s_narticles; i++)
        if (strcmp(s_articles[i].id, id) == 0)
            return i;
    return -1;
}

static int push_article(const article_t *a)
{
    if (s_narticles == s_capart) {
        int cap = s_capart ? s_capart * 2 : 128;
        article_t *na = realloc(s_articles, sizeof(article_t) * cap);
        if (!na)
            return -1;
        s_articles = na;
        s_capart = cap;
    }
    article_t *d = &s_articles[s_narticles++];
    memset(d, 0, sizeof(*d));
    memcpy(d->id, a->id, sizeof(d->id));
    d->id[16] = 0;
    d->source_url = xstrdup(a->source_url ? a->source_url : "");
    d->source_name = xstrdup(a->source_name ? a->source_name : "");
    d->title = xstrdup(a->title ? a->title : "");
    d->link = xstrdup(a->link ? a->link : "");
    d->summary = xstrdup(a->summary ? a->summary : "");
    d->image_url = a->image_url && *a->image_url ? xstrdup(a->image_url) : NULL;
    d->date = a->date;
    d->fetched = a->fetched ? a->fetched : (int64_t)time(NULL);
    d->has_image = a->has_image;
    d->read = a->read;
    d->kept = a->kept;
    d->words = a->words;
    d->starred = a->starred;
    d->pos = a->pos;
    d->progress = a->progress;
    d->last_read = a->last_read;
    for (int k = 0; k < a->ntags && d->ntags < ARTICLE_TAGS_MAX; k++)
        if (a->tags[k] > 0) {
            if (a->auto_tags & (1u << k))
                d->auto_tags |= 1u << d->ntags;
            d->tags[d->ntags++] = a->tags[k];
        }
    return 0;
}

int store_add_article(const article_t *a, const char *body)
{
    if (store_find_article(a->id) >= 0)
        return 1;
    if (push_article(a))
        return -1;
    s_articles[s_narticles - 1].words = body ? count_words(body) : 0;
    {
        /* New articles get their source's tag. */
        int si = find_source(a->source_url);
        if (si >= 0 && s_sources[si].tag && tags_index(s_sources[si].tag) >= 0)
            set_tag(s_narticles - 1, s_sources[si].tag, 1, 1);
    }
    if (body) {
        char path[1024];
        body_path(path, sizeof(path), a->id);
        file_write(path, body, strlen(body));
    }
    sort_articles();
    return 0;
}

void store_set_has_image(const char *id, int has_image)
{
    int i = store_find_article(id);
    if (i >= 0)
        s_articles[i].has_image = has_image;
}

void store_set_read(int i, int read)
{
    if (i >= 0 && i < s_narticles) {
        s_articles[i].read = read ? 1 : 0;
        if (read)
            s_articles[i].progress = 100;
    }
}

void store_set_starred(int i, int starred)
{
    if (i >= 0 && i < s_narticles)
        s_articles[i].starred = starred ? 1 : 0;
}

void store_set_position(int i, int pos, int progress)
{
    if (i < 0 || i >= s_narticles)
        return;
    article_t *a = &s_articles[i];
    a->pos = pos > 0 ? pos : 0;
    if (progress > 100)
        progress = 100;
    if (progress > a->progress)
        a->progress = progress; /* the furthest point reached */
}

void store_set_last_read(int i, int64_t t)
{
    if (i >= 0 && i < s_narticles)
        s_articles[i].last_read = t;
}

/* ---- tombstones */

int store_is_deleted(const char *id)
{
    for (int i = 0; i < s_ntombs; i++)
        if (strcmp(s_tombs[i].id, id) == 0)
            return 1;
    return 0;
}

void store_undelete(const char *id)
{
    for (int i = 0; i < s_ntombs; i++)
        if (strcmp(s_tombs[i].id, id) == 0) {
            free(s_tombs[i].source_url);
            memmove(&s_tombs[i], &s_tombs[i + 1], sizeof(tomb_t) * (size_t)(s_ntombs - i - 1));
            s_ntombs--;
            save_tombs();
            return;
        }
}

static void clear_tombs(void)
{
    for (int i = 0; i < s_ntombs; i++)
        free(s_tombs[i].source_url);
    free(s_tombs);
    s_tombs = NULL;
    s_ntombs = 0;
}

static void add_tomb(const char *id, const char *source_url, int64_t when)
{
    if (strlen(id) != 16 || store_is_deleted(id))
        return;
    tomb_t *nt = realloc(s_tombs, sizeof(tomb_t) * (size_t)(s_ntombs + 1));
    if (!nt)
        return;
    s_tombs = nt;
    tomb_t *t = &s_tombs[s_ntombs++];
    memcpy(t->id, id, 17);
    t->source_url = xstrdup(source_url ? source_url : "");
    t->when = when;
}

/* Drops tombstones that are too old or whose source was removed. */
static void prune_tombs(void)
{
    int64_t limit = (int64_t)time(NULL) - (int64_t)TOMBSTONE_DAYS * 86400;
    int j = 0;
    for (int i = 0; i < s_ntombs; i++) {
        if (s_tombs[i].when >= limit && find_source(s_tombs[i].source_url) >= 0)
            s_tombs[j++] = s_tombs[i];
        else
            free(s_tombs[i].source_url);
    }
    s_ntombs = j;
}

static void load_tombs(void)
{
    clear_tombs();
    cJSON *root = load_json("deleted.json");
    if (!root)
        return;
    const cJSON *it;
    cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "deleted"))
    {
        const char *id = jstr(it, "id");
        if (id)
            add_tomb(id, jstr(it, "source_url"), jint(it, "time"));
    }
    cJSON_Delete(root);
}

static int save_tombs(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "deleted");
    for (int i = 0; i < s_ntombs; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", s_tombs[i].id);
        cJSON_AddStringToObject(o, "source_url", s_tombs[i].source_url);
        cJSON_AddNumberToObject(o, "time", (double)s_tombs[i].when);
        cJSON_AddItemToArray(arr, o);
    }
    int rc = save_json("deleted.json", root);
    cJSON_Delete(root);
    return rc;
}

static void delete_article_files(const char *id);

void store_delete_articles(char *const *ids, int n)
{
    int64_t now = (int64_t)time(NULL);
    int deleted = 0;
    for (int k = 0; k < n; k++) {
        int i = store_find_article(ids[k]);
        if (i < 0)
            continue;
        add_tomb(s_articles[i].id, s_articles[i].source_url, now);
        delete_article_files(s_articles[i].id);
        free_article(&s_articles[i]);
        memmove(&s_articles[i], &s_articles[i + 1], sizeof(article_t) * (size_t)(s_narticles - i - 1));
        s_narticles--;
        deleted++;
    }
    save_tombs();
    store_save_index();
    if (deleted) {
        stats_deleted(deleted);
        stats_save();
    }
}

char *store_load_body(const char *id)
{
    char path[1024];
    body_path(path, sizeof(path), id);
    return file_read(path, NULL);
}

static void load_index(void)
{
    cJSON *root = load_json("articles/index.json");
    if (!root)
        return;
    const cJSON *arr = cJSON_GetObjectItemCaseSensitive(root, "articles");
    const cJSON *it;
    cJSON_ArrayForEach(it, arr)
    {
        const char *id = jstr(it, "id");
        if (!id || strlen(id) != 16)
            continue;
        article_t a;
        memset(&a, 0, sizeof(a));
        memcpy(a.id, id, 17);
        a.source_url = (char *)jstr(it, "source_url");
        a.source_name = (char *)jstr(it, "source");
        a.title = (char *)jstr(it, "title");
        a.link = (char *)jstr(it, "link");
        a.summary = (char *)jstr(it, "summary");
        a.image_url = (char *)jstr(it, "image_url");
        a.date = jint(it, "date");
        a.fetched = jint(it, "fetched");
        a.has_image = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "has_image"));
        a.read = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "read"));
        a.kept = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "kept"));
        const cJSON *w = cJSON_GetObjectItemCaseSensitive(it, "words");
        a.words = cJSON_IsNumber(w) ? (int)w->valuedouble : -1;
        a.starred = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(it, "starred"));
        a.pos = (int)jint(it, "pos");
        a.progress = (int)jint(it, "progress");
        if (a.progress < 0 || a.progress > 100)
            a.progress = 0;
        a.last_read = jint(it, "last_read");
        const cJSON *tg;
        cJSON_ArrayForEach(tg, cJSON_GetObjectItemCaseSensitive(it, "tags"))
        {
            if (cJSON_IsNumber(tg) && a.ntags < ARTICLE_TAGS_MAX && tags_index((int)tg->valuedouble) >= 0)
                a.tags[a.ntags++] = (int)tg->valuedouble;
        }
        const cJSON *autos = cJSON_GetObjectItemCaseSensitive(it, "auto_tags");
        int src_i = a.source_url ? find_source(a.source_url) : -1;
        for (int k = 0; k < a.ntags; k++) {
            int automatic = 0;
            if (autos) {
                cJSON_ArrayForEach(tg, autos) automatic |= cJSON_IsNumber(tg) && (int)tg->valuedouble == a.tags[k];
            } else {
                /* Saved before 1.6.0: the source's own tag came from the source. */
                automatic = src_i >= 0 && s_sources[src_i].tag == a.tags[k];
            }
            if (automatic)
                a.auto_tags |= 1u << k;
        }
        if (!a.source_url)
            continue;
        push_article(&a);
    }
    cJSON_Delete(root);
    sort_articles();
}

int store_save_index(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(root, "articles");
    for (int i = 0; i < s_narticles; i++) {
        const article_t *a = &s_articles[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", a->id);
        cJSON_AddStringToObject(o, "source_url", a->source_url);
        cJSON_AddStringToObject(o, "source", a->source_name);
        cJSON_AddStringToObject(o, "title", a->title);
        cJSON_AddStringToObject(o, "link", a->link);
        cJSON_AddStringToObject(o, "summary", a->summary);
        if (a->image_url)
            cJSON_AddStringToObject(o, "image_url", a->image_url);
        cJSON_AddNumberToObject(o, "date", (double)a->date);
        cJSON_AddNumberToObject(o, "fetched", (double)a->fetched);
        if (a->has_image)
            cJSON_AddTrueToObject(o, "has_image");
        if (a->read)
            cJSON_AddTrueToObject(o, "read");
        if (a->kept)
            cJSON_AddTrueToObject(o, "kept");
        if (a->words >= 0)
            cJSON_AddNumberToObject(o, "words", a->words);
        if (a->starred)
            cJSON_AddTrueToObject(o, "starred");
        if (a->pos > 0)
            cJSON_AddNumberToObject(o, "pos", a->pos);
        if (a->progress > 0)
            cJSON_AddNumberToObject(o, "progress", a->progress);
        if (a->last_read > 0)
            cJSON_AddNumberToObject(o, "last_read", (double)a->last_read);
        if (a->ntags) {
            cJSON *tg = cJSON_AddArrayToObject(o, "tags");
            cJSON *au = cJSON_AddArrayToObject(o, "auto_tags"); /* written even if empty: 1.6.0 data */
            for (int k = 0; k < a->ntags; k++) {
                cJSON_AddItemToArray(tg, cJSON_CreateNumber(a->tags[k]));
                if (a->auto_tags & (1u << k))
                    cJSON_AddItemToArray(au, cJSON_CreateNumber(a->tags[k]));
            }
        }
        cJSON_AddItemToArray(arr, o);
    }
    int rc = save_json("articles/index.json", root);
    cJSON_Delete(root);
    return rc;
}

/* Deletes files in dir whose name does not start with a known article id. */
static void delete_orphans(const char *sub)
{
    if (s_data_damaged)
        return; /* the index may be incomplete: its files would look orphaned */
    char dir[1024];
    store_path(dir, sizeof(dir), sub);
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *e;
    char path[1280], id[17];
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || strcmp(e->d_name, "index.json") == 0)
            continue;
        if (strlen(e->d_name) < 16) {
            snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
            unlink(path);
            continue;
        }
        memcpy(id, e->d_name, 16);
        id[16] = 0;
        if (store_find_article(id) < 0) {
            snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
            unlink(path);
        }
    }
    closedir(d);
}

/* Deletes the body and every image file of one article. */
static void delete_article_files(const char *id)
{
    char path[1280];
    body_path(path, sizeof(path), id);
    unlink(path);
    char dir[1024];
    store_path(dir, sizeof(dir), "images");
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, id, 16) == 0) {
            snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
            unlink(path);
        }
    }
    closedir(d);
}

int store_article_protected(int i)
{
    if (i < 0 || i >= s_narticles)
        return 0;
    const article_t *a = &s_articles[i];
    return a->starred || store_article_hand_tagged(i) || (a->kept && find_source(a->source_url) < 0);
}

int store_source_index(const char *url) { return url ? find_source(url) : -1; }

int store_source_max(int i) { return i >= 0 && i < s_nsources ? s_sources[i].max_articles : 0; }

void store_set_source_max(int i, int max)
{
    if (i < 0 || i >= s_nsources)
        return;
    s_sources[i].max_articles = max < 0 ? 0 : max > STORE_MAX_ARTICLES_LIMIT ? STORE_MAX_ARTICLES_LIMIT : max;
}

int store_source_over_max(int i, int max)
{
    if (i < 0 || i >= s_nsources || max <= 0)
        return 0;
    int counted = 0, over = 0;
    for (int k = 0; k < s_narticles; k++) /* newest first */
        if (!strcmp(s_articles[k].source_url, s_sources[i].url) && !store_article_protected(k))
            over += ++counted > max;
    return over;
}

void store_prune(void)
{
    if (s_data_damaged)
        return;
    /* Articles are sorted newest first, so count per source while walking:
     * the oldest are the ones beyond the maximum. */
    int *counts = calloc((size_t)(s_nsources ? s_nsources : 1), sizeof(int));
    if (!counts)
        return;
    int j = 0;
    for (int i = 0; i < s_narticles; i++) {
        int src = find_source(s_articles[i].source_url);
        int keep;
        if (store_article_protected(i))
            keep = 1; /* not counted */
        else if (src < 0)
            keep = 0; /* its source was deleted, and the article not kept */
        else
            keep = !s_sources[src].max_articles || counts[src]++ < s_sources[src].max_articles;
        if (keep)
            s_articles[j++] = s_articles[i];
        else
            free_article(&s_articles[i]);
    }
    s_narticles = j;
    free(counts);
    delete_orphans("articles");
    delete_orphans("images");
    int before = s_ntombs;
    prune_tombs();
    if (s_ntombs != before)
        save_tombs();
}

const char *store_font_family(void) { return s_font_family; }
const char *store_font_regular(void) { return s_font_regular; }
const char *store_font_bold(void) { return s_font_bold; }

void store_set_font(const char *family, const char *regular, const char *bold)
{
    free(s_font_family);
    free(s_font_regular);
    free(s_font_bold);
    s_font_family = s_font_regular = s_font_bold = NULL;
    if (!regular || !*regular)
        return;
    s_font_family = xstrdup(family && *family ? family : "");
    s_font_regular = xstrdup(regular);
    s_font_bold = bold && *bold ? xstrdup(bold) : NULL;
}

int store_pdf_template(void) { return s_pdf_template; }
int store_pdf_theme(void) { return s_pdf_theme; }
void store_set_pdf_style(int template_, int theme)
{
    s_pdf_template = template_ >= 0 && template_ < 16 ? template_ : 0;
    s_pdf_theme = theme >= 0 && theme < 16 ? theme : 0;
}
int store_pdf_font_set(void) { return s_pdf_font_set; }
const char *store_pdf_font_family(void) { return s_pdf_font_set ? s_pdf_family : s_font_family; }
const char *store_pdf_font_regular(void) { return s_pdf_font_set ? s_pdf_regular : s_font_regular; }
const char *store_pdf_font_bold(void) { return s_pdf_font_set ? s_pdf_bold : s_font_bold; }
void store_set_pdf_font(const char *family, const char *regular, const char *bold)
{
    free(s_pdf_family);
    free(s_pdf_regular);
    free(s_pdf_bold);
    s_pdf_family = s_pdf_regular = s_pdf_bold = NULL;
    s_pdf_font_set = 1;
    if (!regular || !*regular)
        return;
    s_pdf_family = xstrdup(family && *family ? family : "");
    s_pdf_regular = xstrdup(regular);
    s_pdf_bold = bold && *bold ? xstrdup(bold) : NULL;
}

/* ------------------------------------------------------------ init */

int store_init(const char *dir)
{
    snprintf(data_dir, sizeof(data_dir), "%s", dir);
    s_data_damaged = 0;
    char path[1024];
    store_path(path, sizeof(path), "articles");
    if (mkdir_p(path))
        return -1;
    store_path(path, sizeof(path), "images");
    if (mkdir_p(path))
        return -1;
    tags_load(); /* first: settings, sources and articles refer to tags */
    load_settings();
    load_sources();
    if (s_legacy_import) {
        /* Migrated: save in the new format right away. */
        free(s_legacy_import);
        s_legacy_import = NULL;
        store_save_settings();
        store_save_sources();
    }
    load_index();
    load_tombs();
    prune_tombs();
    load_seen();
    notes_load();
    stats_load();
    if (store_filter_prune())
        store_save_settings();
    store_apply_library_visibility(); /* also moves files of older versions */
    return 0;
}

void store_shutdown(void)
{
    for (int i = 0; i < s_narticles; i++)
        free_article(&s_articles[i]);
    free(s_articles);
    s_articles = NULL;
    s_narticles = s_capart = 0;
    for (int i = 0; i < s_nsources; i++) {
        free(s_sources[i].name);
        free(s_sources[i].url);
        free(s_sources[i].sync_url);
    }
    free(s_sources);
    s_sources = NULL;
    s_nsources = 0;
    for (int i = 0; i < s_nfiles; i++)
        free(s_files[i].url);
    free(s_files);
    s_files = NULL;
    s_nfiles = 0;
    free(s_legacy_import);
    s_legacy_import = NULL;
    store_set_font(NULL, NULL, NULL);
    store_set_pdf_font(NULL, NULL, NULL);
    s_pdf_font_set = 0;
    s_pdf_template = s_pdf_theme = 0;
    clear_ignored();
    clear_tombs();
    s_lang = LANG_EN;
    s_library_visible = 0;
    s_last_version[0] = 0;
    s_filter_read = FILTER_READ_ALL;
    s_filter_star = FILTER_STAR_ALL;
    filter_clear_sources();
    clear_keywords();
    clear_seen();
    prefs_defaults();
    notes_clear();
    stats_clear();
    tags_clear();
    s_nfilter_tags = s_filter_untagged = 0;
}

/* ------------------------------------------------------------------ tags */

int store_article_has_tag(int i, int tag)
{
    if (i < 0 || i >= s_narticles)
        return 0;
    for (int k = 0; k < s_articles[i].ntags; k++)
        if (s_articles[i].tags[k] == tag)
            return 1;
    return 0;
}

static int set_tag(int i, int tag, int on, int automatic)
{
    if (i < 0 || i >= s_narticles || tag <= 0)
        return 0;
    article_t *a = &s_articles[i];
    for (int k = 0; k < a->ntags; k++) {
        if (a->tags[k] != tag)
            continue;
        if (on) {
            if (!automatic)
                a->auto_tags &= ~(1u << k); /* now added by hand too */
            return 0;
        }
        memmove(&a->tags[k], &a->tags[k + 1], sizeof(int) * (size_t)(a->ntags - k - 1));
        unsigned low = a->auto_tags & ((1u << k) - 1), high = (a->auto_tags >> (k + 1)) << k;
        a->auto_tags = low | high;
        a->ntags--;
        return 1;
    }
    if (!on || a->ntags >= ARTICLE_TAGS_MAX)
        return 0;
    if (automatic)
        a->auto_tags |= 1u << a->ntags;
    a->tags[a->ntags++] = tag;
    return 1;
}

int store_article_set_tag(int i, int tag, int on) { return set_tag(i, tag, on, 0); }

int store_article_hand_tagged(int i)
{
    if (i < 0 || i >= s_narticles)
        return 0;
    const article_t *a = &s_articles[i];
    for (int k = 0; k < a->ntags; k++)
        if (!(a->auto_tags & (1u << k)))
            return 1;
    return 0;
}

int store_tag_article_count(int tag)
{
    int n = 0;
    for (int i = 0; i < s_narticles; i++)
        n += store_article_has_tag(i, tag);
    return n;
}

void store_set_source_tag(int i, int tag)
{
    if (i >= 0 && i < s_nsources)
        s_sources[i].tag = tag > 0 && tags_index(tag) >= 0 ? tag : 0;
}

int store_tag_source_count(int tag)
{
    int n = 0;
    for (int i = 0; i < s_nsources; i++)
        n += s_sources[i].tag == tag;
    return n;
}

int store_tag_source_articles(const char *url, int tag)
{
    int n = 0;
    for (int i = 0; url && i < s_narticles; i++)
        if (!strcmp(s_articles[i].source_url, url))
            n += set_tag(i, tag, 1, 1);
    return n;
}

void store_untag_all(int tag)
{
    for (int i = 0; i < s_narticles; i++)
        store_article_set_tag(i, tag, 0);
    for (int i = 0; i < s_nsources; i++)
        if (s_sources[i].tag == tag)
            s_sources[i].tag = 0;
    store_filter_prune();
}

const char *store_dir(void) { return data_dir; }
