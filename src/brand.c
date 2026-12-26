#include "brand.h"

#include "i18n.h"

#include <stdio.h>

/* Rakkas draws its letters smaller than Literata's capitals at one size. */
#define AR_SCALE 118

static int loaded;

int brand_load(const char *dir)
{
    char lat[1100], ar[1100];
    snprintf(lat, sizeof(lat), "%s/%s", dir, BRAND_FONT_LATIN);
    snprintf(ar, sizeof(ar), "%s/%s", dir, BRAND_FONT_ARABIC);
    loaded = text_set_brand(lat, ar) == 0;
    return loaded ? 0 : -1;
}

int brand_ready(void) { return loaded; }

static int is_arabic(brand_name_t which)
{
    return which == BRAND_NAME_AR || (which == BRAND_UI && i18n_lang() == LANG_AR);
}

const char *brand_name(brand_name_t which) { return is_arabic(which) ? BRAND_AR : BRAND_EN; }

text_layout_t *brand_layout(brand_name_t which, int size, int width)
{
    int ar = is_arabic(which);
    const char *s = ar ? BRAND_AR : BRAND_EN;
    text_dir_t dir = ar ? TDIR_RTL : TDIR_LTR;
    if (loaded && text_brand_begin(ar ? TBRAND_ARABIC : TBRAND_LATIN) == 0) {
        text_layout_t *l = text_layout(s, ar ? size * AR_SCALE / 100 : size, TFONT_REGULAR, width, 1, dir, 100);
        text_brand_end();
        return l;
    }
    return text_layout(s, size, TFONT_BOLD, width, 1, dir, 100);
}

int brand_width(brand_name_t which, int size)
{
    int ar = is_arabic(which);
    if (loaded && text_brand_begin(ar ? TBRAND_ARABIC : TBRAND_LATIN) == 0) {
        int w = text_width(ar ? BRAND_AR : BRAND_EN, ar ? size * AR_SCALE / 100 : size, TFONT_REGULAR);
        text_brand_end();
        return w;
    }
    return text_width(ar ? BRAND_AR : BRAND_EN, size, TFONT_BOLD);
}

int brand_height(brand_name_t which, int size)
{
    text_layout_t *l = brand_layout(which, size, 100000);
    int h = l ? text_layout_box_height(l) : 0;
    text_layout_free(l);
    return h;
}

/* The Arabic name's letters sit high in Rakkas's line (its tall lam, and no
 * letter going below the line), so it is moved down to look centred. */
void brand_draw_middle(brand_name_t which, int size, int x, int mid, int w, text_align_t align, uint8_t color)
{
    int shift = loaded && is_arabic(which) ? size * AR_SCALE / 100 * 20 / 100 : 0;
    brand_draw(which, size, x, mid - brand_height(which, size) / 2 + shift, w, align, color);
}

int brand_draw(brand_name_t which, int size, int x, int y, int w, text_align_t align, uint8_t color)
{
    text_layout_t *l = brand_layout(which, size, w);
    if (!l)
        return 0;
    int h = text_draw(l, 0, 1, x, y, w, align, color) - y;
    text_layout_free(l);
    return h;
}
