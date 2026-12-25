/* update_cli: runs the in-app update against a release server.
 *
 *   update_cli <releases-base-url> <applications-dir> [current-version]
 *
 * Prints "check: <result> <version>" then "install: <result>" and exits with
 * the install result (or the check result when nothing is installed). Used
 * with a local http.server serving a fake release tree; see docs/releasing.md. */
#include "net.h"
#include "update.h"

#include <stdio.h>
#include <stdlib.h>

static const char *name(update_result_t r)
{
    switch (r) {
    case UPD_OK: return "ok";
    case UPD_LATEST: return "latest";
    case UPD_NO_SERVER: return "no-server";
    case UPD_BAD_RELEASE: return "bad-release";
    case UPD_WRITE_FAILED: return "write-failed";
    }
    return "?";
}

static void progress(update_phase_t phase, long done, long total, int file, int files, void *ud)
{
    (void)ud;
    static long last = -1;
    if (phase == UPD_PHASE_DOWNLOAD && done != total && done != 0 && done - last < 65536)
        return; /* keep the output short */
    last = done;
    printf("%s: %ld/%ld (file %d of %d)\n", phase == UPD_PHASE_DOWNLOAD ? "download" : "install", done, total,
           file, files);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <releases-base-url> <applications-dir> [current-version]\n", argv[0]);
        return 2;
    }
    net_init(getenv("CA_FILE"));
    update_set_base_url(argv[1]);
    update_info_t u;
    update_result_t r = update_check(argc > 3 ? argv[3] : NULL, &u);
    printf("check: %s %s\n", name(r), r == UPD_OK ? u.version : "");
    if (r != UPD_OK) {
        update_set_base_url(NULL);
        net_shutdown();
        return (int)r;
    }
    printf("notes: %s\n", u.notes);
    r = update_install(&u, argv[2], progress, NULL, NULL);
    printf("install: %s\n", name(r));
    update_info_free(&u);
    update_set_base_url(NULL);
    net_shutdown();
    return (int)r;
}
