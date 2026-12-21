/* img: decodes downloaded images (JPEG/PNG/GIF/BMP) and keeps two small
 * grayscale versions per article: a square list thumbnail (raw) and a
 * large image for the article screen (JPEG). */
#ifndef IMG_H
#define IMG_H

#include <stddef.h>
#include <stdint.h>

#define IMG_THUMB_SIZE 168
#define IMG_HERO_MAX_W 960
#define IMG_HERO_MAX_H 640

typedef struct {
    int w, h;
    uint8_t *px; /* w*h grayscale */
} gray_t;

/* Decodes an image file in memory and writes the thumbnail and hero files
 * for article id. Returns 0 on success, -1 if the image cannot be used
 * (unsupported format, too small, corrupt). */
int img_process(const char *id, const unsigned char *data, size_t len);

/* Loads the cached images. Return 0 on success. */
int img_load_thumb(const char *id, gray_t *out);
int img_load_hero(const char *id, gray_t *out);
void img_free(gray_t *g);

/* Scales src into a dst_w x dst_h image covering the area (center crop).
 * Exposed for tests. */
int img_scale_cover(const gray_t *src, int dst_w, int dst_h, gray_t *out);

#endif
