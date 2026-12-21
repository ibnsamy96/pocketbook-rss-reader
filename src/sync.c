#include "sync.h"

#include "charset.h"
#include "feed.h"
#include "html.h"
#include "img.h"
#include "net.h"
#include "store.h"
#include "util.h"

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

int sync_import(const char *url)
{
    int n;
    const char *path = url_file_path(url);
    if (path) { /* a file on the reader: read it directly, no network */
        size_t len;
        char *txt = file_read(path, &len);
        if (!txt || len > JSON_MAX_BYTES) {
            free(txt);
            return -1;
        }
        n = store_sync_imported(txt, len);
        free(txt);
    } else {
        http_resp_t r;
        if (net_get(url, JSON_MAX_BYTES, 30, 0, &r))
            return -1;
        n = store_sync_imported(r.data, r.len);
        http_resp_free(&r);
    }
    if (n >= 0)
        store_save_sources();
    return n;
}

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

static int fetch_image(const char *id, const char *url)
{
    if (!url)
        return 0;
    http_resp_t r;
    if (net_get(url, IMAGE_MAX_BYTES, 40, 1, &r))
        return 0;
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

/* Downloads one source. Returns the number of new articles, or -1. */
static int refresh_source(const source_t *src)
{
    http_resp_t r;
    if (net_get(src->url, FEED_MAX_BYTES, 45, 0, &r))
        return -1;
    feed_t f;
    int rc = feed_parse(r.data, r.len, r.final_url ? r.final_url : src->url, &f);
    http_resp_free(&r);
    if (rc != 0 && f.nitems == 0) {
        feed_free(&f);
        return -1;
    }

    /* Newest items first, at most the per-source limit. */
    int order_n = f.nitems < STORE_MAX_PER_SOURCE ? f.nitems : STORE_MAX_PER_SOURCE;
    int added = 0;
    int64_t now = (int64_t)time(NULL);
    for (int i = 0; i < order_n; i++) {
        feed_item_t *it = &f.items[i];
        article_t a;
        memset(&a, 0, sizeof(a));
        item_id(it, src->url, a.id);
        if (store_find_article(a.id) >= 0)
            continue;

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
        a.has_image = fetch_image(a.id, a.image_url);
        if (!a.has_image && page_img && it->image_url)
            a.has_image = fetch_image(a.id, it->image_url);
        if (store_add_article(&a, body) == 0)
            added++;
        free(a.summary);
        free(page_img);
        free(body);
    }
    feed_free(&f);
    return added;
}

int sync_refresh(sync_progress_fn progress, void *ud, sync_result_t *res)
{
    memset(res, 0, sizeof(*res));
    const char *imp = store_import_url();
    if (imp) {
        if (progress && progress(0, store_source_count(), NULL, ud))
            return 0;
        int n = sync_import(imp);
        res->import_status = n >= 0 ? 1 : -1;
        res->import_count = n;
    }

    int total = store_source_count(), ok_any = 0;
    for (int i = 0; i < total; i++) {
        const source_t *src = store_source(i);
        if (progress && progress(i, total, src->name, ud))
            break;
        int n = refresh_source(src);
        if (n < 0) {
            res->failed_sources++;
        } else {
            ok_any = 1;
            res->new_articles += n;
        }
        /* Save as we go, so an interrupted refresh keeps what it fetched. */
        store_save_index();
    }
    if (progress)
        progress(total, total, NULL, ud);
    store_prune(STORE_MAX_PER_SOURCE);
    store_save_index();
    return (total == 0 || ok_any || res->import_status == 1) ? 0 : -1;
}
