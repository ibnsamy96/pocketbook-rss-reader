#include "icons.h"

#include <math.h>

#include "gfx.h"

void icon_draw(icon_t icon, int x, int y, int s, uint8_t c)
{
    int t = s / 11 > 2 ? s / 11 : 2; /* stroke */
#define P(fx, fy) (x + s * (fx) / 100), (y + s * (fy) / 100)
    switch (icon) {
    case ICON_CIRCLE:
        gfx_circle(x + s / 2, y + s / 2, s * 40 / 100, t, c);
        break;
    case ICON_HOURGLASS:
        /* Top and bottom bars, a narrow waist, sand in both bulbs. */
        gfx_line(P(18, 8), P(82, 8), t, c);
        gfx_line(P(18, 92), P(82, 92), t, c);
        gfx_line(P(26, 8), P(45, 50), t, c);
        gfx_line(P(45, 50), P(26, 92), t, c);
        gfx_line(P(74, 8), P(55, 50), t, c);
        gfx_line(P(55, 50), P(74, 92), t, c);
        gfx_triangle(P(36, 24), P(64, 24), P(50, 46), c);
        gfx_triangle(P(50, 68), P(66, 86), P(34, 86), c);
        break;
    case ICON_CHECK:
        gfx_line(P(14, 54), P(40, 80), t + t / 2, c);
        gfx_line(P(40, 80), P(88, 22), t + t / 2, c);
        break;
    case ICON_WARNING: {
        /* Filled triangle with a white "!" cut out of it. */
        gfx_triangle(P(50, 6), P(96, 92), P(4, 92), c);
        uint8_t bg = c < 128 ? 0xFF : 0x00;
        gfx_line(P(50, 36), P(50, 62), t, bg);
        gfx_circle(x + s / 2, y + s * 77 / 100, t * 3 / 4 > 1 ? t * 3 / 4 : 1, 0, bg);
        break;
    }
    case ICON_CROSS:
        gfx_line(P(18, 18), P(82, 82), t + t / 2, c);
        gfx_line(P(82, 18), P(18, 82), t + t / 2, c);
        break;
    case ICON_DASH:
        gfx_line(P(20, 50), P(80, 50), t + t / 2, c);
        break;
    case ICON_SEARCH:
        gfx_circle(x + s * 42 / 100, y + s * 42 / 100, s * 30 / 100, t, c);
        gfx_line(P(64, 64), P(90, 90), t + t / 2, c);
        break;
    case ICON_SHARE:
        /* Three connected dots. */
        gfx_line(P(74, 20), P(26, 50), t, c);
        gfx_line(P(26, 50), P(74, 80), t, c);
        gfx_circle(x + s * 74 / 100, y + s * 20 / 100, s * 14 / 100, 0, c);
        gfx_circle(x + s * 26 / 100, y + s * 50 / 100, s * 14 / 100, 0, c);
        gfx_circle(x + s * 74 / 100, y + s * 80 / 100, s * 14 / 100, 0, c);
        break;
    case ICON_CHEVRON_LEFT:
        gfx_line(P(66, 14), P(30, 50), t + t / 2, c);
        gfx_line(P(30, 50), P(66, 86), t + t / 2, c);
        break;
    case ICON_CHEVRON_RIGHT:
        gfx_line(P(34, 14), P(70, 50), t + t / 2, c);
        gfx_line(P(70, 50), P(34, 86), t + t / 2, c);
        break;
    case ICON_FILTER:
    case ICON_FILTER_ON:
        /* A funnel: wide top, narrowing to a short stem. */
        if (icon == ICON_FILTER_ON) {
            gfx_triangle(P(8, 14), P(92, 14), P(50, 58), c);
            gfx_fill(x + s * 41 / 100, y + s * 50 / 100, s * 18 / 100 + 1, s * 38 / 100, c);
        } else {
            gfx_line(P(8, 14), P(92, 14), t, c);
            gfx_line(P(8, 14), P(41, 52), t, c);
            gfx_line(P(92, 14), P(59, 52), t, c);
            gfx_line(P(41, 52), P(41, 88), t, c);
            gfx_line(P(59, 52), P(59, 76), t, c);
            gfx_line(P(41, 88), P(59, 76), t, c);
        }
        break;
    case ICON_STAR: {
        /* Five points; filled with triangles from the centre. */
        float cx = x + s * 0.5f, cy = y + s * 0.54f, ro = s * 0.48f, ri = s * 0.2f;
        int px_[10], py_[10];
        for (int k = 0; k < 10; k++) {
            const float pi = 3.14159265f;
            float a = -pi / 2 + k * pi / 5;
            float r = (k & 1) ? ri : ro;
            px_[k] = (int)(cx + r * cosf(a) + 0.5f);
            py_[k] = (int)(cy + r * sinf(a) + 0.5f);
        }
        for (int k = 0; k < 10; k++)
            gfx_triangle((int)cx, (int)cy, px_[k], py_[k], px_[(k + 1) % 10], py_[(k + 1) % 10], c);
        break;
    }
    }
#undef P
}
