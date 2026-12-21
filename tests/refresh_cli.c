/* Host tool: runs a real refresh into a data folder.
 * Usage: refresh_cli <data_dir> [--import URL] [--add NAME URL]... */
#include "img.h"
#include "net.h"
#include "store.h"
#include "sync.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int progress(int done, int total, const char *label, void *ud)
{
    (void)ud;
    printf("[%d/%d] %s\n", done, total, label ? label : "(sources file)");
    fflush(stdout);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: %s <data_dir> [--import URL] [--add NAME URL]...\n", argv[0]);
        return 2;
    }
    if (store_init(argv[1]) || net_init("assets/cacert.pem"))
        return 1;
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--import") == 0 && i + 1 < argc) {
            store_set_import_url(argv[++i]);
            store_save_settings();
        } else if (strcmp(argv[i], "--add") == 0 && i + 2 < argc) {
            printf("add %s: %d\n", argv[i + 1], store_add_source(argv[i + 1], argv[i + 2], 0));
            i += 2;
        }
    }
    store_save_sources();
    time_t t0 = time(NULL);
    sync_result_t r;
    int rc = sync_refresh(progress, NULL, &r);
    printf("rc=%d new=%d failed=%d import=%d (%d) in %lds; total articles=%d sources=%d\n", rc, r.new_articles,
           r.failed_sources, r.import_status, r.import_count, (long)(time(NULL) - t0), store_article_count(),
           store_source_count());
    int with_img = 0;
    for (int i = 0; i < store_article_count(); i++)
        with_img += store_article(i)->has_image;
    printf("articles with images: %d\n", with_img);
    for (int i = 0; i < store_article_count() && i < 5; i++) {
        const article_t *a = store_article(i);
        char *body = store_load_body(a->id);
        printf("- %s | %s | img=%d | body=%zu bytes\n  %s\n", a->source_name, a->title, a->has_image,
               body ? strlen(body) : 0, a->summary);
        free(body);
    }
    net_shutdown();
    store_shutdown();
    return rc ? 1 : 0;
}
