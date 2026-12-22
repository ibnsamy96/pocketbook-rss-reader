/* net: HTTP(S) downloads with libcurl, and Wi-Fi connection on the device. */
#ifndef NET_H
#define NET_H

#include <stddef.h>

/* Why a download failed. */
typedef enum {
    NET_OK = 0,
    NET_ERR_NO_INTERNET, /* host not found or no connection */
    NET_ERR_TIMEOUT,
    NET_ERR_NOT_FOUND,   /* HTTP 404 or 410 */
    NET_ERR_SERVER,      /* HTTP 5xx */
    NET_ERR_CANCELLED,   /* stopped by net_set_abort_flag */
    NET_ERR_OTHER,
} net_error_t;

typedef struct {
    char *data;  /* body, NUL-terminated (may contain NULs for binary data) */
    size_t len;
    long status; /* HTTP status */
    char charset[32]; /* from the Content-Type header, may be empty */
    char *final_url;  /* after redirects */
    net_error_t error; /* set when net_get fails */
} http_resp_t;

/* ca_file: PEM bundle for HTTPS verification (NULL = libcurl default). */
int net_init(const char *ca_file);
void net_shutdown(void);

/* Makes sure the device is online, turning Wi-Fi on and connecting to a
 * known network if needed (shows the system's connection dialog).
 * Returns 0 when connected. Always 0 on the host. */
int net_connect(void);

/* Downloads url. Fails (returns -1) on network errors, non-2xx status or
 * when the body exceeds max_bytes. kind_image asks servers for JPEG/PNG. */
int net_get(const char *url, size_t max_bytes, int timeout_s, int kind_image, http_resp_t *out);
void http_resp_free(http_resp_t *r);

/* While *flag is non-zero, downloads in progress stop at once and new ones
 * fail with NET_ERR_CANCELLED. The flag is read atomically, so another
 * thread may set it (with __atomic_store_n). NULL turns this off. */
void net_set_abort_flag(const int *flag);

/* While set, fn is called as body bytes arrive with the bytes received so
 * far in the current download (it restarts at 0 if the download is retried).
 * NULL turns this off. */
void net_set_progress(void (*fn)(size_t got, void *ud), void *ud);

/* Percent-encodes spaces and non-ASCII bytes (IRIs) so curl accepts the URL. */
char *net_escape_url(const char *url);

#endif
