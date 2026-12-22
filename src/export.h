/* export: an article as a PDF file, in one of a few page templates and
 * colour themes. The same page layout draws the on-screen preview. */
#ifndef EXPORT_H
#define EXPORT_H

#include <stddef.h>
#include <stdint.h>

enum { EXP_EREADER = 0, EXP_A4, EXP_LARGE, EXP_TEXT, EXP_TEMPLATE_COUNT };
enum { THEME_CLASSIC = 0, THEME_SEPIA, THEME_NIGHT, THEME_BLUE, THEME_COUNT };
enum { TC_BACKGROUND = 0, TC_TEXT, TC_SECONDARY, TC_ACCENT };

/* Page size of a template, in points. */
void export_page_size(int tpl, double *w, double *h);
/* A theme colour (0xRRGGBB), and the same as an e-ink gray. */
uint32_t export_theme_color(int theme, int which);
uint8_t export_theme_gray(int theme, int which);

/* The font used for PDFs: regular NULL is the bundled font. */
typedef struct {
    const char *regular, *bold;
} export_font_t;

/* Draws page 1 of an article into a w x h box of the screen (scaled to fit,
 * centred). Returns 0, or -1 if the article is missing. */
int export_preview(int article_index, int tpl, int theme, export_font_t font, int x, int y, int w, int h);

/* Writes the PDF into <storage root>/Articles. out gets the file's path.
 * Returns 0, 1 if saved with the bundled font because the chosen font could
 * not be used, or -1 on failure. */
int export_pdf(int article_index, int tpl, int theme, export_font_t font, char *out, size_t n);

/* The file name an article is saved under (no folder), exposed for tests. */
void export_file_name(const char *title, int64_t t, char *buf, size_t n);

#endif
