/* feed: RSS 2.0, RSS 1.0 (RDF) and Atom parsing with expat. */
#ifndef FEED_H
#define FEED_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    char *title;     /* plain text */
    char *link;      /* absolute URL or NULL */
    char *guid;      /* id/guid or NULL */
    char *content;   /* full HTML content (content:encoded / Atom content) or NULL */
    char *summary;   /* description / Atom summary (HTML) or NULL */
    char *image_url; /* best image candidate or NULL */
    int64_t date;    /* UTC seconds, 0 if unknown */
} feed_item_t;

typedef struct {
    char *title;
    feed_item_t *items;
    int nitems;
} feed_t;

/* Parses a feed document. base_url resolves relative links. Items parsed
 * before an XML error are kept. Returns 0 if at least the root element was
 * recognized as a feed, -1 otherwise. */
int feed_parse(const char *data, size_t len, const char *base_url, feed_t *out);
void feed_free(feed_t *f);

/* Parses RFC 822 (RSS) and ISO 8601 (Atom) dates to UTC seconds; 0 on failure. */
int64_t feed_parse_date(const char *s);

#endif
