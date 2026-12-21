#include "fonts.h"

#include "util.h"

#include <dirent.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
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

/* A face found while scanning, before families are formed. */
typedef struct {
    char *family, *path;
    int weight, italic;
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
    int ok = f->family_name && *f->family_name && FT_Select_Charmap(f, FT_ENCODING_UNICODE) == 0 &&
             (FT_Get_Char_Index(f, 'a') || FT_Get_Char_Index(f, 0x0627)); /* Latin or Arabic text */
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
    if ((x->origin == FONT_BUNDLED) != (y->origin == FONT_BUNDLED))
        return x->origin == FONT_BUNDLED ? -1 : 1;
    return strcasecmp(x->family, y->family);
}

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
    fam = calloc(nfaces ? (size_t)nfaces : 1, sizeof(font_family_t));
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
    }
    for (int i = 0; i < nfaces; i++) {
        free(faces[i].family);
        free(faces[i].path);
    }
    free(faces);
    if (fam)
        qsort(fam, (size_t)nfam, sizeof(font_family_t), cmp_family);
    return nfam;
}

int fonts_count(void) { return nfam; }

const font_family_t *fonts_get(int i) { return i >= 0 && i < nfam ? &fam[i] : NULL; }

int fonts_find(const char *regular_path)
{
    for (int i = 0; i < nfam; i++) {
        if (!regular_path ? fam[i].origin == FONT_BUNDLED : strcmp(fam[i].regular, regular_path) == 0)
            return i;
    }
    return -1;
}
