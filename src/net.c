#include "net.h"

#include "i18n.h"

#include "util.h"
#include "version.h"

#include <ctype.h>
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef PB_DEVICE
#include <inkview.h>
#endif

#define USER_AGENT "Mozilla/5.0 (Linux; PocketBook) Al-Saheefa/" APP_VERSION

static CURL *curl;
static char *ca_path;
static int tls_nss; /* curl uses NSS: trust its built-in roots (libnssckbi) */
static const int *abort_flag;

void net_set_abort_flag(const int *flag) { abort_flag = flag; }

static void (*progress_fn)(size_t got, void *ud);
static void *progress_ud;

void net_set_progress(void (*fn)(size_t got, void *ud), void *ud)
{
    progress_fn = fn;
    progress_ud = ud;
}

static int aborted(void) { return abort_flag && __atomic_load_n(abort_flag, __ATOMIC_RELAXED); }

static int on_progress(void *ud, curl_off_t dt, curl_off_t dn, curl_off_t ut, curl_off_t un)
{
    (void)ud; (void)dt; (void)dn; (void)ut; (void)un;
    return aborted(); /* non-zero aborts the transfer */
}

static net_error_t classify(CURLcode rc, long status, int too_big)
{
    if (rc == CURLE_ABORTED_BY_CALLBACK || aborted())
        return NET_ERR_CANCELLED;
    if (rc == CURLE_COULDNT_RESOLVE_HOST || rc == CURLE_COULDNT_RESOLVE_PROXY || rc == CURLE_COULDNT_CONNECT)
        return NET_ERR_NO_INTERNET;
    if (rc == CURLE_OPERATION_TIMEDOUT)
        return NET_ERR_TIMEOUT;
    if (rc == CURLE_OK && !too_big) {
        if (status == 404 || status == 410)
            return NET_ERR_NOT_FOUND;
        if (status >= 500 && status <= 599)
            return NET_ERR_SERVER;
    }
    return NET_ERR_OTHER;
}

int net_init(const char *ca_file)
{
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return -1;
    curl = curl_easy_init(); /* one handle, so connections are reused */
    if (!curl)
        return -1;
    if (ca_file && file_exists(ca_file))
        ca_path = xstrdup(ca_file);
    /* The PocketBook SDK's libcurl is built with NSS, which cannot read PEM
     * bundles without libnsspem; it trusts NSS's built-in root store instead. */
    const curl_version_info_data *v = curl_version_info(CURLVERSION_NOW);
    tls_nss = v && v->ssl_version && strncmp(v->ssl_version, "NSS", 3) == 0;
    return 0;
}

void net_shutdown(void)
{
    if (curl)
        curl_easy_cleanup(curl);
    curl = NULL;
    free(ca_path);
    ca_path = NULL;
    curl_global_cleanup();
}

int net_connect(void)
{
#ifdef PB_DEVICE
    if (QueryNetwork() & NET_CONNECTED)
        return 0;
    int rc = NetConnect2(NULL, 1);
    return (rc == NET_OK && (QueryNetwork() & NET_CONNECTED)) ? 0 : -1;
#else
    return 0;
#endif
}

char *net_escape_url(const char *url)
{
    strbuf b;
    sb_init(&b);
    for (const unsigned char *p = (const unsigned char *)url; *p; p++) {
        if (*p > 0x7E || *p <= 0x20 || *p == '"' || *p == '<' || *p == '>' || *p == '\\' || *p == '^' ||
            *p == '`' || *p == '{' || *p == '|' || *p == '}') {
            char esc[4];
            snprintf(esc, sizeof(esc), "%%%02X", *p);
            sb_puts(&b, esc);
        } else {
            sb_putc(&b, (char)*p);
        }
    }
    return sb_take(&b);
}

typedef struct {
    strbuf body;
    size_t max;
    int too_big;
    char charset[32];
} xfer_t;

static size_t on_data(char *ptr, size_t size, size_t nmemb, void *ud)
{
    xfer_t *x = ud;
    size_t n = size * nmemb;
    if (x->body.len + n > x->max) {
        x->too_big = 1;
        return 0; /* aborts the transfer */
    }
    sb_append(&x->body, ptr, n);
    if (progress_fn)
        progress_fn(x->body.len, progress_ud);
    return n;
}

static size_t on_header(char *ptr, size_t size, size_t nmemb, void *ud)
{
    xfer_t *x = ud;
    size_t n = size * nmemb;
    if (n > 13 && str_starts_with_ci(ptr, "content-type:")) {
        char line[256];
        size_t l = n < sizeof(line) - 1 ? n : sizeof(line) - 1;
        memcpy(line, ptr, l);
        line[l] = 0;
        for (char *c = line; *c; c++)
            *c = (char)tolower((unsigned char)*c);
        char *cs = strstr(line, "charset=");
        if (cs) {
            cs += 8;
            while (*cs == '"' || *cs == '\'' || *cs == ' ')
                cs++;
            size_t k = 0;
            while (cs[k] && (isalnum((unsigned char)cs[k]) || cs[k] == '-' || cs[k] == '_') &&
                   k + 1 < sizeof(x->charset)) {
                x->charset[k] = cs[k];
                k++;
            }
            x->charset[k] = 0;
        }
    }
    return n;
}

/* url without a "user:password@" part, for the log (copied into debug reports). */
static const char *loggable_url(const char *url, char *buf, size_t n)
{
    const char *host = strstr(url, "://");
    if (!host)
        return url;
    host += 3;
    const char *end = host + strcspn(host, "/?#");
    const char *at = memchr(host, '@', (size_t)(end - host));
    if (!at)
        return url;
    snprintf(buf, n, "%.*s%s", (int)(host - url), url, at + 1);
    return buf;
}

int net_get(const char *url, size_t max_bytes, int timeout_s, int kind_image, http_resp_t *out)
{
    memset(out, 0, sizeof(*out));
    out->error = NET_ERR_OTHER;
    if (!curl || !url_is_valid(url))
        return -1;
    if (aborted()) {
        out->error = NET_ERR_CANCELLED;
        return -1;
    }
    char *u = net_escape_url(url);
    xfer_t x;
    memset(&x, 0, sizeof(x));
    sb_init(&x.body);
    x.max = max_bytes;

    char errbuf[CURL_ERROR_SIZE] = "";
    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errbuf);
    if (getenv("PBRSS_CURL_VERBOSE"))
        curl_easy_setopt(curl, CURLOPT_VERBOSE, 1L);
    curl_easy_setopt(curl, CURLOPT_URL, u);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, USER_AGENT);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, ""); /* gzip/deflate if supported */
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, (long)timeout_s);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 64L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, on_data);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &x);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, on_header);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &x);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, on_progress);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    if (tls_nss) {
        curl_easy_setopt(curl, CURLOPT_CAINFO, NULL);
        curl_easy_setopt(curl, CURLOPT_CAPATH, NULL);
    } else if (ca_path) {
        curl_easy_setopt(curl, CURLOPT_CAINFO, ca_path);
    }
    struct curl_slist *hdrs = NULL;
    hdrs = curl_slist_append(hdrs, kind_image ? "Accept: image/jpeg,image/png,image/gif;q=0.8,*/*;q=0.1"
                                              : "Accept: application/rss+xml,application/atom+xml,"
                                                "application/xml,text/xml,text/html;q=0.9,*/*;q=0.8");
    /* Sites with several languages send the one the app is in. */
    hdrs = curl_slist_append(hdrs, i18n_lang() == LANG_AR ? "Accept-Language: ar,en;q=0.8"
                                                           : "Accept-Language: en,ar;q=0.8");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);

    CURLcode rc = curl_easy_perform(curl);
    if ((rc == CURLE_OPERATION_TIMEDOUT || rc == CURLE_RECV_ERROR || rc == CURLE_SEND_ERROR ||
         rc == CURLE_GOT_NOTHING) && !x.too_big && !aborted()) {
        /* A stale reused connection is the usual cause: retry once, fresh. */
        sb_free(&x.body);
        x.charset[0] = 0;
        if (progress_fn)
            progress_fn(0, progress_ud);
        curl_easy_setopt(curl, CURLOPT_FRESH_CONNECT, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, (long)(timeout_s / 2 > 10 ? timeout_s / 2 : 10));
        rc = curl_easy_perform(curl);
    }
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &out->status);
    char *eff = NULL;
    curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &eff);
    out->final_url = xstrdup(eff ? eff : url);
    curl_slist_free_all(hdrs);
    free(u);

    if (rc != CURLE_OK || x.too_big || out->status < 200 || out->status >= 300) {
        if (rc != CURLE_OK && !x.too_big) {
            char lb[2048];
            fprintf(stderr, "net: %s: curl %d %s (%s)\n", loggable_url(url, lb, sizeof(lb)), (int)rc,
                    curl_easy_strerror(rc), errbuf);
        }
        out->error = classify(rc, out->status, x.too_big);
        sb_free(&x.body);
        free(out->final_url);
        out->final_url = NULL;
        return -1;
    }
    out->error = NET_OK;
    out->len = x.body.len;
    out->data = sb_take(&x.body);
    memcpy(out->charset, x.charset, sizeof(out->charset));
    return 0;
}

void http_resp_free(http_resp_t *r)
{
    free(r->data);
    free(r->final_url);
    memset(r, 0, sizeof(*r));
}
