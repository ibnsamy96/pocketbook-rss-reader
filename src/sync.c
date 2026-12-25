#include "sync.h"

#include "charset.h"
#include "feed.h"
#include "html.h"
#include "img.h"
#include "net.h"
#include "stats.h"
#include "store.h"
#include "util.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define FEED_MAX_BYTES (8u << 20)
#define PAGE_MAX_BYTES (6u << 20)
#define IMAGE_MAX_BYTES (6u << 20)
#define JSON_MAX_BYTES (1u << 20)
/* Feed content shorter than this is treated as a teaser: fetch the page. */
#define FULL_CONTENT_MIN_CHARS 600
#define MAX_INLINE_IMAGES 12
#define HEADLINES_PER_SOURCE 50 /* items offered per feed on the headlines page */

static size_t utf8_chars(const char *s)
{
    size_t n = 0;
    for (; s && *s; s++)
        n += ((unsigned char)*s & 0xC0) != 0x80;
    return n;
}

static sync_error_t map_net_error(net_error_t e)
{
    switch (e) {
    case NET_ERR_NO_INTERNET: return SE_NO_INTERNET;
    case NET_ERR_TIMEOUT: return SE_TIMEOUT;
    case NET_ERR_NOT_FOUND: return SE_NOT_FOUND;
    case NET_ERR_SERVER: return SE_SERVER;
    default: return SE_UNKNOWN;
    }
}

int sync_import_ex(const char *url, sync_error_t *err, int *added, int *removed)
{
    sync_error_t e = SE_NONE;
    int n = -1;
    const char *path = url_file_path(url);
    if (path) { /* a file on the reader: read it directly, no network */
        size_t len;
        char *txt = file_read(path, &len);
        if (!txt)
            e = SE_NOT_FOUND;
        else if (len > JSON_MAX_BYTES || (n = store_sync_imported(url, txt, len, added, removed)) < 0)
            e = SE_INVALID_SOURCES;
        free(txt);
    } else {
        http_resp_t r;
        if (net_get(url, JSON_MAX_BYTES, 30, 0, &r)) {
            e = map_net_error(r.error);
        } else {
            n = store_sync_imported(url, r.data, r.len, added, removed);
            if (n < 0)
                e = SE_INVALID_SOURCES;
            http_resp_free(&r);
        }
    }
    if (n >= 0) {
        store_save_sources();
        store_save_settings(); /* sync time and count */
    }
    if (err)
        *err = e;
    return n;
}

int sync_import(const char *url) { return sync_import_ex(url, NULL, NULL, NULL); }

/* Converts a downloaded HTML page to UTF-8, honouring header or <meta> charset. */
static char *page_to_utf8(const http_resp_t *r, size_t *out_len)
{
    char cs[32];
    snprintf(cs, sizeof(cs), "%s", r->charset);
    if (!cs[0])
        charset_sniff(r->data, r->len, cs, sizeof(cs));
    return charset_to_utf8(r->data, r->len, cs, out_len);
}

/* Compares two strings ignoring spaces and punctuation-free differences in
 * whitespace; used to spot a headline repeated in the body. */
static int same_text(const char *a, size_t alen, const char *b)
{
    size_t i = 0, j = 0, blen = strlen(b);
    while (i < alen && j < blen) {
        if (a[i] == ' ') { i++; continue; }
        if (b[j] == ' ') { j++; continue; }
        if (a[i] != b[j])
            return 0;
        i++;
        j++;
    }
    while (i < alen && a[i] == ' ')
        i++;
    while (j < blen && b[j] == ' ')
        j++;
    return i == alen && j == blen;
}

/* Removes leading paragraphs (among the first three) that repeat the title. */
static void drop_title(char *text, const char *title)
{
    if (!text || !title || !*title)
        return;
    for (int k = 0; k < 3; k++) {
        char *nl = strchr(text, '\n');
        size_t len = nl ? (size_t)(nl - text) : strlen(text);
        if (same_text(text, len, title)) {
            memmove(text, nl ? nl + 1 : text + len, strlen(nl ? nl + 1 : text + len) + 1);
            return;
        }
        if (!nl)
            return;
        /* Only look past short lines (bylines, dates) that precede the title. */
        if (utf8_chars(text) > 0 && len > 120)
            return;
        text = nl + 1;
    }
}

/* imgs: keep picture markers (html_*_imgs), resolved against the base of
 * the text chosen; *urls and *nurls receive their URLs. */
static char *article_text(const char *title, const char *content_html, const char *summary_html,
                          const char *page_html, size_t page_len, int imgs, const char *content_base,
                          const char *page_base, char ***urls, int *nurls)
{
    char *(*conv)(const char *, size_t) = imgs ? html_to_text_imgs : html_to_text;
    char *content = content_html ? conv(content_html, strlen(content_html)) : NULL;
    char *best = NULL;
    const char *base = content_base;
    if (content && html_text_chars(content) >= FULL_CONTENT_MIN_CHARS) {
        best = content;
    } else {
        char *page = page_html ? (imgs ? html_extract_article_imgs : html_extract_article)(page_html, page_len) : NULL;
        char *summary = summary_html ? conv(summary_html, strlen(summary_html)) : NULL;
        /* Pick the longest of: page text, feed content, summary. */
        char *cands[3] = {page, content, summary};
        for (int i = 0; i < 3; i++)
            if (cands[i] && (!best || html_text_chars(cands[i]) > html_text_chars(best)))
                best = cands[i];
        for (int i = 0; i < 3; i++)
            if (cands[i] != best)
                free(cands[i]);
        if (best && best == page)
            base = page_base;
    }
    if (!best)
        best = xstrdup("");
    drop_title(best, title);
    if (urls)
        *nurls = html_take_images(&best, base, MAX_INLINE_IMAGES, urls);
    return best;
}

char *sync_article_text(const char *title, const char *content_html, const char *summary_html,
                        const char *page_html, size_t page_len)
{
    return article_text(title, content_html, summary_html, page_html, page_len, 0, NULL, NULL, NULL, NULL);
}

/* ---- pictures inside the text */

/* 1 if marker k comes before any text paragraph (a lead picture). */
static int marker_is_lead(const char *body, int k)
{
    for (const char *p = body; *p;) {
        const char *e = strchr(p, '\n');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (*p != HTML_IMG_MARK)
            return 0;
        if (atoi(p + 1) == k)
            return 1;
        p += l + (e ? 1 : 0);
    }
    return 0;
}

/* Copy of body without the markers whose keep[k] is 0. */
static char *drop_markers(const char *body, const unsigned char *keep, int n)
{
    strbuf b;
    sb_init(&b);
    for (const char *p = body; *p;) {
        const char *e = strchr(p, '\n');
        size_t l = e ? (size_t)(e - p) : strlen(p);
        int k = *p == HTML_IMG_MARK ? atoi(p + 1) : -1;
        if (k < 0 || (k < n && keep[k])) {
            if (b.len)
                sb_putc(&b, '\n');
            sb_append(&b, p, l);
        }
        p += l + (e ? 1 : 0);
    }
    return b.s ? sb_take(&b) : xstrdup("");
}

static int cancelled(const sync_status_t *st);

/* Downloads and stores the pictures of an article's text. The first one
 * becomes the article's picture if it has none; a lead picture is dropped
 * when the article already has one (it is usually the same). Updates
 * *body (markers of unusable pictures removed) and *has_image. Returns -1
 * if a download failed, else 0. */
static int fetch_inline_images(const char *id, char **body, char **urls, int n, int *has_image,
                               const char *hero_url, sync_status_t *st)
{
    if (n <= 0)
        return 0;
    unsigned char keep[MAX_INLINE_IMAGES] = {0};
    int failed = 0;
    for (int k = 0; k < n && !cancelled(st); k++) {
        if (hero_url && strcmp(urls[k], hero_url) == 0 && *has_image)
            continue;
        int lead = marker_is_lead(*body, k);
        if (lead && *has_image)
            continue;
        http_resp_t r;
        if (net_get(urls[k], IMAGE_MAX_BYTES, 40, 1, &r)) {
            failed = 1;
            continue;
        }
        if (!*has_image && img_process(id, (const unsigned char *)r.data, r.len) == 0) {
            *has_image = 1; /* now the article's picture, shown above the text */
        } else if (img_process_inline(id, k, (const unsigned char *)r.data, r.len) == 0) {
            keep[k] = 1;
        }
        http_resp_free(&r);
    }
    char *nb = drop_markers(*body, keep, n);
    free(*body);
    *body = nb;
    return failed ? -1 : 0;
}

/* First ~2 lines of text for the list: whitespace collapsed, ~280 bytes. */
static char *make_summary(const char *body)
{
    char *text = html_strip_images(body);
    char *s = xstrndup(text, strlen(text) < 600 ? strlen(text) : 600);
    free(text);
    for (char *c = s; *c; c++)
        if (*c == '\n')
            *c = ' ';
    utf8_truncate(s, 280);
    return str_trim(s);
}

/* Returns 1 if the image was saved, 0 if there is none or it cannot be
 * decoded, -1 if the download failed. */
static int fetch_image(const char *id, const char *url)
{
    if (!url)
        return 0;
    http_resp_t r;
    if (net_get(url, IMAGE_MAX_BYTES, 40, 1, &r))
        return -1;
    int ok = img_process(id, (const unsigned char *)r.data, r.len) == 0;
    http_resp_free(&r);
    return ok;
}

static void item_id(const feed_item_t *it, const char *source_url, char out[17])
{
    strbuf b;
    sb_init(&b);
    sb_puts(&b, source_url);
    sb_putc(&b, '|');
    if (it->guid)
        sb_puts(&b, it->guid);
    else if (it->link)
        sb_puts(&b, it->link);
    else
        sb_puts(&b, it->title ? it->title : "");
    hash_hex(b.s ? b.s : "", out);
    sb_free(&b);
}

/* ------------------------------------------------------------ status */

struct sync_status {
    pthread_mutex_t lock;
    sync_row_t *rows;
    int nrows;
    char **names; /* every name ever shown, freed with the status */
    int nnames;
    int cancel; /* set and read with __atomic builtins: read without the lock */
    int finished;
    unsigned version;
    sync_result_t res;
};

static const char *keep_name(sync_status_t *st, const char *name)
{
    char **n = realloc(st->names, sizeof(char *) * (st->nnames + 1));
    if (!n)
        return "";
    st->names = n;
    st->names[st->nnames] = xstrdup(name ? name : "");
    return st->names[st->nnames++];
}

static void add_row(sync_status_t *st, const char *name)
{
    sync_row_t *n = realloc(st->rows, sizeof(sync_row_t) * (st->nrows + 1));
    if (!n)
        return;
    st->rows = n;
    sync_row_t *r = &st->rows[st->nrows++];
    memset(r, 0, sizeof(*r));
    r->name = keep_name(st, name);
}

static void build_source_rows(sync_status_t *st)
{
    pthread_mutex_lock(&st->lock);
    st->nrows = 0;
    for (int i = 0; i < store_source_count(); i++)
        if (!store_source(i)->disabled) /* turned off: not checked */
            add_row(st, store_source(i)->name);
    st->version++;
    pthread_mutex_unlock(&st->lock);
}

sync_status_t *sync_status_new(void)
{
    sync_status_t *st = calloc(1, sizeof(*st));
    if (!st)
        return NULL;
    pthread_mutex_init(&st->lock, NULL);
    build_source_rows(st);
    return st;
}

void sync_status_free(sync_status_t *st)
{
    if (!st)
        return;
    pthread_mutex_destroy(&st->lock);
    for (int i = 0; i < st->nnames; i++)
        free(st->names[i]);
    free(st->names);
    free(st->rows);
    free(st);
}

unsigned sync_status_get(sync_status_t *st, sync_row_t **rows, int *nrows, int *finished, sync_result_t *res)
{
    pthread_mutex_lock(&st->lock);
    *rows = malloc(sizeof(sync_row_t) * (st->nrows ? st->nrows : 1));
    *nrows = *rows ? st->nrows : 0;
    if (*rows)
        memcpy(*rows, st->rows, sizeof(sync_row_t) * st->nrows);
    *finished = st->finished;
    if (res)
        *res = st->res;
    unsigned v = st->version;
    pthread_mutex_unlock(&st->lock);
    return v;
}

void sync_status_cancel(sync_status_t *st)
{
    pthread_mutex_lock(&st->lock);
    __atomic_store_n(&st->cancel, 1, __ATOMIC_RELAXED);
    st->version++;
    pthread_mutex_unlock(&st->lock);
}

void sync_status_set(sync_status_t *st, int row, sync_state_t state, int done, int ok, int total,
                     sync_error_t error)
{
    if (!st)
        return;
    pthread_mutex_lock(&st->lock);
    if (row >= 0 && row < st->nrows) {
        sync_row_t *r = &st->rows[row];
        r->state = state;
        r->done = done;
        r->ok = ok;
        r->total = total;
        r->error = error;
        st->version++;
    }
    pthread_mutex_unlock(&st->lock);
}

void sync_status_finish(sync_status_t *st, const sync_result_t *res)
{
    pthread_mutex_lock(&st->lock);
    st->finished = 1;
    if (res)
        st->res = *res;
    st->version++;
    pthread_mutex_unlock(&st->lock);
}

static int cancelled(const sync_status_t *st) { return st && __atomic_load_n(&st->cancel, __ATOMIC_RELAXED); }

/* ------------------------------------------------------------ check feeds */

void headlines_free(headlines_t *h)
{
    if (!h)
        return;
    for (int i = 0; i < h->n; i++) {
        headline_t *x = &h->items[i];
        free(x->source_url);
        free(x->source_name);
        free(x->title);
        free(x->link);
        free(x->content);
        free(x->summary);
        free(x->image_url);
    }
    free(h->items);
    for (int i = 0; i < h->nok; i++)
        free(h->ok_sources[i]);
    free(h->ok_sources);
    memset(h, 0, sizeof(*h));
}

static headline_t *headline_add(headlines_t *h)
{
    headline_t *n = realloc(h->items, sizeof(headline_t) * (size_t)(h->n + 1));
    if (!n)
        return NULL;
    h->items = n;
    headline_t *x = &h->items[h->n++];
    memset(x, 0, sizeof(*x));
    return x;
}

static void take(char **dst, char **src)
{
    *dst = *src;
    *src = NULL;
}

/* Reads one feed into out, publishing its state in line row. Returns the
 * number of headlines added, or -1 if the feed failed. */
static int check_source(const source_t *src, sync_status_t *st, int row, headlines_t *out, sync_state_t *final)
{
    sync_status_set(st, row, SS_FEED, 0, 0, 0, SE_NONE);
    http_resp_t r;
    if (net_get(src->url, FEED_MAX_BYTES, 45, 0, &r)) {
        if (r.error == NET_ERR_CANCELLED || cancelled(st)) {
            *final = SS_SKIPPED;
            sync_status_set(st, row, SS_SKIPPED, 0, 0, 0, SE_NONE);
        } else {
            *final = SS_FAILED;
            sync_status_set(st, row, SS_FAILED, 0, 0, 0, map_net_error(r.error));
        }
        return -1;
    }
    feed_t f;
    int rc = feed_parse(r.data, r.len, r.final_url ? r.final_url : src->url, &f);
    http_resp_free(&r);
    if (rc != 0 && f.nitems == 0) {
        feed_free(&f);
        *final = SS_FAILED;
        sync_status_set(st, row, SS_FAILED, 0, 0, 0, SE_INVALID_FEED);
        return -1;
    }
    char **ok = realloc(out->ok_sources, sizeof(char *) * (size_t)(out->nok + 1));
    if (ok) {
        out->ok_sources = ok;
        out->ok_sources[out->nok++] = xstrdup(src->url);
    }

    /* The newest items (feeds list them first): at most HEADLINES_PER_SOURCE,
     * or the source's maximum, so a download never goes over it. New ones
     * (not seen on a headlines page before) are listed first, each part in
     * feed order. */
    int cap = src->max_articles > 0 && src->max_articles < HEADLINES_PER_SOURCE ? src->max_articles
                                                                               : HEADLINES_PER_SOURCE;
    int order_n = f.nitems < cap ? f.nitems : cap;
    int first = out->n, added = 0, fresh = 0;
    int64_t now = (int64_t)time(NULL);
    int tick = store_suggest_mode() == SUGGEST_TICK;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < order_n; i++) {
            feed_item_t *it = &f.items[i];
            char id[17];
            item_id(it, src->url, id);
            int is_new = !store_seen(id);
            if (is_new != (pass == 0))
                continue;
            if (store_find_article(id) >= 0 || store_is_deleted(id)) /* saved, or deleted by the user */
                continue;
            int dup = 0;
            for (int j = first; j < out->n && !dup; j++)
                dup = strcmp(out->items[j].id, id) == 0; /* repeated in the feed */
            if (dup)
                continue;
            headline_t *x = headline_add(out);
            if (!x)
                break;
            memcpy(x->id, id, sizeof(x->id));
            x->source_url = xstrdup(src->url);
            x->source_name = xstrdup(src->name);
            if (it->title && *it->title)
                take(&x->title, &it->title);
            else
                x->title = xstrdup("");
            take(&x->link, &it->link);
            take(&x->content, &it->content);
            take(&x->summary, &it->summary);
            take(&x->image_url, &it->image_url);
            x->date = it->date && it->date <= now + 86400 ? it->date : 0;
            x->feed_pos = i;
            x->is_new = is_new;
            x->excluded = store_title_excluded(x->title);
            x->suggested = !x->excluded && store_title_suggested(x->title);
            x->picked = tick && x->suggested;
            added++;
            fresh += is_new;
        }
    }
    feed_free(&f);
    *final = added ? SS_HEADLINES : SS_NO_NEW;
    sync_status_set(st, row, *final, fresh, 0, added, SE_NONE);
    return added;
}

int sync_check(sync_status_t *st, headlines_t *out, sync_result_t *res)
{
    memset(res, 0, sizeof(*res));
    memset(out, 0, sizeof(*out));
    net_set_abort_flag(st ? &st->cancel : NULL);
    int total = store_enabled_source_count(), ok_any = 0, row = -1;
    for (int i = 0; i < store_source_count(); i++) {
        if (store_source(i)->disabled)
            continue;
        row++;
        if (cancelled(st)) {
            sync_status_set(st, row, SS_SKIPPED, 0, 0, 0, SE_NONE);
            res->skipped_sources++;
            continue;
        }
        sync_state_t final = SS_NO_NEW;
        int first = out->n;
        int n = check_source(store_source(i), st, row, out, &final);
        if (n > 0) {
            res->headlines += n;
            for (int k = first; k < out->n; k++)
                res->new_headlines += out->items[k].is_new;
        }
        switch (final) {
        case SS_FAILED: res->failed_sources++; break;
        case SS_SKIPPED: res->skipped_sources++; break;
        default: res->ok_sources++; ok_any = 1; break;
        }
    }
    res->cancelled = cancelled(st);
    net_set_abort_flag(NULL);
    if (st)
        sync_status_finish(st, res);
    return (total == 0 || ok_any) ? 0 : -1;
}

/* ------------------------------------------------------------ download */

/* Downloads one headline's page and pictures and saves it. Returns 1 if
 * saved completely, 0 if saved with something missing, -1 if not saved. */
/* Saves one headline with its text and pictures. Returns 1, 0 when some
 * part failed (the article is saved anyway), or -1. kept: its source was
 * deleted. need_text: nothing is saved without the full text (the feed's or
 * the page's). */
static int download_item(const headline_t *h, sync_status_t *st, int64_t now, int kept, int need_text)
{
    article_t a;
    memset(&a, 0, sizeof(a));
    memcpy(a.id, h->id, sizeof(a.id));
    a.kept = kept;
    int failed = 0;

    /* Fetch the page when the feed has no substantial full text. */
    char *content_txt = h->content ? html_to_text(h->content, strlen(h->content)) : NULL;
    int need_page = !content_txt || utf8_chars(content_txt) < FULL_CONTENT_MIN_CHARS;
    free(content_txt);
    char *page = NULL, *page_img = NULL, *page_url = NULL;
    size_t page_len = 0;
    if (need_page && h->link) {
        http_resp_t pr;
        if (net_get(h->link, PAGE_MAX_BYTES, 40, 0, &pr) == 0) {
            page = page_to_utf8(&pr, &page_len);
            page_url = xstrdup(pr.final_url ? pr.final_url : h->link);
            page_img = html_find_image(page, page_len, page_url);
            http_resp_free(&pr);
        } else {
            failed = 1;
        }
    }
    if (need_text && need_page && !page && !(h->content && *h->content))
        return -1;
    char **iurls = NULL;
    int ni = 0;
    char *body = article_text(h->title, h->content, h->summary, page, page_len, 1, h->link ? h->link : h->source_url,
                              page_url, &iurls, &ni);
    free(page);
    free(page_url);

    a.source_url = h->source_url;
    a.source_name = h->source_name;
    a.title = h->title ? h->title : (char *)"";
    a.link = h->link;
    a.summary = make_summary(body);
    /* The page's og:image is usually larger than the feed's thumbnail. */
    a.image_url = page_img ? page_img : h->image_url;
    a.date = h->date;
    a.fetched = now - h->feed_pos; /* keeps feed order for undated items */
    int img = fetch_image(a.id, a.image_url);
    if (img <= 0 && page_img && h->image_url)
        img = fetch_image(a.id, h->image_url);
    a.has_image = img > 0;
    if (img < 0)
        failed = 1;
    if (fetch_inline_images(a.id, &body, iurls, ni, &a.has_image, a.image_url, st) < 0)
        failed = 1;
    for (int k = 0; k < ni; k++)
        free(iurls[k]);
    free(iurls);
    int saved = store_add_article(&a, body) == 0;
    free(a.summary);
    free(page_img);
    free(body);
    return saved ? !failed : -1;
}

/* The sources with picked headlines, in order of first appearance. */
static int picked_sources(const headlines_t *hl, const char **urls, const char **names, int max)
{
    int n = 0;
    for (int i = 0; i < hl->n; i++) {
        if (!hl->items[i].picked)
            continue;
        int known = 0;
        for (int k = 0; k < n && !known; k++)
            known = !strcmp(urls[k], hl->items[i].source_url);
        if (!known && n < max) {
            urls[n] = hl->items[i].source_url;
            names[n] = hl->items[i].source_name;
            n++;
        }
    }
    return n;
}

#define MAX_DL_SOURCES 512

sync_status_t *sync_status_new_download(const headlines_t *hl)
{
    sync_status_t *st = calloc(1, sizeof(*st));
    if (!st)
        return NULL;
    pthread_mutex_init(&st->lock, NULL);
    static const char *urls[MAX_DL_SOURCES], *names[MAX_DL_SOURCES];
    int n = picked_sources(hl, urls, names, MAX_DL_SOURCES);
    pthread_mutex_lock(&st->lock);
    for (int i = 0; i < n; i++)
        add_row(st, names[i]);
    st->version++;
    pthread_mutex_unlock(&st->lock);
    return st;
}

int sync_download(sync_status_t *st, const headlines_t *hl, sync_result_t *res)
{
    memset(res, 0, sizeof(*res));
    net_set_abort_flag(st ? &st->cancel : NULL);
    const char **urls = calloc(MAX_DL_SOURCES, sizeof(char *)), **names = calloc(MAX_DL_SOURCES, sizeof(char *));
    int nsrc = urls && names ? picked_sources(hl, urls, names, MAX_DL_SOURCES) : 0, ok_any = 0;
    int64_t now = (int64_t)time(NULL);
    int suggested = 0;
    for (int row = 0; row < nsrc; row++) {
        int total = 0;
        for (int i = 0; i < hl->n; i++)
            total += hl->items[i].picked && !strcmp(hl->items[i].source_url, urls[row]);
        if (cancelled(st)) {
            sync_status_set(st, row, SS_SKIPPED, 0, 0, total, SE_NONE);
            res->skipped_sources++;
            continue;
        }
        sync_status_set(st, row, SS_ARTICLES, 0, 0, total, SE_NONE);
        int done = 0, ok = 0;
        for (int i = 0; i < hl->n && !cancelled(st); i++) {
            const headline_t *h = &hl->items[i];
            if (!h->picked || strcmp(h->source_url, urls[row]))
                continue;
            int r = download_item(h, st, now, 0, 0);
            if (r >= 0) {
                res->new_articles++;
                suggested += h->suggested;
            }
            done++;
            ok += r == 1;
            sync_status_set(st, row, SS_ARTICLES, done, ok, total, SE_NONE);
        }
        sync_state_t final;
        if (done < total && cancelled(st)) {
            final = SS_SKIPPED;
            res->skipped_sources++;
        } else if (ok == total) {
            final = SS_DONE;
            res->ok_sources++;
        } else {
            final = SS_PARTIAL;
            res->partial_sources++;
        }
        ok_any |= ok > 0 || done > 0;
        sync_status_set(st, row, final, done, ok, total, SE_NONE);
        /* Save as we go, so an interrupted download keeps what it fetched. */
        store_save_index();
    }
    free(urls);
    free(names);
    store_prune();
    store_save_index();
    stats_downloaded(res->new_articles, suggested, (time_t)now);
    stats_save();
    res->cancelled = cancelled(st);
    net_set_abort_flag(NULL);
    if (st)
        sync_status_finish(st, res);
    return (nsrc == 0 || ok_any) ? 0 : -1;
}

int sync_run(sync_status_t *st, sync_result_t *res)
{
    headlines_t hl;
    sync_result_t cr;
    int rc = sync_check(st, &hl, &cr);
    for (int i = 0; i < hl.n; i++)
        hl.items[i].picked = 1;
    int drc = sync_download(NULL, &hl, res);
    res->headlines = cr.headlines;
    res->new_headlines = cr.new_headlines;
    res->failed_sources += cr.failed_sources;
    res->skipped_sources += cr.skipped_sources;
    res->cancelled = cr.cancelled || res->cancelled;
    headlines_free(&hl);
    return rc == 0 && drc == 0 ? 0 : -1;
}

int sync_download_one(const char *id, const char *link, const char *title, const char *source_url,
                      const char *source_name, sync_error_t *err)
{
    sync_error_t e = SE_NONE;
    if (err)
        *err = SE_NONE;
    if (!id || strlen(id) != 16)
        return -1;
    if (store_find_article(id) >= 0)
        return 1;
    net_set_abort_flag(NULL);
    headline_t h;
    memset(&h, 0, sizeof(h));
    memcpy(h.id, id, sizeof(h.id));
    h.source_url = xstrdup(source_url ? source_url : "");
    h.source_name = xstrdup(source_name ? source_name : "");
    h.title = xstrdup(title ? title : "");
    h.link = link && *link ? xstrdup(link) : NULL;
    int src = store_source_index(source_url);
    /* Its feed, when the source is still there, may still have the item
     * with its full text, date and picture. */
    if (src >= 0) {
        http_resp_t r;
        if (net_get(source_url, FEED_MAX_BYTES, 45, 0, &r) == 0) {
            feed_t f;
            feed_parse(r.data, r.len, r.final_url ? r.final_url : source_url, &f);
            http_resp_free(&r);
            int64_t now = (int64_t)time(NULL);
            for (int i = 0; i < f.nitems; i++) {
                char iid[17];
                item_id(&f.items[i], source_url, iid);
                if (strcmp(iid, id))
                    continue;
                feed_item_t *it = &f.items[i];
                if (it->title && *it->title) {
                    free(h.title);
                    h.title = NULL;
                    take(&h.title, &it->title);
                }
                if (it->link) {
                    free(h.link);
                    h.link = NULL;
                    take(&h.link, &it->link);
                }
                take(&h.content, &it->content);
                take(&h.summary, &it->summary);
                take(&h.image_url, &it->image_url);
                h.date = it->date && it->date <= now + 86400 ? it->date : 0;
                break;
            }
            feed_free(&f);
        } else {
            e = map_net_error(r.error);
        }
    }
    int rc = -1;
    if (h.link || h.content) {
        rc = download_item(&h, NULL, (int64_t)time(NULL), src < 0, 1);
        if (rc < 0) {
            if (e == SE_NONE)
                e = SE_NOT_FOUND;
        } else {
            store_undelete(id); /* only once saved: else it stays deleted */
            store_save_index();
        }
    } else if (e == SE_NONE) {
        e = SE_NOT_FOUND;
    }
    if (rc < 0 && err)
        *err = e;
    free(h.source_url);
    free(h.source_name);
    free(h.title);
    free(h.link);
    free(h.content);
    free(h.summary);
    free(h.image_url);
    return rc;
}
