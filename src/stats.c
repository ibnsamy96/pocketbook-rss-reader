#include "stats.h"

#include "cJSON.h"
#include "store.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DAYS 800
#define MAX_ARTS 3000

typedef struct {
    int key; /* days since the epoch, local */
    int sec, pages, opened, finished, downloaded, suggested;
} day_t;

typedef struct {
    char id[17];
    char *src;
    int sec, opened, words;
    int64_t finished_at;
} art_t;

static day_t *s_days;
static int s_ndays;
static art_t *s_arts;
static int s_narts;
static int s_hours[24], s_wdays[7];
static int s_deleted;

static int day_key(time_t t)
{
    struct tm tm;
    localtime_r(&t, &tm);
    /* Days since 1970-01-01 of the local date (civil-from-days inverse). */
    int y = tm.tm_year + 1900, m = tm.tm_mon + 1, d = tm.tm_mday;
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static void key_str(int key, char out[32])
{
    int z = key + 719468;
    int era = (z >= 0 ? z : z - 146096) / 146097;
    int doe = z - era * 146097;
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1, m = mp + (mp < 10 ? 3 : -9);
    snprintf(out, 32, "%04d-%02d-%02d", y + (m <= 2), m, d);
}

static int str_key(const char *s)
{
    int y, m, d;
    if (!s || sscanf(s, "%d-%d-%d", &y, &m, &d) != 3)
        return -1;
    struct tm tm;
    memset(&tm, 0, sizeof(tm));
    tm.tm_year = y - 1900;
    tm.tm_mon = m - 1;
    tm.tm_mday = d;
    tm.tm_hour = 12;
    tm.tm_isdst = -1;
    return day_key(mktime(&tm));
}

static day_t *day_for(int key)
{
    for (int i = s_ndays - 1; i >= 0; i--)
        if (s_days[i].key == key)
            return &s_days[i];
    if (s_ndays >= MAX_DAYS) { /* drop the oldest */
        memmove(s_days, s_days + 1, sizeof(day_t) * (size_t)(s_ndays - 1));
        s_ndays--;
    }
    day_t *nd = realloc(s_days, sizeof(day_t) * (size_t)(s_ndays + 1));
    if (!nd)
        return NULL;
    s_days = nd;
    /* Keep sorted by key. */
    int pos = s_ndays;
    while (pos > 0 && s_days[pos - 1].key > key)
        pos--;
    memmove(&s_days[pos + 1], &s_days[pos], sizeof(day_t) * (size_t)(s_ndays - pos));
    memset(&s_days[pos], 0, sizeof(day_t));
    s_days[pos].key = key;
    s_ndays++;
    return &s_days[pos];
}

static art_t *art_for(const char *id, const char *src)
{
    if (!id)
        return NULL;
    for (int i = s_narts - 1; i >= 0; i--)
        if (!strcmp(s_arts[i].id, id))
            return &s_arts[i];
    if (s_narts >= MAX_ARTS) {
        free(s_arts[0].src);
        memmove(s_arts, s_arts + 1, sizeof(art_t) * (size_t)(s_narts - 1));
        s_narts--;
    }
    art_t *na = realloc(s_arts, sizeof(art_t) * (size_t)(s_narts + 1));
    if (!na)
        return NULL;
    s_arts = na;
    art_t *a = &s_arts[s_narts++];
    memset(a, 0, sizeof(*a));
    snprintf(a->id, sizeof(a->id), "%s", id);
    a->src = xstrdup(src ? src : "");
    return a;
}

void stats_clear(void)
{
    free(s_days);
    s_days = NULL;
    s_ndays = 0;
    for (int i = 0; i < s_narts; i++)
        free(s_arts[i].src);
    free(s_arts);
    s_arts = NULL;
    s_narts = 0;
    memset(s_hours, 0, sizeof(s_hours));
    memset(s_wdays, 0, sizeof(s_wdays));
    s_deleted = 0;
}

static int ji(const cJSON *o, const char *k)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, k);
    return cJSON_IsNumber(v) ? (int)v->valuedouble : 0;
}

void stats_load(void)
{
    stats_clear();
    cJSON *root = store_json_load("reading.json");
    if (!root)
        return;
    const cJSON *it;
    cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "days"))
    {
        const cJSON *d = cJSON_GetObjectItemCaseSensitive(it, "d");
        int key = cJSON_IsString(d) ? str_key(d->valuestring) : -1;
        day_t *x = key >= 0 ? day_for(key) : NULL;
        if (!x)
            continue;
        x->sec = ji(it, "sec");
        x->pages = ji(it, "pages");
        x->opened = ji(it, "opened");
        x->finished = ji(it, "finished");
        x->downloaded = ji(it, "downloaded");
        x->suggested = ji(it, "suggested");
    }
    cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "articles"))
    {
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(it, "id");
        const cJSON *src = cJSON_GetObjectItemCaseSensitive(it, "src");
        if (!cJSON_IsString(id) || strlen(id->valuestring) != 16)
            continue;
        art_t *a = art_for(id->valuestring, cJSON_IsString(src) ? src->valuestring : "");
        if (!a)
            continue;
        a->sec = ji(it, "sec");
        a->opened = ji(it, "opened");
        a->words = ji(it, "words");
        const cJSON *f = cJSON_GetObjectItemCaseSensitive(it, "finished_at");
        a->finished_at = cJSON_IsNumber(f) ? (int64_t)f->valuedouble : 0;
    }
    int k = 0;
    cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "hours"))
    {
        if (k < 24 && cJSON_IsNumber(it))
            s_hours[k] = (int)it->valuedouble;
        k++;
    }
    k = 0;
    cJSON_ArrayForEach(it, cJSON_GetObjectItemCaseSensitive(root, "weekdays"))
    {
        if (k < 7 && cJSON_IsNumber(it))
            s_wdays[k] = (int)it->valuedouble;
        k++;
    }
    s_deleted = ji(root, "deleted");
    cJSON_Delete(root);
}

int stats_save(void)
{
    cJSON *root = cJSON_CreateObject();
    cJSON *days = cJSON_AddArrayToObject(root, "days");
    for (int i = 0; i < s_ndays; i++) {
        const day_t *x = &s_days[i];
        cJSON *o = cJSON_CreateObject();
        char d[32];
        key_str(x->key, d);
        cJSON_AddStringToObject(o, "d", d);
        cJSON_AddNumberToObject(o, "sec", x->sec);
        cJSON_AddNumberToObject(o, "pages", x->pages);
        cJSON_AddNumberToObject(o, "opened", x->opened);
        cJSON_AddNumberToObject(o, "finished", x->finished);
        if (x->downloaded)
            cJSON_AddNumberToObject(o, "downloaded", x->downloaded);
        if (x->suggested)
            cJSON_AddNumberToObject(o, "suggested", x->suggested);
        cJSON_AddItemToArray(days, o);
    }
    cJSON *arts = cJSON_AddArrayToObject(root, "articles");
    for (int i = 0; i < s_narts; i++) {
        const art_t *a = &s_arts[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "id", a->id);
        cJSON_AddStringToObject(o, "src", a->src);
        cJSON_AddNumberToObject(o, "sec", a->sec);
        cJSON_AddNumberToObject(o, "opened", a->opened);
        if (a->words)
            cJSON_AddNumberToObject(o, "words", a->words);
        if (a->finished_at)
            cJSON_AddNumberToObject(o, "finished_at", (double)a->finished_at);
        cJSON_AddItemToArray(arts, o);
    }
    cJSON_AddItemToObject(root, "hours", cJSON_CreateIntArray(s_hours, 24));
    cJSON_AddItemToObject(root, "weekdays", cJSON_CreateIntArray(s_wdays, 7));
    cJSON_AddNumberToObject(root, "deleted", s_deleted);
    int rc = store_json_save("reading.json", root);
    cJSON_Delete(root);
    return rc;
}

void stats_page_view(const char *article_id, const char *source_url, int seconds, time_t now)
{
    if (seconds <= 0)
        return;
    if (seconds > STATS_PAGE_CAP)
        seconds = STATS_PAGE_CAP;
    day_t *d = day_for(day_key(now));
    if (d) {
        d->sec += seconds;
        d->pages++;
    }
    struct tm tm;
    localtime_r(&now, &tm);
    s_hours[tm.tm_hour] += seconds;
    s_wdays[tm.tm_wday] += seconds;
    art_t *a = art_for(article_id, source_url);
    if (a)
        a->sec += seconds;
}

void stats_opened(const char *article_id, const char *source_url, time_t now)
{
    day_t *d = day_for(day_key(now));
    if (d)
        d->opened++;
    art_t *a = art_for(article_id, source_url);
    if (a)
        a->opened++;
}

void stats_finished(const char *article_id, const char *source_url, int words, time_t now)
{
    art_t *a = art_for(article_id, source_url);
    if (!a || a->finished_at)
        return;
    a->finished_at = (int64_t)now;
    a->words = words > 0 ? words : 0;
    day_t *d = day_for(day_key(now));
    if (d)
        d->finished++;
}

void stats_downloaded(int n, int suggested, time_t now)
{
    if (n <= 0)
        return;
    day_t *d = day_for(day_key(now));
    if (d) {
        d->downloaded += n;
        d->suggested += suggested > 0 ? suggested : 0;
    }
}

void stats_deleted(int n) { s_deleted += n > 0 ? n : 0; }

int stats_article_seconds(const char *id)
{
    for (int i = 0; id && i < s_narts; i++)
        if (!strcmp(s_arts[i].id, id))
            return s_arts[i].sec;
    return 0;
}

int stats_source_seconds(const char *src)
{
    int t = 0;
    for (int i = 0; src && i < s_narts; i++)
        if (!strcmp(s_arts[i].src, src))
            t += s_arts[i].sec;
    return t;
}

int stats_source_finished(const char *src)
{
    int n = 0;
    for (int i = 0; src && i < s_narts; i++)
        n += !strcmp(s_arts[i].src, src) && s_arts[i].finished_at;
    return n;
}

void stats_compute(stats_summary_t *s, time_t now)
{
    memset(s, 0, sizeof(*s));
    int today = day_key(now);
    int run = 0, prev = -100000;
    for (int i = 0; i < s_ndays; i++) {
        const day_t *d = &s_days[i];
        s->total_sec += d->sec;
        s->opened += d->opened;
        s->downloaded += d->downloaded;
        s->suggested_downloaded += d->suggested;
        int ago = today - d->key;
        if (ago == 0)
            s->today_sec = d->sec;
        if (ago >= 0 && ago < 7)
            s->week_sec += d->sec;
        if (ago >= 0 && ago < 14)
            s->last14[13 - ago] = d->sec;
        if (ago >= 0 && ago < 84) {
            s->weeks12[11 - ago / 7] += d->sec;
            s->downloads12[11 - ago / 7] += d->downloaded;
        }
        if (d->sec > 0) {
            s->reading_days++;
            run = d->key == prev + 1 ? run + 1 : 1;
            prev = d->key;
            if (run > s->best_streak)
                s->best_streak = run;
        }
    }
    /* The current streak ends today or yesterday. */
    if (prev == today || prev == today - 1)
        s->streak = run;
    int64_t fin_sec = 0;
    for (int i = 0; i < s_narts; i++) {
        const art_t *a = &s_arts[i];
        if (!a->finished_at)
            continue;
        s->finished++;
        s->words_read += a->words;
        fin_sec += a->sec;
        if (a->words > s->longest_words) {
            s->longest_words = a->words;
            memcpy(s->longest_id, a->id, 17);
        }
    }
    if (fin_sec >= 60 && s->words_read > 0)
        s->wpm = (int)(s->words_read * 60 / fin_sec);
    if (s->reading_days)
        s->avg_day_sec = (int)(s->total_sec / s->reading_days);
    int with_time = 0;
    int64_t art_sec = 0;
    for (int i = 0; i < s_narts; i++)
        if (s_arts[i].sec > 0) {
            with_time++;
            art_sec += s_arts[i].sec;
        }
    if (with_time)
        s->avg_article_sec = (int)(art_sec / with_time);
    memcpy(s->hours, s_hours, sizeof(s_hours));
    memcpy(s->weekdays, s_wdays, sizeof(s_wdays));
    s->deleted = s_deleted;
}
