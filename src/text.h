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

#include <stddef.h>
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

/* Starts FreeType. No font is loaded yet: call text_set_fallback (and
 * usually text_set_auto_main) before drawing. Returns 0 on success. */
int text_init(void);
void text_shutdown(void);

/* The base font: used for characters the main font lacks, and for all text
 * when no main font is set. Paths of TTF/OTF files; bold may be NULL (the
 * regular face is drawn bolder). Returns -1 if it cannot be loaded. */
int text_set_fallback(const char *regular, const char *bold);
/* The main font of "Automatic" (regular NULL: the fallback font alone).
 * Takes effect at the next text_set_font(NULL). */
void text_set_auto_main(const char *regular, const char *bold);

/* Uses a TTF/OTF font for all text. bold may be NULL (the regular font is
 * drawn bolder). regular NULL selects Automatic. Characters the font lacks
 * are drawn with the fallback font. Returns -1 (and uses Automatic) if the
 * file cannot be loaded. */
int text_set_font(const char *regular, const char *bold);

/* Temporarily draws everything with another font (font list previews),
 * until text_preview_end(). NULL previews Automatic. Returns -1 if
 * the file cannot be loaded (nothing to end then). */
int text_preview_begin(const char *regular);
/* Same, with an optional bold file (PDF export). Ended by text_preview_end. */
int text_temp_font_begin(const char *regular, const char *bold);
void text_preview_end(void);
/* While paused (1), new layouts use the app's font again, though the
 * temporary one stays loaded (a PDF being made still needs it); 0 resumes. */
void text_temp_font_pause(int pause);
/* 1 once a fallback font is loaded. */
int text_ready(void);

/* The app's name has its own fonts: Literata for Latin letters, Rakkas for
 * Arabic (regular faces; files that are always kept loaded). Returns -1 if
 * either cannot be loaded (then neither is used). */
int text_set_brand(const char *latin, const char *arabic);
typedef enum {
    TBRAND_LATIN = 0, /* Literata alone (its line metrics) */
    TBRAND_ARABIC,    /* Rakkas alone */
    TBRAND_BOTH,      /* Literata, with Rakkas for what it lacks */
} text_brand_t;
/* Until text_brand_end(), new layouts use the name's fonts. Returns -1 (and
 * changes nothing, so nothing to end) when they aren't loaded. Doesn't nest. */
int text_brand_begin(text_brand_t which);
void text_brand_end(void);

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
/* Layout options: extra letter spacing (% of the size, never between joined
 * Arabic letters), extra word spacing (% of a space), and justification
 * (every line but a paragraph's last fills the width). */
typedef struct {
    int letter_pct, word_pct, justify;
} text_opts_t;
text_layout_t *text_layout_ex(const char *utf8, int size, font_style_t style, int width, int max_lines,
                              text_dir_t dir, int line_spacing, const text_opts_t *opts);
void text_layout_free(text_layout_t *l);

/* ---- positions in the source text (code point offsets into utf8) */
int text_layout_source_len(const text_layout_t *l);
/* Source range of line i (trailing spaces excluded). */
int text_layout_line_start(const text_layout_t *l, int i);
int text_layout_line_end(const text_layout_t *l, int i);
/* The line holding source offset pos (the last line starting at or before it). */
int text_layout_line_of(const text_layout_t *l, int pos);
/* Source offset of the character at x (relative to the drawing x) on line
 * i drawn with width and align; the nearest one when x is outside. */
int text_layout_hit(const text_layout_t *l, int i, int x, int width, text_align_t align);
/* Pixel spans (x0, x1 pairs, relative to the drawing x) covering source
 * [c0, c1) on line i: several for mixed-direction lines. Returns their count. */
int text_layout_range_rects(const text_layout_t *l, int i, int c0, int c1, int width, text_align_t align,
                            int *spans, int max);
/* The word around source offset pos (on its line): [*ws, *we). */
void text_layout_word_at(const text_layout_t *l, int pos, const char *unused, int *ws, int *we);

int text_layout_lines(const text_layout_t *l);
/* Height of one line box (without paragraph gaps). */
int text_layout_box_height(const text_layout_t *l);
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

/* ---- drawing somewhere else than the screen (PDF export)
 *
 * While a sink is set, text_draw calls it instead of drawing: line() before
 * (begin = 1, with the line's text in logical order) and after (begin = 0)
 * each line, and glyph() for each glyph. Positions are 26.6 fixed point in
 * layout units, y growing downwards, at the glyph's baseline. chars are the
 * characters the glyph stands for (NULL for a mark or second glyph). */
/* Face ids seen by a sink are below this. */
#define TEXT_MAX_FACES 16
typedef struct {
    void *ud;
    void (*line)(void *ud, const uint32_t *text, int n, int rtl, int begin);
    void (*glyph)(void *ud, int face, uint32_t gid, int x, int y, int size, const uint32_t *chars, int nchars);
} text_sink_t;
void text_set_sink(const text_sink_t *sink); /* NULL: draw on the screen */
/* The font file of a face seen by a sink, valid while that font is loaded.
 * *synth_bold: the face is drawn bolder than its outlines. */
const unsigned char *text_face_data(int face, size_t *len, int *synth_bold);
int text_face_metrics(int face, int *upem, int *ascender, int *descender, int bbox[4]);
/* Advance of a glyph in font units. */
int text_glyph_advance(int face, uint32_t gid);
/* Synthetic bold thickening, as a fraction of the font size. */
float text_synth_bold_strength(void);

#endif
