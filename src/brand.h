/* brand: the app's name, Al-Saheefa (الصحيفة, "the newspaper"), drawn in its
 * own fonts: Literata for the English name and Rakkas for the Arabic one.
 * The fonts are in rssreader/fonts/brand/ (not scanned as reading fonts).
 * Without them, the name is drawn in the app's bold font. */
#ifndef BRAND_H
#define BRAND_H

#include "text.h"

#include <stdint.h>

#define BRAND_EN "Al-Saheefa"
#define BRAND_AR "\xD8\xA7\xD9\x84\xD8\xB5\xD8\xAD\xD9\x8A\xD9\x81\xD8\xA9" /* الصحيفة */
#define BRAND_FONT_LATIN "Literata36pt-Bold.ttf"
#define BRAND_FONT_ARABIC "Rakkas-Regular.ttf"

typedef enum {
    BRAND_UI = 0,  /* the name in the interface language */
    BRAND_NAME_EN, /* Al-Saheefa */
    BRAND_NAME_AR, /* الصحيفة */
} brand_name_t;

/* Loads the two fonts from dir. Returns 0, or -1 (the bold font is used). */
int brand_load(const char *dir);
int brand_ready(void);
const char *brand_name(brand_name_t which);

/* The name on one line, at a size given for the English name (the Arabic
 * name is drawn a little larger, so both look the same size). */
text_layout_t *brand_layout(brand_name_t which, int size, int width);
int brand_width(brand_name_t which, int size);
int brand_height(brand_name_t which, int size);
/* Draws it with its top at y inside [x, x+w). Returns the height used. */
int brand_draw(brand_name_t which, int size, int x, int y, int w, text_align_t align, uint8_t color);
/* Draws it so that its letters look centred on mid (a header). */
void brand_draw_middle(brand_name_t which, int size, int x, int mid, int w, text_align_t align, uint8_t color);

#endif
