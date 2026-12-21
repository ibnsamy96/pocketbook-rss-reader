/* Host tool: parses a feed file and prints what the app would store.
 * Usage: feed_dump <feed.xml> [base_url] */
#include "feed.h"
#include "html.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <feed.xml> [base_url]\n", argv[0]);
        return 2;
    }
    size_t len;
    char *data = file_read(argv[1], &len);
    if (!data) {
        perror(argv[1]);
        return 1;
    }
    feed_t f;
    int rc = feed_parse(data, len, argc > 2 ? argv[2] : "https://example.com/", &f);
    printf("rc=%d title=[%s] items=%d\n", rc, f.title ? f.title : "", f.nitems);
    for (int i = 0; i < f.nitems && i < 4; i++) {
        feed_item_t *it = &f.items[i];
        time_t t = (time_t)it->date;
        char ds[32] = "-";
        if (t)
            strftime(ds, sizeof(ds), "%Y-%m-%d %H:%M", gmtime(&t));
        const char *html = it->content ? it->content : it->summary;
        char *txt = html ? html_to_text(html, strlen(html)) : xstrdup("");
        utf8_truncate(txt, 240);
        printf("--- [%d] %s\n  date: %s\n  link: %s\n  image: %s\n  content: %zu bytes, summary: %zu bytes\n"
               "  text: %s\n",
               i, it->title, ds, it->link ? it->link : "-", it->image_url ? it->image_url : "-",
               it->content ? strlen(it->content) : 0, it->summary ? strlen(it->summary) : 0, txt);
        free(txt);
    }
    feed_free(&f);
    free(data);
    return rc ? 1 : 0;
}
