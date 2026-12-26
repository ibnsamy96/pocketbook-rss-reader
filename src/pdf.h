/* pdf: a small PDF writer for exporting articles.
 *
 * Text is drawn glyph by glyph with fonts embedded whole (TrueType as
 * CIDFontType2, CFF-based OpenType as FontFile3/OpenType), Identity-H
 * encoding, a ToUnicode map, and each line wrapped in an ActualText span so
 * copied text comes out in logical order (Arabic included). Pictures are
 * grayscale JPEG files embedded as they are. Coordinates are points with the
 * origin at the top-left of the page, y growing downwards.
 */
#ifndef PDF_H
#define PDF_H

#include <stddef.h>
#include <stdint.h>

typedef struct pdf pdf_t;

typedef struct {
    const unsigned char *data; /* the font file; must stay valid until pdf_save */
    size_t len;
    int synth_bold;            /* draw thicker than the outlines (fill + stroke) */
    float bold_strength;       /* stroke width as a fraction of the font size */
    int upem, ascender, descender;
    int bbox[4];
} pdf_font_t;

pdf_t *pdf_new(void);
void pdf_free(pdf_t *p);

/* Declares font number id (any small integer) before its glyphs are used. */
void pdf_font(pdf_t *p, int id, const pdf_font_t *f);

void pdf_page_begin(pdf_t *p, double w, double h);
/* Ends the page; its content is compressed then. */
void pdf_page_end(pdf_t *p);
int pdf_page_count(const pdf_t *p);
/* Moves the last n pages (ended) to index at, e.g. a contents page made
 * last, to just after the cover. */
void pdf_move_pages(pdf_t *p, int at, int n);

/* A link on the current page to page dest (its index in the saved
 * document, after any move), shown whole. */
void pdf_link(pdf_t *p, double x, double y, double w, double h, int dest);
/* A bookmark, for the reader's Contents: one level, in the order added. */
void pdf_outline(pdf_t *p, const char *title, int dest);

/* Fill (and stroke) colour, 0xRRGGBB. */
void pdf_color(pdf_t *p, uint32_t rgb);
void pdf_rect(pdf_t *p, double x, double y, double w, double h);
/* A rectangle's outline, drawn inside it, width points wide. */
void pdf_frame(pdf_t *p, double x, double y, double w, double h, double width);
void pdf_line(pdf_t *p, double x0, double y0, double x1, double y1, double width);
/* A filled polygon: n points, as x, y pairs. */
void pdf_polygon(pdf_t *p, const double *xy, int n);
/* Drawing between these stays inside the rectangle. */
void pdf_clip_begin(pdf_t *p, double x, double y, double w, double h);
void pdf_clip_end(pdf_t *p);
/* A baseline or progressive JPEG file drawn into the box (embedded as is). */
void pdf_jpeg(pdf_t *p, const char *path, double x, double y, double w, double h);
/* Size and number of colour components (1, 3 or 4) of a JPEG file. 0 or -1. */
int pdf_jpeg_info(const char *path, int *w, int *h, int *comps);

/* Text: line_begin/line_end around the glyphs of one line. */
void pdf_line_begin(pdf_t *p, const uint32_t *text, int n);
void pdf_glyph(pdf_t *p, int font, uint32_t gid, int advance, double x, double y, double size,
               const uint32_t *chars, int nchars);
void pdf_line_end(pdf_t *p);

/* Writes the document. title goes into the document properties. 0 or -1. */
int pdf_save(pdf_t *p, const char *path, const char *title);

#endif
