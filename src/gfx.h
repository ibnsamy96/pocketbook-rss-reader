/* gfx: an 8-bit grayscale screen canvas.
 *
 * All drawing happens in this canvas, on the device and on the host alike.
 * On the device gfx_update() copies a region to the InkView screen and
 * refreshes it; on the host the canvas can be saved as a PNG screenshot.
 */
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#define GFX_BLACK 0x00
#define GFX_DARK  0x55
#define GFX_GRAY  0xAA
#define GFX_LIGHT 0xDD
#define GFX_WHITE 0xFF

typedef struct {
    int w, h;
    uint8_t *px; /* w*h bytes, row-major, 0 = black, 255 = white */
} canvas_t;

/* Creates the screen canvas. Returns 0 on success. */
int gfx_init(int w, int h);
void gfx_shutdown(void);
canvas_t *gfx_screen(void);
int gfx_width(void);
int gfx_height(void);

/* Clipping rectangle for all drawing (text included). */
void gfx_set_clip(int x, int y, int w, int h);
void gfx_reset_clip(void);

void gfx_clear(uint8_t c);
void gfx_fill(int x, int y, int w, int h, uint8_t c);
void gfx_frame(int x, int y, int w, int h, int thickness, uint8_t c);
/* Fades the whole screen toward white (keep: 0..256 of the contrast left),
 * except inside the n rectangles given as x, y, w, h quadruples. */
void gfx_fade_except(const int *rects, int n, int keep);
void gfx_hline(int x, int y, int w, int thickness, uint8_t c);
void gfx_vline(int x, int y, int h, int thickness, uint8_t c);
/* Blends an 8-bit coverage mask (0 = none, 255 = full) in colour c. */
void gfx_blend_mask(int x, int y, const uint8_t *mask, int mw, int mh, int pitch, uint8_t c);
/* Anti-aliased shapes (used for icons). Coordinates are in pixels; t is the
 * stroke thickness. */
void gfx_line(int x0, int y0, int x1, int y1, int t, uint8_t c);
/* Circle outline (t > 0) or filled disc (t <= 0) centred at cx, cy. */
void gfx_circle(int cx, int cy, int r, int t, uint8_t c);
/* Filled triangle. */
void gfx_triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint8_t c);
/* Copies a grayscale image. */
void gfx_blit(int x, int y, const uint8_t *img, int iw, int ih, int pitch);
/* Marks a rectangle as color 0xRRGGBB (tag swatches): color screens paint it
 * in that color over what the canvas has there; grayscale screens show the
 * canvas. Cleared by gfx_clear, and hidden by anything filled over it. */
void gfx_color_rect(int x, int y, int w, int h, uint32_t rgb);
int gfx_color_rect_count(void);

/* Output palette: every pixel goes to the screen (and to PNGs) through map;
 * pixels drawn by gfx_blit (pictures) go through pic_map instead. NULL:
 * identity. The canvas itself is never changed. */
void gfx_set_palette(const uint8_t *map, const uint8_t *pic_map);
/* Copies a region as it will be shown (palette applied) into out (w*h). */
void gfx_output_region(int x, int y, int w, int h, uint8_t *out);

/* Pushes a region to the physical screen. full = 1 forces a full e-ink
 * refresh (flashes, clears ghosting); otherwise a partial update.
 * No-op on the host. */
void gfx_update(int x, int y, int w, int h, int full);
void gfx_update_all(int full);
/* Fast black-and-white update (A2 waveform) for interactive feedback such as
 * a selection being dragged; follow with gfx_update to restore the grays. */
void gfx_update_fast(int x, int y, int w, int h);

#ifndef PB_DEVICE
/* Host only: saves the canvas as an 8-bit grayscale PNG. Returns 0 on success. */
int gfx_save_png(const char *path);
int gfx_save_png_color(const char *path);
#endif

#endif
