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
    case ICON_STAR_OUTLINE: {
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
            gfx_line(px_[k], py_[k], px_[(k + 1) % 10], py_[(k + 1) % 10], t, c);
        break;
    }
    case ICON_EXPAND:
        gfx_line(P(10, 36), P(10, 10), t, c);
        gfx_line(P(10, 10), P(36, 10), t, c);
        gfx_line(P(64, 10), P(90, 10), t, c);
        gfx_line(P(90, 10), P(90, 36), t, c);
        gfx_line(P(90, 64), P(90, 90), t, c);
        gfx_line(P(90, 90), P(64, 90), t, c);
        gfx_line(P(36, 90), P(10, 90), t, c);
        gfx_line(P(10, 90), P(10, 64), t, c);
        break;
    case ICON_NOTE:
        gfx_line(P(18, 8), P(64, 8), t, c);
        gfx_line(P(64, 8), P(84, 28), t, c);
        gfx_line(P(84, 28), P(84, 92), t, c);
        gfx_line(P(84, 92), P(18, 92), t, c);
        gfx_line(P(18, 92), P(18, 8), t, c);
        gfx_line(P(64, 8), P(64, 28), t, c);
        gfx_line(P(64, 28), P(84, 28), t, c);
        gfx_line(P(30, 46), P(72, 46), t, c);
        gfx_line(P(30, 62), P(72, 62), t, c);
        gfx_line(P(30, 78), P(58, 78), t, c);
        break;
    case ICON_CHART:
        gfx_line(P(8, 92), P(92, 92), t, c);
        gfx_fill(x + s * 16 / 100, y + s * 52 / 100, s * 16 / 100, s * 36 / 100, c);
        gfx_fill(x + s * 42 / 100, y + s * 18 / 100, s * 16 / 100, s * 70 / 100, c);
        gfx_fill(x + s * 68 / 100, y + s * 38 / 100, s * 16 / 100, s * 50 / 100, c);
        break;
    case ICON_CONTRAST: {
        int r = s * 42 / 100, cx = x + s / 2, cy = y + s / 2;
        gfx_circle(cx, cy, r, t, c);
        for (int j = -r; j <= r; j++) { /* fill the right half */
            int half = (int)sqrtf((float)(r * r - j * j));
            gfx_fill(cx, cy + j, half, 1, c);
        }
        break;
    }
    case ICON_TEXT:
        gfx_line(P(8, 74), P(28, 20), t + t / 3, c);
        gfx_line(P(28, 20), P(48, 74), t + t / 3, c);
        gfx_line(P(16, 54), P(40, 54), t, c);
        gfx_line(P(58, 34), P(92, 34), t, c);
        gfx_line(P(58, 54), P(92, 54), t, c);
        gfx_line(P(58, 74), P(92, 74), t, c);
        break;
    case ICON_GLOBE: {
        int cx = x + s / 2, cy = y + s / 2, r = s * 42 / 100;
        gfx_circle(cx, cy, r, t, c);
        gfx_line(P(8, 50), P(92, 50), t, c);
        gfx_line(P(50, 8), P(50, 92), t, c);
        gfx_line(P(18, 28), P(82, 28), t, c);
        gfx_line(P(18, 72), P(82, 72), t, c);
        break;
    }
    case ICON_RSS:
        gfx_circle(x + s * 20 / 100, y + s * 80 / 100, s * 10 / 100, 0, c);
        for (int k = 0; k < 2; k++) {
            float r = s * (k ? 0.72f : 0.42f);
            float ox = x + s * 0.12f, oy = y + s * 0.88f;
            int lx = (int)(ox + r), ly = (int)oy;
            for (int a = 1; a <= 9; a++) {
                float ang = a * 3.14159265f / 18;
                int nx = (int)(ox + r * cosf(ang)), ny = (int)(oy - r * sinf(ang));
                gfx_line(lx, ly, nx, ny, t, c);
                lx = nx, ly = ny;
            }
        }
        break;
    case ICON_BOOKS:
        gfx_frame(x + s * 10 / 100, y + s * 14 / 100, s * 20 / 100, s * 76 / 100, t, c);
        gfx_frame(x + s * 36 / 100, y + s * 22 / 100, s * 20 / 100, s * 68 / 100, t, c);
        gfx_line(P(64, 26), P(80, 20), t, c);
        gfx_line(P(80, 20), P(94, 86), t, c);
        gfx_line(P(94, 86), P(78, 92), t, c);
        gfx_line(P(78, 92), P(64, 26), t, c);
        break;
    case ICON_INFO:
        gfx_circle(x + s / 2, y + s / 2, s * 42 / 100, t, c);
        gfx_circle(x + s / 2, y + s * 30 / 100, t, 0, c);
        gfx_line(P(50, 44), P(50, 74), t + t / 3, c);
        break;
    case ICON_PLUS:
        gfx_line(P(50, 14), P(50, 86), t + t / 2, c);
        gfx_line(P(14, 50), P(86, 50), t + t / 2, c);
        break;
    case ICON_MINUS:
        gfx_line(P(14, 50), P(86, 50), t + t / 2, c);
        break;
    case ICON_PEN:
        gfx_line(P(20, 80), P(74, 26), t * 2, c);
        gfx_triangle(P(12, 90), P(16, 72), P(28, 84), c);
        gfx_line(P(68, 18), P(84, 34), t, c);
        break;
    case ICON_TRASH:
        gfx_line(P(12, 22), P(88, 22), t, c);
        gfx_line(P(38, 22), P(40, 10), t, c);
        gfx_line(P(40, 10), P(60, 10), t, c);
        gfx_line(P(60, 10), P(62, 22), t, c);
        gfx_line(P(20, 22), P(26, 92), t, c);
        gfx_line(P(26, 92), P(74, 92), t, c);
        gfx_line(P(74, 92), P(80, 22), t, c);
        gfx_line(P(40, 36), P(42, 78), t, c);
        gfx_line(P(60, 36), P(58, 78), t, c);
        break;
    case ICON_QR: {
        int q = s * 30 / 100;
        gfx_frame(x + s * 6 / 100, y + s * 6 / 100, q, q, t, c);
        gfx_frame(x + s * 64 / 100, y + s * 6 / 100, q, q, t, c);
        gfx_frame(x + s * 6 / 100, y + s * 64 / 100, q, q, t, c);
        gfx_fill(x + s * 14 / 100, y + s * 14 / 100, q / 2, q / 2, c);
        gfx_fill(x + s * 72 / 100, y + s * 14 / 100, q / 2, q / 2, c);
        gfx_fill(x + s * 14 / 100, y + s * 72 / 100, q / 2, q / 2, c);
        gfx_fill(x + s * 64 / 100, y + s * 64 / 100, s * 12 / 100, s * 12 / 100, c);
        gfx_fill(x + s * 82 / 100, y + s * 82 / 100, s * 12 / 100, s * 12 / 100, c);
        gfx_fill(x + s * 82 / 100, y + s * 64 / 100, s * 12 / 100, s * 12 / 100, c);
        break;
    }
    case ICON_HIGHLIGHT:
        gfx_triangle(P(54, 14), P(86, 46), P(40, 78), c);
        gfx_triangle(P(54, 14), P(40, 78), P(22, 46), c);
        gfx_triangle(P(22, 60), P(38, 76), P(14, 84), c);
        gfx_fill(x + s * 8 / 100, y + s * 88 / 100, s * 84 / 100, t, c);
        break;
    case ICON_TAG:
        /* A price tag, pointing to the top-left, with its hole. */
        gfx_line(P(12, 12), P(48, 12), t, c);
        gfx_line(P(48, 12), P(88, 52), t, c);
        gfx_line(P(88, 52), P(52, 88), t, c);
        gfx_line(P(52, 88), P(12, 48), t, c);
        gfx_line(P(12, 48), P(12, 12), t, c);
        gfx_circle(x + s * 30 / 100, y + s * 30 / 100, s * 8 / 100, t, c);
        break;
    }
#undef P
}
