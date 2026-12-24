/* fonts: the fonts the app can use: its own (IBM Plex Sans Arabic, in
 * rssreader/fonts) and those found by scanning the reader's font folders.
 *
 * Files are grouped into families: one regular face and, if there is one,
 * a bold face. Only TTF and OTF files are used. The first entry of the list
 * is "Automatic": the app's own pick, preferring a font with Arabic letters. */
#ifndef FONTS_H
#define FONTS_H

typedef enum {
    FONT_AUTO = 0,    /* the "Automatic" entry: regular and bold are NULL */
    FONT_ADDED,       /* copied by the user into system/fonts */
    FONT_DEVICE,      /* part of the reader's firmware */
    FONT_BUNDLED,     /* shipped with the app: always has Latin and Arabic */
} font_origin_t;

typedef struct {
    char *family;
    char *regular; /* file path */
    char *bold;    /* file path, or NULL */
    font_origin_t origin;
    int arabic; /* has Arabic letters and the tables to join them */
    int latin;  /* has Latin letters */
} font_family_t;

/* Folders to scan, in priority order (a family found twice keeps the first). */
void fonts_add_dir(const char *dir, font_origin_t origin);
/* The folder fonts are added to (the first FONT_ADDED folder), or NULL. */
const char *fonts_user_dir(void);

/* Rescans all folders. Returns the number of families. */
int fonts_scan(void);
int fonts_count(void);
const font_family_t *fonts_get(int i);
/* Index of the family whose regular file is path (NULL: Automatic). */
int fonts_find(const char *regular_path);

/* The automatic pick, from the last scan. The app's own font, when it is
 * there, is both (device fonts can claim letters they draw as boxes, which
 * can't be detected). Otherwise: fallback is used for characters
 * the main font lacks: the best family with Arabic (and Latin, if any has
 * both), else the best Latin family. auto main is set only when the fallback
 * has no Latin letters: the best Latin family. NULL when nothing was found. */
const font_family_t *fonts_fallback(void);
const font_family_t *fonts_auto_main(void);
/* Name shown for Automatic ("" when no font was found). */
const char *fonts_auto_name(void);
/* 1 if some font can show Arabic. */
int fonts_arabic_ok(void);
/* Gives the automatic pick to the text engine (text_set_fallback and
 * text_set_auto_main). Returns -1 if there is no usable font. Call
 * text_set_font afterwards to apply the chosen main font again. */
int fonts_apply(void);
void fonts_shutdown(void);

#endif
