#include "fonts.h"

#include "text.h"
#include "util.h"

#include <dirent.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
#include FT_TRUETYPE_TAGS_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_DIRS 8
static struct {
    char *dir;
    font_origin_t origin;
} dirs[MAX_DIRS];
static int ndirs;

static font_family_t *fam;
static int nfam;
static int fallback_i = -1, auto_main_i = -1; /* indexes into fam */

/* A face found while scanning, before families are formed. */
typedef struct {
    char *family, *path;
    int weight, italic;
    int arabic, latin;
    font_origin_t origin;
    int dir_order;
} face_t;

void fonts_add_dir(const char *dir, font_origin_t origin)
{
    if (ndirs < MAX_DIRS) {
        dirs[ndirs].dir = xstrdup(dir);
        dirs[ndirs].origin = origin;
        ndirs++;
    }
}

const char *fonts_user_dir(void)
{
    for (int i = 0; i < ndirs; i++)
        if (dirs[i].origin == FONT_ADDED)
            return dirs[i].dir;
    return NULL;
}

static void free_families(void)
{
    for (int i = 0; i < nfam; i++) {
        free(fam[i].family);
        free(fam[i].regular);
        free(fam[i].bold);
    }
    free(fam);
    fam = NULL;
    nfam = 0;
    fallback_i = auto_main_i = -1;
}

void fonts_shutdown(void)
{
    free_families();
    for (int i = 0; i < ndirs; i++)
        free(dirs[i].dir);
    ndirs = 0;
}

static int has_font_ext(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot && (strcasecmp(dot, ".ttf") == 0 || strcasecmp(dot, ".otf") == 0);
}

/* Reads one file's family, weight and slant. Returns 0 if usable. */
static int read_face(FT_Library lib, const char *path, face_t *out)
{
    FT_Face f;
    if (FT_New_Face(lib, path, 0, &f))
        return -1;
    int ok = f->family_name && *f->family_name && FT_Select_Charmap(f, FT_ENCODING_UNICODE) == 0;
    if (ok) {
        out->latin = FT_Get_Char_Index(f, 'a') && FT_Get_Char_Index(f, 'Z');
        /* Arabic: the letters, and a GSUB table so HarfBuzz can join them. */
        static const unsigned ar[] = {0x0627, 0x0628, 0x0644, 0x0645, 0x064A, 0x0647};
        int ar_ok = 1;
        for (size_t i = 0; i < sizeof(ar) / sizeof(ar[0]) && ar_ok; i++)
            ar_ok = FT_Get_Char_Index(f, ar[i]) != 0;
        FT_ULong len = 0;
        out->arabic = ar_ok && FT_Load_Sfnt_Table(f, TTAG_GSUB, 0, NULL, &len) == 0 && len > 0;
        ok = out->latin || out->arabic;
    }
    if (ok) {
        TT_OS2 *os2 = FT_Get_Sfnt_Table(f, FT_SFNT_OS2);
        int bold = (f->style_flags & FT_STYLE_FLAG_BOLD) != 0;
        out->weight = os2 && os2->usWeightClass >= 100 && os2->usWeightClass <= 1000 ? os2->usWeightClass
                                                                                      : (bold ? 700 : 400);
        out->italic = (f->style_flags & FT_STYLE_FLAG_ITALIC) != 0;
        out->family = xstrdup(f->family_name);
        out->path = xstrdup(path);
    }
    FT_Done_Face(f);
    return ok ? 0 : -1;
}

static int cmp_family(const void *a, const void *b)
{
    const font_family_t *x = a, *y = b;
    if ((x->origin == FONT_AUTO) != (y->origin == FONT_AUTO))
        return x->origin == FONT_AUTO ? -1 : 1;
    return strcasecmp(x->family, y->family);
}

static void pick_auto(void);

static int cmp_path(const void *a, const void *b)
{
    return strcmp(((const face_t *)a)->path, ((const face_t *)b)->path);
}

/* How well a face fits as the regular (want 400) or bold (want 700) face:
 * lower is better. Italic faces are a last resort. */
static int score(const face_t *f, int want)
{
    return abs(f->weight - want) + (f->italic ? 2000 : 0);
}

int fonts_scan(void)
{
    free_families();
    FT_Library lib;
    if (FT_Init_FreeType(&lib))
        return 0;
    face_t *faces = NULL;
    int nfaces = 0, cap = 0;
    for (int d = 0; d < ndirs; d++) {
        DIR *dp = opendir(dirs[d].dir);
        if (!dp)
            continue;
        int first = nfaces;
        struct dirent *de;
        while ((de = readdir(dp))) {
            if (de->d_name[0] == '.' || !has_font_ext(de->d_name))
                continue;
            char path[1024];
            if (snprintf(path, sizeof(path), "%s/%s", dirs[d].dir, de->d_name) >= (int)sizeof(path))
                continue;
            face_t fc;
            memset(&fc, 0, sizeof(fc));
            if (read_face(lib, path, &fc))
                continue;
            if (nfaces == cap) {
                cap = cap ? cap * 2 : 64;
                face_t *n = realloc(faces, sizeof(face_t) * cap);
                if (!n) {
                    free(fc.family);
                    free(fc.path);
                    break;
                }
                faces = n;
            }
            fc.origin = dirs[d].origin;
            fc.dir_order = d;
            faces[nfaces++] = fc;
        }
        closedir(dp);
        /* Stable results whatever order the file system lists files in. */
        qsort(faces + first, (size_t)(nfaces - first), sizeof(face_t), cmp_path);
    }
    FT_Done_FreeType(lib);

    /* Group by family name; the first folder that has a family owns it. */
    fam = calloc((size_t)nfaces + 1, sizeof(font_family_t)); /* + Automatic */
    for (int i = 0; fam && i < nfaces; i++) {
        int known = 0;
        for (int k = 0; k < nfam && !known; k++)
            known = strcasecmp(fam[k].family, faces[i].family) == 0;
        if (known)
            continue;
        int reg = -1, bold = -1;
        for (int j = i; j < nfaces; j++) {
            if (faces[j].dir_order != faces[i].dir_order || strcasecmp(faces[j].family, faces[i].family))
                continue;
            if (reg < 0 || score(&faces[j], 400) < score(&faces[reg], 400))
                reg = j;
            if (faces[j].weight >= 600 && !faces[j].italic && (bold < 0 || score(&faces[j], 700) < score(&faces[bold], 700)))
                bold = j;
        }
        font_family_t *f = &fam[nfam++];
        f->family = xstrdup(faces[i].family);
        f->regular = xstrdup(faces[reg].path);
        f->bold = bold >= 0 && bold != reg ? xstrdup(faces[bold].path) : NULL;
        f->origin = faces[i].origin;
        f->arabic = faces[reg].arabic;
        f->latin = faces[reg].latin;
    }
    for (int i = 0; i < nfaces; i++) {
        free(faces[i].family);
        free(faces[i].path);
    }
    free(faces);
    if (fam)
        qsort(fam, (size_t)nfam, sizeof(font_family_t), cmp_family);
    pick_auto();
    return nfam;
}

/* Preferred families, best first (lower case). Arabic ones are tried for
 * the fallback, Latin ones for the main font of Automatic. */
static const char *const pref_arabic[] = {"noto sans arabic ui", "noto sans arabic", "noto naskh arabic ui",
                                          "noto naskh arabic", "dejavu sans", "droid arabic naskh",
                                          "droid sans arabic", "tahoma", "arial", NULL};
static const char *const pref_latin[] = {"noto sans", "roboto", "open sans", "pt sans", "droid sans",
                                         "liberation sans", "dejavu sans", "arial", NULL};

static int pref_rank(const char *family, const char *const *list)
{
    int i = 0;
    for (; list[i]; i++)
        if (strcasecmp(family, list[i]) == 0)
            return i;
    return i;
}

/* Index of the best family among those with need (1 arabic+latin, 2 arabic, 3 latin). */
static int best(int need)
{
    int found = -1, rank = 0;
    for (int i = 0; i < nfam; i++) {
        const font_family_t *f = &fam[i];
        int ok = need == 1 ? f->arabic && f->latin : need == 2 ? f->arabic : f->latin;
        if (!ok)
            continue;
        /* Prefer the listed names, then a family with a real bold face. */
        int r = pref_rank(f->family, need == 3 ? pref_latin : pref_arabic) * 2 + (f->bold ? 0 : 1);
        if (found < 0 || r < rank) {
            found = i;
            rank = r;
        }
    }
    return found;
}

static void pick_auto(void)
{
    fallback_i = auto_main_i = -1;
    if (!fam || nfam == 0)
        return;
    int both = -1;
    for (int i = 0; i < nfam && both < 0; i++)
        if (fam[i].origin == FONT_BUNDLED && fam[i].arabic && fam[i].latin)
            both = i;
    if (both < 0)
        both = best(1);
    if (both >= 0) {
        fallback_i = both;
    } else {
        int ar = best(2), lat = best(3);
        fallback_i = ar >= 0 ? ar : lat;
        if (ar >= 0 && lat >= 0)
            auto_main_i = lat;
    }
    /* The "Automatic" entry, first in the list. */
    const font_family_t *shown = &fam[auto_main_i >= 0 ? auto_main_i : fallback_i];
    memmove(&fam[1], &fam[0], sizeof(font_family_t) * (size_t)nfam);
    nfam++;
    fallback_i++;
    if (auto_main_i >= 0)
        auto_main_i++;
    shown++; /* moved with the others */
    memset(&fam[0], 0, sizeof(fam[0]));
    fam[0].family = xstrdup(shown->family);
    fam[0].origin = FONT_AUTO;
    fam[0].arabic = fam[fallback_i].arabic || (auto_main_i >= 0 && fam[auto_main_i].arabic);
    fam[0].latin = 1;
}

const font_family_t *fonts_fallback(void) { return fallback_i >= 0 ? &fam[fallback_i] : NULL; }
const font_family_t *fonts_auto_main(void) { return auto_main_i >= 0 ? &fam[auto_main_i] : NULL; }
const char *fonts_auto_name(void) { return nfam > 0 && fam[0].origin == FONT_AUTO ? fam[0].family : ""; }

int fonts_arabic_ok(void)
{
    for (int i = 0; i < nfam; i++)
        if (fam[i].arabic)
            return 1;
    return 0;
}

int fonts_apply(void)
{
    const font_family_t *fb = fonts_fallback(), *am = fonts_auto_main();
    if (!fb || text_set_fallback(fb->regular, fb->bold))
        return -1;
    text_set_auto_main(am ? am->regular : NULL, am ? am->bold : NULL);
    return 0;
}

int fonts_count(void) { return nfam; }

const font_family_t *fonts_get(int i) { return i >= 0 && i < nfam ? &fam[i] : NULL; }

int fonts_find(const char *regular_path)
{
    for (int i = 0; i < nfam; i++) {
        if (!regular_path ? fam[i].origin == FONT_AUTO
                          : fam[i].regular && strcmp(fam[i].regular, regular_path) == 0)
            return i;
    }
    return -1;
}
