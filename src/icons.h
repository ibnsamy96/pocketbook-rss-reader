/* icons: small pictograms drawn with gfx shapes, so they never depend on a
 * font having the right symbol. */
#ifndef ICONS_H
#define ICONS_H

#include <stdint.h>

typedef enum {
    ICON_CIRCLE,    /* waiting */
    ICON_HOURGLASS, /* working */
    ICON_CHECK,     /* done */
    ICON_WARNING,   /* partly done */
    ICON_CROSS,     /* failed */
    ICON_DASH,      /* skipped */
    ICON_SEARCH,
    ICON_SHARE,
    ICON_CHEVRON_LEFT,  /* points left: Back in English */
    ICON_CHEVRON_RIGHT, /* points right: Back in Arabic */
    ICON_FILTER,        /* funnel outline */
    ICON_FILTER_ON,     /* filled funnel: filters are active */
    ICON_STAR,          /* filled star: a suggested headline, a starred article */
    ICON_STAR_OUTLINE,  /* not starred */
    ICON_EXPAND,        /* zen mode: four corners */
    ICON_NOTE,          /* notes and highlights: a page with a folded corner */
    ICON_CHART,         /* statistics: bars */
    ICON_CONTRAST,      /* appearance: half-filled circle */
    ICON_TEXT,          /* reading: "A" with lines */
    ICON_GLOBE,         /* language */
    ICON_RSS,           /* sources and words */
    ICON_BOOKS,         /* device library */
    ICON_INFO,          /* about */
    ICON_PLUS,
    ICON_MINUS,
    ICON_PEN,           /* edit */
    ICON_TRASH,         /* delete */
    ICON_QR,            /* share as QR code */
    ICON_HIGHLIGHT,     /* a marker */
    ICON_TAG,           /* tags */
} icon_t;

/* Draws icon inside the square at x, y with side s. */
void icon_draw(icon_t icon, int x, int y, int s, uint8_t color);

#endif
