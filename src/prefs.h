/* Display and reading preferences, saved in settings.json by the store
 * (prefs_load / prefs_save are called from its settings code). */
#ifndef PREFS_H
#define PREFS_H

#include <stdint.h>

struct cJSON;

typedef enum { THEME_DEVICE = 0, THEME_LIGHT, THEME_DARK, THEME_CUSTOM } theme_mode_t;
typedef enum { RM_STANDARD = 0, RM_CONTRAST, RM_EASY, RM_LARGE, RM_CUSTOM, RM_COUNT } reading_mode_t;
typedef enum { ALIGN_START = 0, ALIGN_JUSTIFY = 1 } text_align_pref_t;

/* Sizes are percentages of the default size; spacing values as noted. */
typedef struct {
    int title;      /* article title */
    int body;       /* article text */
    int list_title; /* titles in lists */
    int summary;    /* summaries in lists */
    int meta;       /* dates and sources */
    int ui;         /* menus and buttons */
    int line;       /* line spacing, % of the font's line height (100-220) */
    int para;       /* paragraph spacing, % of the default gap (0-300) */
    int margin;     /* page margins, % of the default (50-250) */
    int align;      /* ALIGN_START or ALIGN_JUSTIFY */
    int letter;     /* extra letter spacing, % of the size (0-15) */
    int word;       /* extra word spacing, % of a space (0-100) */
    int bold;       /* bolder body text (High contrast) */
} reading_prefs_t;

enum { READ_SIZE_MIN = 60, READ_SIZE_MAX = 250 };

typedef enum { NOTES_BY_ARTICLE = 0, NOTES_ALL = 1 } notes_view_t;
typedef enum { NEXP_PDF = 0, NEXP_TXT, NEXP_MD, NEXP_FORMATS } notes_format_t;
typedef enum { NGROUP_ARTICLE = 0, NGROUP_DATE, NGROUP_NONE, NGROUP_COUNT } notes_group_t;
enum { NINC_NOTES = 1, NINC_QUOTES = 2, NINC_DATES = 4, NINC_SOURCE = 8 };

typedef struct {
    int format;   /* notes_format_t */
    int group;    /* notes_group_t */
    int newest;   /* 1 newest first, 0 oldest first */
    int include;  /* NINC_* bits */
} notes_export_prefs_t;

void prefs_defaults(void);
void prefs_load(const struct cJSON *settings_root);
void prefs_save(struct cJSON *settings_root);

/* ---- theme */
theme_mode_t prefs_theme_mode(void);
void prefs_set_theme_mode(theme_mode_t m);
/* Custom colors (gray levels 0 black .. 255 white). */
int prefs_custom_bg(void);
int prefs_custom_fg(void);
/* Returns 0, or -1 if the two are too close to read. */
int prefs_set_custom_colors(int bg, int fg);
int prefs_colors_readable(int bg, int fg);
int prefs_invert_pictures(void);
void prefs_set_invert_pictures(int on);

/* ---- reading */
const reading_prefs_t *prefs_reading(void);
const reading_prefs_t *prefs_reading_defaults(void);
/* Sets the values; the mode becomes the one they match (or Custom). */
void prefs_set_reading(const reading_prefs_t *r);
reading_mode_t prefs_reading_mode(void);
/* Applies a mode's preset (RM_CUSTOM keeps the values). */
void prefs_set_reading_mode(reading_mode_t m);
/* The preset values of a mode (RM_CUSTOM: NULL). */
const reading_prefs_t *prefs_mode_preset(reading_mode_t m);

/* ---- article zen mode, notes view, notes export */
int prefs_zen(void);
void prefs_set_zen(int on);
enum { TIP_HOLD = 1 };
int prefs_tip_seen(int bit);
void prefs_set_tip_seen(int bit);
void prefs_set_tips(int bits);
notes_view_t prefs_notes_view(void);
void prefs_set_notes_view(notes_view_t v);
const notes_export_prefs_t *prefs_notes_export(void);
void prefs_set_notes_export(const notes_export_prefs_t *e);

#endif
