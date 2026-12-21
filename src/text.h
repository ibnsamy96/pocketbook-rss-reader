/* text: Unicode text layout and rendering with full Arabic support.
 *
 * FriBidi resolves bidi embedding levels (Arabic/English/number mixing),
 * HarfBuzz shapes each run (Arabic letter joining, ligatures, marks) and
 * FreeType rasterizes the glyphs into the gfx canvas.
 *
 * Text is UTF-8. Paragraphs are separated by '\n'. Each paragraph's base
 * direction comes from its first strong character, unless forced.
 */
#ifndef TEXT_H
#define TEXT_H

#include <stdint.h>

typedef enum { TFONT_REGULAR = 0, TFONT_BOLD = 1, TFONT_COUNT } font_style_t;

typedef enum { TDIR_AUTO = 0, TDIR_LTR, TDIR_RTL } text_dir_t;

typedef enum {
    TALIGN_START = 0, /* left for LTR paragraphs, right for RTL paragraphs */
    TALIGN_LEFT,
    TALIGN_RIGHT,
    TALIGN_CENTER,
} text_align_t;

typedef struct text_layout text_layout_t;

/* Loads fonts from font_dir. Returns 0 on success. */
int text_init(const char *font_dir);
void text_shutdown(void);

/* 1 if the first strong character of s is right-to-left. */
int text_is_rtl(const char *utf8);

/* Natural width of a single line of text, in pixels. */
int text_width(const char *utf8, int size, font_style_t style);

/* Line metrics for a font size. */
int text_line_height(int size);
int text_ascent(int size);

/* Lays out text into lines no wider than width.
 * max_lines > 0 truncates the text with an ellipsis after that many lines.
 * line_spacing is a percentage of the font's natural line height (100 = normal). */
text_layout_t *text_layout(const char *utf8, int size, font_style_t style, int width, int max_lines,
                           text_dir_t dir, int line_spacing);
void text_layout_free(text_layout_t *l);

int text_layout_lines(const text_layout_t *l);
/* Height of line i including any paragraph gap before it. */
int text_layout_line_height(const text_layout_t *l, int i);
/* Total height of lines [from, from+count). */
int text_layout_height(const text_layout_t *l, int from, int count);
/* Pixel gap added before the first line of each paragraph (except the first). */
void text_layout_set_paragraph_gap(text_layout_t *l, int gap);
/* 1 if line i belongs to an RTL paragraph. */
int text_layout_line_rtl(const text_layout_t *l, int i);

/* Draws lines [from, from+count) with their top at y, inside [x, x+width).
 * Returns the y below the last drawn line. */
int text_draw(const text_layout_t *l, int from, int count, int x, int y, int width, text_align_t align,
              uint8_t color);

/* Convenience: lays out and draws in one call. Returns the height used. */
int text_draw_simple(const char *utf8, int size, font_style_t style, int x, int y, int width,
                     int max_lines, text_align_t align, uint8_t color);
/* Same, with a forced base direction. */
int text_draw_dir(const char *utf8, int size, font_style_t style, int x, int y, int width, int max_lines,
                  text_align_t align, uint8_t color, text_dir_t dir);

#endif
