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
    ICON_STAR,          /* filled star: a suggested headline */
} icon_t;

/* Draws icon inside the square at x, y with side s. */
void icon_draw(icon_t icon, int x, int y, int s, uint8_t color);

#endif
