#include "update.h"

#include "cJSON.h"
#include "datafiles.h"
#include "net.h"
#include "sha256.h"
#include "util.h"
#include "version.h"

#include "obsolete_files.h"

#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_MANIFEST (64 * 1024)
#define MAX_FILE (32L * 1024 * 1024)
#define MAX_FILES 64

static char *base_override;

void update_set_base_url(const char *url)
{
    free(base_override);
    base_override = url ? xstrdup(url) : NULL;
}

static const char *base_url(void) { return base_override ? base_override : UPDATE_BASE_URL; }

/* ------------------------------------------------------------ versions */

int version_valid(const char *v)
{
    if (!v || !*v || strlen(v) > 20)
        return 0;
    int parts = 1, digits = 0;
    for (const char *p = v; *p; p++) {
        if (*p >= '0' && *p <= '9') {
            digits++;
        } else if (*p == '.' && digits > 0) {
            parts++;
            digits = 0;
        } else {
            return 0;
        }
    }
    return digits > 0 && parts == 3;
}

int version_cmp(const char *a, const char *b)
{
    for (int i = 0; i < 3; i++) {
        long x = a ? strtol(a, (char **)&a, 10) : 0;
        long y = b ? strtol(b, (char **)&b, 10) : 0;
        if (x != y)
            return x < y ? -1 : 1;
        if (a && *a == '.')
            a++;
        if (b && *b == '.')
            b++;
    }
    return 0;
}

/* ------------------------------------------------------------ manifest */

int update_path_ok(const char *p)
{
    if (!p || !*p || p[0] == '/' || strlen(p) > 200)
        return 0;
    if (strstr(p, "..") || strchr(p, '\\'))
        return 0;
    for (const unsigned char *s = (const unsigned char *)p; *s; s++)
        if (*s < 0x20 || *s == 0x7F)
            return 0;
    if (!strcmp(p, "rssreader.app") || !strcmp(p, "rssreader-debug.app"))
        return 1;
    return !strncmp(p, "rssreader/", 10) && p[10] && p[strlen(p) - 1] != '/';
}

int update_remove_path_ok(const char *p)
{
    if (!p || !*p)
        return 0;
    size_t n = strlen(p);
    char tmp[256];
    if (n >= sizeof(tmp))
        return 0;
    memcpy(tmp, p, n + 1);
    if (tmp[n - 1] == '/') /* a folder: check its name as a path */
        tmp[n - 1] = 0;
    if (!update_path_ok(tmp))
        return 0;
    /* The user's data (datafiles.h) is never removed. */
    if (strncmp(tmp, "rssreader/", 10) == 0) {
        const char *rest = tmp + 10;
        if (!strchr(rest, '/') && data_file_name(rest))
            return 0;
        for (size_t i = 0; i < sizeof(data_folders) / sizeof(data_folders[0]); i++) {
            size_t k = strlen(data_folders[i]);
            if (!strncmp(rest, data_folders[i], k) && (rest[k] == 0 || rest[k] == '/'))
                return 0;
        }
    }
    return 1;
}

int update_remove_paths(const char *apps_dir, const char *const *paths, int n)
{
    int removed = 0;
    for (int i = 0; i < n; i++) {
        if (!update_remove_path_ok(paths[i]))
            continue;
        char p[1200];
        snprintf(p, sizeof(p), "%s/%s", apps_dir, paths[i]);
        size_t len = strlen(p);
        if (p[len - 1] == '/') {
            p[len - 1] = 0;
            removed += rmdir(p) == 0; /* only when empty */
        } else {
            removed += unlink(p) == 0;
        }
    }
    return removed;
}

/* One leftover of an interrupted update: "<x>.new" is deleted; "<x>.old" is
 * put back when <x> is missing (the power went off between the two renames
 * of a file), otherwise deleted. */
static int clean_leftover(const char *dir, const char *name)
{
    size_t n = strlen(name);
    if (n < 5 || (strcmp(name + n - 4, ".new") && strcmp(name + n - 4, ".old")))
        return 0;
    char p[1200], target[1200];
    snprintf(p, sizeof(p), "%s/%s", dir, name);
    if (!strcmp(name + n - 4, ".old")) {
        snprintf(target, sizeof(target), "%s/%.*s", dir, (int)(n - 4), name);
        struct stat st;
        if (stat(target, &st) != 0)
            return rename(p, target) == 0;
    }
    return unlink(p) == 0;
}

/* The update's own files only: the app folder's two programs and the files
 * inside rssreader/, but not the user's articles and pictures. */
static int clean_dir(const char *dir, int depth)
{
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || !strcmp(e->d_name, "articles") || !strcmp(e->d_name, "images"))
            continue;
        char p[1200];
        snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0)
            continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 3)
                n += clean_dir(p, depth + 1);
        } else {
            n += clean_leftover(dir, e->d_name);
        }
    }
    closedir(d);
    return n;
}

int update_clean_leftovers(const char *apps_dir)
{
    static const char *const top[] = {"rssreader.app.new", "rssreader.app.old", "rssreader-debug.app.new",
                                      "rssreader-debug.app.old"};
    int n = 0;
    for (int i = 0; i < (int)(sizeof(top) / sizeof(top[0])); i++) {
        char p[1200];
        snprintf(p, sizeof(p), "%s/%s", apps_dir, top[i]);
        if (file_exists(p))
            n += clean_leftover(apps_dir, top[i]);
    }
    char dir[1200];
    snprintf(dir, sizeof(dir), "%s/rssreader", apps_dir);
    return n + clean_dir(dir, 0);
}

int update_remove_obsolete(const char *apps_dir)
{
    update_clean_leftovers(apps_dir);
    return update_remove_paths(apps_dir, obsolete_files, (int)(sizeof(obsolete_files) / sizeof(obsolete_files[0])));
}

static int asset_ok(const char *a)
{
    if (!a || !*a || strlen(a) > 100)
        return 0;
    for (const char *s = a; *s; s++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || strchr("._-", *s)))
            return 0;
    return a[0] != '.';
}

static int hex64(const char *s)
{
    if (!s || strlen(s) != 64)
        return 0;
    for (; *s; s++)
        if (!((*s >= '0' && *s <= '9') || (*s >= 'a' && *s <= 'f')))
            return 0;
    return 1;
}

void update_info_free(update_info_t *u)
{
    if (!u)
        return;
    for (int i = 0; i < u->nfiles; i++) {
        free(u->files[i].asset);
        free(u->files[i].path);
    }
    free(u->files);
    for (int i = 0; i < u->nremove; i++)
        free(u->remove[i]);
    free(u->remove);
    free(u->notes);
    memset(u, 0, sizeof(*u));
}

int update_parse(const char *json, size_t len, update_info_t *out)
{
    memset(out, 0, sizeof(*out));
    cJSON *root = cJSON_ParseWithLength(json, len);
    if (!root)
        return -1;
    int rc = -1;
    const char *ver = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "version"));
    const char *notes = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(root, "notes"));
    cJSON *files = cJSON_GetObjectItemCaseSensitive(root, "files");
    int n = cJSON_IsArray(files) ? cJSON_GetArraySize(files) : 0;
    if (!version_valid(ver) || n <= 0 || n > MAX_FILES)
        goto done;
    snprintf(out->version, sizeof(out->version), "%s", ver);
    out->notes = xstrdup(notes ? notes : "");
    out->files = calloc((size_t)n, sizeof(update_file_t));
    if (!out->files)
        goto done;
    int has_app = 0;
    cJSON *f;
    cJSON_ArrayForEach(f, files)
    {
        const char *asset = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(f, "asset"));
        const char *path = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(f, "path"));
        const char *sha = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(f, "sha256"));
        cJSON *size = cJSON_GetObjectItemCaseSensitive(f, "size");
        if (!asset_ok(asset) || !update_path_ok(path) || !hex64(sha) || !cJSON_IsNumber(size) ||
            size->valuedouble < 0 || size->valuedouble > MAX_FILE)
            goto done;
        for (int i = 0; i < out->nfiles; i++)
            if (!strcmp(out->files[i].path, path))
                goto done; /* the same file twice */
        update_file_t *uf = &out->files[out->nfiles++];
        uf->asset = xstrdup(asset);
        uf->path = xstrdup(path);
        uf->size = (long)size->valuedouble;
        snprintf(uf->sha256, sizeof(uf->sha256), "%s", sha);
        uf->optional = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(f, "optional")) && strcmp(path, "rssreader.app");
        if (!strcmp(path, "rssreader.app"))
            has_app = 1;
    }
    if (!has_app)
        goto done;
    cJSON *rm = cJSON_GetObjectItemCaseSensitive(root, "remove");
    if (rm) {
        int nr = cJSON_IsArray(rm) ? cJSON_GetArraySize(rm) : -1;
        if (nr < 0 || nr > MAX_FILES)
            goto done;
        out->remove = calloc(nr ? (size_t)nr : 1, sizeof(char *));
        if (!out->remove)
            goto done;
        cJSON *e;
        cJSON_ArrayForEach(e, rm)
        {
            const char *p = cJSON_GetStringValue(e);
            if (!update_remove_path_ok(p))
                goto done;
            for (int i = 0; i < out->nfiles; i++)
                if (!strcmp(out->files[i].path, p))
                    goto done; /* deleting a file the update installs */
            out->remove[out->nremove++] = xstrdup(p);
        }
    }
    rc = 0;
done:
    cJSON_Delete(root);
    if (rc)
        update_info_free(out);
    return rc;
}

/* ------------------------------------------------------------ check */

update_result_t update_check(const char *current, update_info_t *out)
{
    memset(out, 0, sizeof(*out));
    char url[1024];
    snprintf(url, sizeof(url), "%s/latest/download/update.json", base_url());
    http_resp_t r;
    if (net_get(url, MAX_MANIFEST, 30, 0, &r)) {
        http_resp_free(&r);
        return UPD_NO_SERVER;
    }
    int bad = update_parse(r.data, r.len, out);
    http_resp_free(&r);
    if (bad)
        return UPD_BAD_RELEASE;
    if (version_cmp(out->version, current ? current : APP_VERSION) <= 0) {
        update_info_free(out);
        return UPD_LATEST;
    }
    return UPD_OK;
}

/* ------------------------------------------------------------ install */

static void target_path(const char *apps_dir, const char *rel, const char *suffix, char *buf, size_t n)
{
    snprintf(buf, n, "%s/%s%s", apps_dir, rel, suffix);
}

static int write_new(const char *path, const char *data, size_t len)
{
    char dir[1200];
    snprintf(dir, sizeof(dir), "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = 0;
        if (mkdir_p(dir))
            return -1;
    }
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    int rc = fwrite(data, 1, len, f) == len ? 0 : -1;
    if (fflush(f) || fsync(fileno(f)))
        rc = -1;
    if (fclose(f))
        rc = -1;
    return rc;
}

static int is_program(const char *rel)
{
    size_t n = strlen(rel);
    return n > 4 && !strcmp(rel + n - 4, ".app");
}

typedef struct {
    update_progress_fn fn;
    void *ud;
    long before; /* bytes of the files already downloaded */
    long total;
    int file, files;
} dl_progress_t;

static void on_bytes(size_t got, void *ud)
{
    dl_progress_t *d = ud;
    d->fn(UPD_PHASE_DOWNLOAD, d->before + (long)got, d->total, d->file, d->files, d->ud);
}

static int cancelled(const int *cancel) { return cancel && __atomic_load_n(cancel, __ATOMIC_RELAXED); }

update_result_t update_install(const update_info_t *u, const char *apps_dir, update_progress_fn progress, void *ud,
                               const int *cancel)
{
    if (!u || u->nfiles <= 0 || !apps_dir)
        return UPD_BAD_RELEASE;
    /* need[i]: 1 to download; after the install step, 2 = put in place with
     * the old file kept as .old, 3 = put in place where there was none. */
    char *need = calloc((size_t)u->nfiles, 1);
    if (!need)
        return UPD_WRITE_FAILED;
    int count = 0;
    long bytes = 0;
    for (int i = 0; i < u->nfiles; i++) {
        char p[1200], have[65];
        target_path(apps_dir, u->files[i].path, "", p, sizeof(p));
        if (u->files[i].optional && !file_exists(p))
            continue; /* not installed: an optional file stays that way */
        need[i] = sha256_file_hex(p, have) != 0 || strcmp(have, u->files[i].sha256) != 0;
        count += need[i];
        if (need[i])
            bytes += u->files[i].size;
    }

    update_result_t rc = cancelled(cancel) ? UPD_CANCELLED : UPD_OK;
    dl_progress_t d = {progress, ud, 0, bytes, 0, count};
    if (progress && rc == UPD_OK) {
        progress(UPD_PHASE_DOWNLOAD, 0, bytes, count ? 1 : 0, count, ud);
        net_set_progress(on_bytes, &d);
    }
    net_set_abort_flag(cancel);
    for (int i = 0; i < u->nfiles && rc == UPD_OK; i++) {
        if (!need[i])
            continue;
        if (cancelled(cancel)) {
            rc = UPD_CANCELLED;
            break;
        }
        const update_file_t *f = &u->files[i];
        d.file++;
        char url[1400], np[1200];
        snprintf(url, sizeof(url), "%s/download/v%s/%s", base_url(), u->version, f->asset);
        target_path(apps_dir, f->path, ".new", np, sizeof(np));
        http_resp_t r;
        if (net_get(url, (size_t)f->size + 1, 300, 0, &r)) {
            if (r.error == NET_ERR_CANCELLED || cancelled(cancel))
                rc = UPD_CANCELLED;
            else
                rc = r.error == NET_ERR_OTHER && r.status >= 200 && r.status < 300 ? UPD_BAD_RELEASE : UPD_NO_SERVER;
        } else {
            char got[65];
            sha256_hex(r.data, r.len, got);
            if ((long)r.len != f->size || strcmp(got, f->sha256))
                rc = UPD_BAD_RELEASE;
            else if (write_new(np, r.data, r.len))
                rc = UPD_WRITE_FAILED;
        }
        http_resp_free(&r);
        d.before += f->size;
    }
    net_set_abort_flag(NULL);
    net_set_progress(NULL, NULL);
    if (rc == UPD_OK && cancelled(cancel))
        rc = UPD_CANCELLED;
    if (progress && rc == UPD_OK)
        progress(UPD_PHASE_DOWNLOAD, bytes, bytes, count, count, ud);

    /* Put the new files in place: everything else first, the app last. Each
     * installed file is kept as .old until the end, so a cancel or a failure
     * puts everything back. After the last file, a cancel is too late.
     * Steps: one per file, deleting the old files, then the final sync. */
    int step = 0, steps = count + (u->nremove > 0) + 1;
    if (progress && rc == UPD_OK)
        progress(UPD_PHASE_INSTALL, 0, steps, 0, count, ud);
    for (int pass = 0; pass < 2 && rc == UPD_OK; pass++) {
        for (int i = 0; i < u->nfiles && rc == UPD_OK; i++) {
            const char *rel = u->files[i].path;
            if (need[i] != 1 || (pass == 0) == !strcmp(rel, "rssreader.app"))
                continue;
            if (cancelled(cancel)) {
                rc = UPD_CANCELLED;
                break;
            }
            char np[1200], p[1200], op[1200];
            target_path(apps_dir, rel, ".new", np, sizeof(np));
            target_path(apps_dir, rel, "", p, sizeof(p));
            target_path(apps_dir, rel, ".old", op, sizeof(op));
            if (is_program(rel))
                chmod(np, 0755);
            int had = file_exists(p);
            unlink(op);
            if (had && rename(p, op)) {
                rc = UPD_WRITE_FAILED;
                break;
            }
            if (rename(np, p)) {
                if (had)
                    rename(op, p);
                rc = UPD_WRITE_FAILED;
                break;
            }
            need[i] = had ? 2 : 3;
            step++;
            if (progress)
                progress(UPD_PHASE_INSTALL, step, steps, step, count, ud);
        }
    }
    if (rc != UPD_OK) {
        /* Back to how it was: the old files return, files that are new go. */
        for (int i = 0; i < u->nfiles; i++) {
            char p[1200], op[1200];
            target_path(apps_dir, u->files[i].path, "", p, sizeof(p));
            target_path(apps_dir, u->files[i].path, ".old", op, sizeof(op));
            if (need[i] == 2)
                rename(op, p);
            else if (need[i] == 3)
                unlink(p);
        }
    } else {
        for (int i = 0; i < u->nfiles; i++) {
            char op[1200];
            target_path(apps_dir, u->files[i].path, ".old", op, sizeof(op));
            if (need[i] == 2)
                unlink(op);
        }
        if (u->nremove > 0) {
            update_remove_paths(apps_dir, (const char *const *)u->remove, u->nremove);
            if (progress) {
                step++;
                progress(UPD_PHASE_INSTALL, step, steps, count, count, ud);
            }
        }
    }
    /* What was downloaded and not put in place. */
    for (int i = 0; i < u->nfiles; i++) {
        if (!need[i])
            continue;
        char np[1200];
        target_path(apps_dir, u->files[i].path, ".new", np, sizeof(np));
        unlink(np);
    }
    free(need);
    sync();
    if (progress && rc == UPD_OK)
        progress(UPD_PHASE_INSTALL, steps, steps, count, count, ud);
    return rc;
}
