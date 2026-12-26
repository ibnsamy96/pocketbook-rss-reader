/* export: an article as a PDF file, in one of a few page templates and
 * colour themes, with a header and footer and, if asked, its highlights and
 * notes. The same page layout draws the on-screen preview. */
#ifndef EXPORT_H
#define EXPORT_H

#include <stddef.h>
#include <stdint.h>

enum { EXP_EREADER = 0, EXP_A4, EXP_LARGE, EXP_TEXT, EXP_TEMPLATE_COUNT };
enum { THEME_CLASSIC = 0, THEME_SEPIA, THEME_NIGHT, THEME_BLUE, THEME_COUNT };
enum { TC_BACKGROUND = 0, TC_TEXT, TC_SECONDARY, TC_ACCENT, TC_HIGHLIGHT };

/* Page size of a template, in points. */
void export_page_size(int tpl, double *w, double *h);
/* A theme colour (0xRRGGBB), and the same as an e-ink gray. */
uint32_t export_theme_color(int theme, int which);
uint8_t export_theme_gray(int theme, int which);

/* The font used for PDFs: regular NULL is Automatic. */
typedef struct {
    const char *regular, *bold;
} export_font_t;

/* Everything an article PDF is made with. */
typedef struct {
    int tpl, theme;
    export_font_t font;
    int header, footer; /* PDF_HEAD_* and PDF_FOOT_* bits (store.h) */
    int highlights;     /* PDF_HL_* */
} export_opts_t;

/* The choices saved in settings. */
export_opts_t export_saved_opts(void);

/* Draws page `page` (from 0) of an article into a w x h box of the screen
 * (scaled to fit, centred). Returns the number of pages, or -1 if the
 * article is missing. */
int export_preview(int article_index, const export_opts_t *o, int page, int x, int y, int w, int h);

/* Writes the PDF into <storage root>/Articles. out gets the file's path.
 * Returns 0, 1 if saved with the Automatic font because the chosen font could
 * not be used, or -1 on failure. */
int export_pdf(int article_index, const export_opts_t *o, char *out, size_t n);

/* Notes: the notes with these indexes (notes_get), sorted and grouped as
 * opt says, as a PDF (template, theme, font as for articles), plain text or
 * Markdown, saved as Notes_<date>.<ext> next to the article PDFs. out gets
 * the file's path. Returns 0, 1 (PDF saved with the Automatic font) or -1. */
struct notes_export_prefs;
int export_notes(const int *notes, int n, int format, int group, int newest, int include, int tpl, int theme,
                 export_font_t font, char *out, size_t outn);
/* The same text or Markdown, in a malloc'd string (for tests). */
char *export_notes_text(const int *notes, int n, int markdown, int group, int newest, int include);

/* The file name an article is saved under (no folder), exposed for tests. */
void export_file_name(const char *title, int64_t t, char *buf, size_t n);

#endif
