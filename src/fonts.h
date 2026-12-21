/* fonts: the fonts the app can use, found by scanning font folders.
 *
 * Files are grouped into families: one regular face and, if there is one,
 * a bold face. Only TTF and OTF files are used. */
#ifndef FONTS_H
#define FONTS_H

typedef enum {
    FONT_BUNDLED = 0, /* shipped with the app (the default font) */
    FONT_ADDED,       /* copied by the user into system/fonts */
    FONT_DEVICE,      /* part of the reader's firmware */
} font_origin_t;

typedef struct {
    char *family;
    char *regular; /* file path */
    char *bold;    /* file path, or NULL */
    font_origin_t origin;
} font_family_t;

/* Folders to scan, in priority order (a family found twice keeps the first). */
void fonts_add_dir(const char *dir, font_origin_t origin);
/* The folder fonts are added to (the first FONT_ADDED folder), or NULL. */
const char *fonts_user_dir(void);

/* Rescans all folders. Returns the number of families. */
int fonts_scan(void);
int fonts_count(void);
const font_family_t *fonts_get(int i);
/* Index of the family whose regular file is path (NULL: the bundled one). */
int fonts_find(const char *regular_path);
void fonts_shutdown(void);

#endif
