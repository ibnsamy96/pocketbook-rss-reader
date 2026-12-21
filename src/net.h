/* net: HTTP(S) downloads with libcurl, and Wi-Fi connection on the device. */
#ifndef NET_H
#define NET_H

#include <stddef.h>

typedef struct {
    char *data;  /* body, NUL-terminated (may contain NULs for binary data) */
    size_t len;
    long status; /* HTTP status */
    char charset[32]; /* from the Content-Type header, may be empty */
    char *final_url;  /* after redirects */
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

/* Percent-encodes spaces and non-ASCII bytes (IRIs) so curl accepts the URL. */
char *net_escape_url(const char *url);

#endif
