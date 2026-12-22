#include "sync.h"

#include "charset.h"
#include "feed.h"
#include "html.h"
#include "img.h"
#include "net.h"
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

int sync_import_ex(const char *url, sync_error_t *err)
{
    sync_error_t e = SE_NONE;
    int n = -1;
    const char *path = url_file_path(url);
    if (path) { /* a file on the reader: read it directly, no network */
        size_t len;
        char *txt = file_read(path, &len);
        if (!txt)
            e = SE_NOT_FOUND;
        else if (len > JSON_MAX_BYTES || (n = store_sync_imported(txt, len)) < 0)
            e = SE_INVALID_SOURCES;
        free(txt);
    } else {
        http_resp_t r;
        if (net_get(url, JSON_MAX_BYTES, 30, 0, &r)) {
            e = map_net_error(r.error);
        } else {
            n = store_sync_imported(r.data, r.len);
            if (n < 0)
                e = SE_INVALID_SOURCES;
            http_resp_free(&r);
        }
    }
    if (n >= 0)
        store_save_sources();
    if (err)
        *err = e;
    return n;
}

int sync_import(const char *url) { return sync_import_ex(url, NULL); }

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

char *sync_article_text(const char *title, const char *content_html, const char *summary_html,
                        const char *page_html, size_t page_len)
{
    char *content = content_html ? html_to_text(content_html, strlen(content_html)) : NULL;
    if (content && utf8_chars(content) >= FULL_CONTENT_MIN_CHARS) {
        drop_title(content, title);
        return content;
    }
    char *page = page_html ? html_extract_article(page_html, page_len) : NULL;
    char *summary = summary_html ? html_to_text(summary_html, strlen(summary_html)) : NULL;

    /* Pick the longest of: page text, feed content, summary. */
    char *best = NULL;
    char *cands[3] = {page, content, summary};
    for (int i = 0; i < 3; i++)
        if (cands[i] && (!best || utf8_chars(cands[i]) > utf8_chars(best)))
            best = cands[i];
    for (int i = 0; i < 3; i++)
        if (cands[i] != best)
            free(cands[i]);
    if (!best)
        return xstrdup("");
    drop_title(best, title);
    return best;
}

/* First ~2 lines of text for the list: whitespace collapsed, ~280 bytes. */
static char *make_summary(const char *text)
{
    char *s = xstrndup(text, strlen(text) < 600 ? strlen(text) : 600);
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

static void add_row(sync_status_t *st, const char *name, int is_import)
{
    sync_row_t *n = realloc(st->rows, sizeof(sync_row_t) * (st->nrows + 1));
    if (!n)
        return;
    st->rows = n;
    sync_row_t *r = &st->rows[st->nrows++];
    memset(r, 0, sizeof(*r));
    r->name = keep_name(st, name);
    r->is_import = is_import;
}

/* One line per source after the sources file line (the list may have
 * changed when the file was read). */
static void build_source_rows(sync_status_t *st)
{
    pthread_mutex_lock(&st->lock);
    st->nrows = st->nrows && st->rows[0].is_import ? 1 : 0;
    for (int i = 0; i < store_source_count(); i++)
        add_row(st, store_source(i)->name, 0);
    st->version++;
    pthread_mutex_unlock(&st->lock);
}

sync_status_t *sync_status_new(void)
{
    sync_status_t *st = calloc(1, sizeof(*st));
    if (!st)
        return NULL;
    pthread_mutex_init(&st->lock, NULL);
    if (store_import_url())
        add_row(st, NULL, 1);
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

/* ------------------------------------------------------------ refresh */

/* Downloads one source, publishing its progress in line row.
 * Returns the number of new articles, or -1 if the feed failed. */
static int refresh_source(const source_t *src, sync_status_t *st, int row, sync_state_t *final)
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

    /* Newest items first, at most the per-source limit; count the new ones
     * first so the line can show "0 of N". */
    int order_n = f.nitems < STORE_MAX_PER_SOURCE ? f.nitems : STORE_MAX_PER_SOURCE;
    char (*ids)[17] = calloc(order_n ? (size_t)order_n : 1, sizeof(*ids));
    int total = 0;
    for (int i = 0; ids && i < order_n; i++) {
        item_id(&f.items[i], src->url, ids[i]);
        int dup = store_find_article(ids[i]) >= 0 || store_is_deleted(ids[i]); /* stored, or deleted by the user */
        for (int j = 0; j < i && !dup; j++)
            dup = strcmp(ids[j], ids[i]) == 0; /* repeated in the feed */
        if (dup)
            ids[i][0] = 0;
        else
            total++;
    }
    if (!ids || total == 0) {
        free(ids);
        feed_free(&f);
        *final = SS_NO_NEW;
        sync_status_set(st, row, SS_NO_NEW, 0, 0, 0, SE_NONE);
        return 0;
    }
    sync_status_set(st, row, SS_ARTICLES, 0, 0, total, SE_NONE);

    int added = 0, done = 0, ok = 0;
    int64_t now = (int64_t)time(NULL);
    for (int i = 0; i < order_n && !cancelled(st); i++) {
        feed_item_t *it = &f.items[i];
        if (!ids[i][0])
            continue;
        article_t a;
        memset(&a, 0, sizeof(a));
        memcpy(a.id, ids[i], sizeof(a.id));
        int failed = 0;

        /* Fetch the page when the feed has no substantial full text. */
        char *content_txt = it->content ? html_to_text(it->content, strlen(it->content)) : NULL;
        int need_page = !content_txt || utf8_chars(content_txt) < FULL_CONTENT_MIN_CHARS;
        free(content_txt);
        char *page = NULL, *page_img = NULL;
        size_t page_len = 0;
        if (need_page && it->link) {
            http_resp_t pr;
            if (net_get(it->link, PAGE_MAX_BYTES, 40, 0, &pr) == 0) {
                page = page_to_utf8(&pr, &page_len);
                page_img = html_find_image(page, page_len, pr.final_url ? pr.final_url : it->link);
                http_resp_free(&pr);
            } else {
                failed = 1;
            }
        }
        char *body = sync_article_text(it->title, it->content, it->summary, page, page_len);
        free(page);

        a.source_url = src->url;
        a.source_name = src->name;
        a.title = it->title && *it->title ? it->title : (char *)"";
        a.link = it->link;
        a.summary = make_summary(body);
        /* The page's og:image is usually larger than the feed's thumbnail. */
        a.image_url = page_img ? page_img : it->image_url;
        a.date = it->date && it->date <= now + 86400 ? it->date : 0;
        a.fetched = now - i; /* keeps feed order for undated items */
        int img = fetch_image(a.id, a.image_url);
        if (img <= 0 && page_img && it->image_url)
            img = fetch_image(a.id, it->image_url);
        a.has_image = img > 0;
        if (img < 0)
            failed = 1;
        if (store_add_article(&a, body) == 0)
            added++;
        else
            failed = 1;
        free(a.summary);
        free(page_img);
        free(body);
        done++;
        ok += !failed;
        sync_status_set(st, row, SS_ARTICLES, done, ok, total, SE_NONE);
    }
    free(ids);
    feed_free(&f);
    if (done < total && cancelled(st))
        *final = SS_SKIPPED;
    else
        *final = ok == total ? SS_DONE : SS_PARTIAL;
    sync_status_set(st, row, *final, done, ok, total, SE_NONE);
    return added;
}

int sync_run(sync_status_t *st, sync_result_t *res)
{
    memset(res, 0, sizeof(*res));
    net_set_abort_flag(st ? &st->cancel : NULL);
    int row = 0;
    const char *imp = store_import_url();
    if (imp && st && st->nrows && st->rows[0].is_import) {
        if (!cancelled(st)) {
            sync_status_set(st, 0, SS_FEED, 0, 0, 0, SE_NONE);
            sync_error_t err;
            int n = sync_import_ex(imp, &err);
            res->import_status = n >= 0 ? 1 : -1;
            res->import_count = n;
            if (n >= 0)
                sync_status_set(st, 0, SS_DONE, n, n, n, SE_NONE);
            else if (cancelled(st))
                sync_status_set(st, 0, SS_SKIPPED, 0, 0, 0, SE_NONE);
            else
                sync_status_set(st, 0, SS_FAILED, 0, 0, 0, err);
            if (n >= 0)
                build_source_rows(st); /* the file may have added or removed sources */
        }
        row = 1;
    } else if (imp && !st) {
        int n = sync_import(imp);
        res->import_status = n >= 0 ? 1 : -1;
        res->import_count = n;
    }

    int total = store_source_count(), ok_any = 0;
    for (int i = 0; i < total; i++) {
        if (cancelled(st)) {
            sync_status_set(st, row + i, SS_SKIPPED, 0, 0, 0, SE_NONE);
            res->skipped_sources++;
            continue;
        }
        sync_state_t final = SS_DONE;
        int n = refresh_source(store_source(i), st, row + i, &final);
        if (n > 0)
            res->new_articles += n;
        switch (final) {
        case SS_FAILED: res->failed_sources++; break;
        case SS_SKIPPED: res->skipped_sources++; break;
        case SS_PARTIAL: res->partial_sources++; ok_any = 1; break;
        default: res->ok_sources++; ok_any = 1; break;
        }
        /* Save as we go, so an interrupted refresh keeps what it fetched. */
        store_save_index();
    }
    if (imp && st && row == 1 && cancelled(st) && res->import_status == 0)
        sync_status_set(st, 0, SS_SKIPPED, 0, 0, 0, SE_NONE);
    store_prune(STORE_MAX_PER_SOURCE);
    store_save_index();
    res->cancelled = cancelled(st);
    net_set_abort_flag(NULL);
    if (st)
        sync_status_finish(st, res);
    return (total == 0 || ok_any || res->import_status == 1) ? 0 : -1;
}
